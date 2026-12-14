#include "audio/mixer/gain_channel.h"
#include "services/numeric/renderer_numeric.h"
#include "audio/mixer/voice_pool.h"
#include <errno.h>
#include <limits.h>
#include <string.h>
#include <xmmintrin.h>

static int table_value(const struct ssx3_audio_gain_table *table,int32_t index,int8_t *out)
{
 int64_t offset=(int64_t)index-table->first;
 if(offset<0||(uint64_t)offset>=table->count)return 0;
 *out=table->entries[(size_t)offset];return 1;
}
int ssx3_audio_gain_channel_recalculate(const struct ssx3_audio_gain_channel *channel,int16_t volume,
 int16_t envelope,int8_t layer_volume,int8_t master,float *amplitude)
{
 if(!channel||!amplitude)return EINVAL;
 /* The three signed multiplications wrap as original 32-bit IMULs. */
 uint32_t product=(uint32_t)(int32_t)volume;
 product*=(uint32_t)(int32_t)envelope;
 product*=(uint32_t)(int32_t)layer_volume;
 int32_t signed_product;memcpy(&signed_product,&product,sizeof signed_product);
 const uint32_t scale_bits=0x35030c28u,unit_bits=0x3c010204u;
 float scale,unit;memcpy(&scale,&scale_bits,4);memcpy(&unit,&unit_bits,4);
 double retained=ssx3_native_pc24_mul_extended((double)signed_product,scale);
 *amplitude=ssx3_native_pc24_store_extended(retained); /* FST, not pop */
 if(channel->velocity_table.entries){
  int8_t value;
  if(!table_value(&channel->velocity_table,channel->table_index,&value))return ERANGE;
  double value_product=ssx3_native_pc24_mul_registers((double)value,retained);
  *amplitude=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(value_product,unit));
 }
 if(channel->level_table.entries){
  float scaled=ssx3_native_original_mul_f32(*amplitude,127.0f);
  /* CVTSS2SI follows the one fixed native thread rounding policy. */
  int32_t index=_mm_cvtss_si32(_mm_set_ss(scaled));
  int8_t value;
  if(!table_value(&channel->level_table,index,&value))return ERANGE;
  *amplitude=ssx3_native_original_i32_f32(value);
 }
 double product_with_master=ssx3_native_pc24_mul_extended((double)master,*amplitude);
 *amplitude=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(product_with_master,unit));
 return 0;
}
int ssx3_audio_gain_channel_apply_software(float amplitude,
 struct ssx3_audio_software_component *component,int8_t velocity,unsigned count)
{
 if(!component||count>6)return EINVAL;
 const uint32_t unit_bits=0x3c010204u;float unit;
 memcpy(&unit,&unit_bits,sizeof unit);
 double level=ssx3_native_pc24_mul_extended((double)velocity,amplitude);
 float stored=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(level,unit));
 for(unsigned i=0;i<count;i++)
  component->bus_gain[i]=ssx3_native_original_mul_f32(stored,component->pan_gain[i]);
 if(count)component->gain_dirty=1;
 return 0;
}
