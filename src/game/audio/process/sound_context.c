#include "audio/process/sound_context.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#define ALLOC(field) do { c->field=malloc(4*sizeof *c->field);if(!c->field)return ENOMEM; } while(0)
int ssx3_sound_context_push(struct ssx3_sound_context *c)
{
 if(!c||!c->current)return EINVAL;
 if(c->push_blocked)return EBUSY;
 if(c->depth < -1||c->depth>=3)return EINVAL;
 int32_t i=++c->depth;c->current[i]=c->defaults;c->frame_flag[i]=0;
 c->position_static[i]=0;c->base_volume[i]=c->current[i].layer.volume;c->volume_control[i]=NULL;
 c->frame_control[i]=(struct ssx3_sound_monitor_callback){0};
 c->attachment[i]=NULL;c->subject[i]=(struct ssx3_sound_subject){0};c->viewport[i]=0;c->vanish[i]=0;c->radius[i]=0;
 c->delay[i]=(struct ssx3_sound_delay){{100,0,90,50}};
 c->external_volume[i]=0;c->two_player_pan[i]=0;c->two_player_side[i]=0;
 c->map_to_max_volume[i]=127;c->close_on_end[i]=1;return 0;
}
int ssx3_sound_context_pop(struct ssx3_sound_context *c)
{if(!c||c->depth<0)return EINVAL;--c->depth;return 0;}
/*FF660: each product/comparison follows the original branches. The
 * current base is a native integer; its FILD/F32 store precedes PC24 multiply.
 * The source's unordered high comparison selects127, rather than NaN or0. */
int ssx3_sound_context_scale_volume(struct ssx3_sound_context *c,float scale)
{
 if(!c||!c->current||!c->base_volume||c->depth<0||c->depth>=4)return EINVAL;
 int32_t i=c->depth;float value=127.0f;
 double product=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(c->base_volume[i]),scale);
 if(ssx3_native_pc24_compare_registers(product,ssx3_native_pc24_load_extended(127.0f))==SSX3_NUM_LESS){
  product=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(c->base_volume[i]),scale);
  float stored=ssx3_native_pc24_store_extended(product);
  if(ssx3_native_original_compare_f32(0.0f,stored)==SSX3_NUM_GREATER)value=0.0f;
  else {
   product=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(c->base_volume[i]),scale);
   if(ssx3_native_pc24_compare_registers(product,ssx3_native_pc24_load_extended(127.0f))==SSX3_NUM_LESS){
    product=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(c->base_volume[i]),scale);
    value=ssx3_native_pc24_store_extended(product);
   }
  }
 }else {
  product=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(c->base_volume[i]),scale);
  if(ssx3_native_pc24_compare_registers(product,ssx3_native_pc24_load_extended(127.0f))==SSX3_NUM_LESS){
   product=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(c->base_volume[i]),scale);
   value=ssx3_native_pc24_store_extended(product);
  }
 }
 uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(value));
 memcpy(&c->base_volume[i],&bits,sizeof bits);
 int32_t clipped=c->base_volume[i];if(clipped<0)clipped=0;else if(clipped>=127)clipped=127;
 c->current[i].layer.volume=(int8_t)clipped;return 0;
}
int ssx3_sound_context_construct(struct ssx3_sound_context *c)
{
 if(!c||c->current)return EINVAL;c->depth=-1;c->push_blocked=0;
 ALLOC(current);ALLOC(position_static);ALLOC(base_volume);ALLOC(volume_control);
 ALLOC(attachment);ALLOC(subject);ALLOC(viewport);ALLOC(vanish);ALLOC(radius);ALLOC(delay);
 ALLOC(external_volume);ALLOC(map_to_max_volume);ALLOC(close_on_end);ALLOC(two_player_pan);ALLOC(two_player_side);
 int error=ssx3_sound_context_push(c);if(error)return error;
 ssx3_audio_event_initialize(&c->current[0]);c->defaults=c->current[0];return ssx3_sound_context_pop(c);
}
void ssx3_sound_context_close(struct ssx3_sound_context *c)
{
 if(!c)return;free(c->current);free(c->position_static);free(c->base_volume);free(c->volume_control);
 free(c->attachment);free(c->subject);free(c->viewport);free(c->vanish);free(c->radius);free(c->delay);
 free(c->external_volume);free(c->map_to_max_volume);free(c->close_on_end);free(c->two_player_pan);free(c->two_player_side);
 memset(c,0,sizeof *c);
}
