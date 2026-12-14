#include "audio/effects/sound_effect_convert_internal.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <xmmintrin.h>
#include <string.h>

/* 25C0DF uses CVTTSS2SI, including the architectural indefinite integer and
 * actual SSE invalid/inexact effects; it is not the 212958 rounding helper. */
static int32_t convert_truncated(float value)
{return _mm_cvttss_si32(_mm_set_ss(value));}

/* 25C903..25C95C. FCOM observes the retained result, but FST publishes the
 * F32 value before either clamp branch; preserve both operations and order. */
void ssx3_sound_effect_convert_prepare(struct ssx3_sound_effect_convert_work *work,const struct ssx3_sound_effect_listener *listener)
{
 const uint32_t hundredth_bits=0x3c23d70au;float hundredth;
 memcpy(&hundredth,&hundredth_bits,sizeof hundredth);
 work->cross_blend=ssx3_native_original_mul_f32(listener->diffusion,hundredth);
 double density=ssx3_native_pc24_mul_pair_extended(listener->density,hundredth);
 density=ssx3_native_pc24_subtract_reverse_memory(density,2.0f);
 double decay=ssx3_native_pc24_sub_extended(listener->decay_time,1.0f);
 decay=ssx3_native_pc24_mul_extended(decay,5.0f);
 double factor=ssx3_native_pc24_mul_registers(density,decay);
 enum ssx3_numeric_order first=ssx3_native_pc24_compare_registers(factor,1.0);
 work->decay_factor=ssx3_native_pc24_store_extended(factor);
 if(first==SSX3_NUM_LESS){factor=1.0;work->decay_factor=1.0f;}
 if(ssx3_native_pc24_compare_registers(factor,60.0)==SSX3_NUM_GREATER)
  work->decay_factor=60.0f;
 ssx3_sound_effect_convert_begin(work);
}

/* 25C3E0's real delay-size arithmetic is unsigned 32-bit and wraps. */
void ssx3_sound_effect_convert_begin(struct ssx3_sound_effect_convert_work *work)
{
 for(unsigned i=0;i<14;i++)work->delay_sizes[i]=((work->delay_sizes[i]-1u)>>2)+1u;
 work->target[35]=4;
 for(unsigned i=0;i<10;i++)work->target[36+3*i]=0;
}

/* 25C273: retained PC24 product, F32 store, then CVTTSS2SI. */
void ssx3_sound_effect_convert_delay_scale(struct ssx3_sound_effect_convert_work *work,float value)
{work->target[0]=convert_truncated(ssx3_native_original_mul_f32(value,24000.0f));}

/* 25C291 stores the product before both truncations, and reloads the same
 * stored F32 value for the second conversion. */
void ssx3_sound_effect_convert_output_pair(struct ssx3_sound_effect_convert_work *work,float value)
{
 float scaled=ssx3_native_original_mul_f32(value,65536.0f);
 work->target[33]=convert_truncated(scaled);
 work->target[34]=convert_truncated(scaled);
}

/* 25C23A consumes the four real title factors in source order. */
void ssx3_sound_effect_convert_output_mix(struct ssx3_sound_effect_convert_work *work,float value)
{
 static const uint32_t bits[4]={0x3f11eb85u,0x3f051eb8u,0x3f0a3d71u,0x3f19999au};
 for(unsigned i=0;i<4;i++){
  float factor;memcpy(&factor,&bits[i],sizeof factor);
  work->target[29+i]=convert_truncated(ssx3_native_original_mul3_f32(value,factor,65536.0f));
 }
}

/* 25C363 publishes the eight signed gains before the two wet values. */
void ssx3_sound_effect_convert_cross_gain(struct ssx3_sound_effect_convert_work *work,float value)
{
 static const float signs[8]={1.0f,-1.0f,-1.0f,1.0f,1.0f,1.0f,-1.0f,-1.0f};
 for(unsigned i=0;i<8;i++)
  work->target[19+i]=convert_truncated(ssx3_native_original_mul3_f32(value,signs[i],8388608.0f));
 const uint32_t factor_bits=0x49cccccd;float factor;memcpy(&factor,&factor_bits,sizeof factor);
 work->target[28]=convert_truncated(ssx3_native_original_mul_f32(value,factor));
 work->target[27]=convert_truncated(ssx3_native_original_sub_mul_f32(1.0f,value,8388608.0f));
}

static float from_bits(uint32_t bits)
{float value;memcpy(&value,&bits,sizeof value);return value;}

/* 25C2C9: convert the integer through FILD (with the source unsigned
 * correction) before each retained PC24 multiply; no F32 narrowing occurs
 * between the integer load and the actual product store. */
void ssx3_sound_effect_convert_delays(struct ssx3_sound_effect_convert_work *work,float value)
{
 static const uint32_t ratio[4]={0x3dd77319u,0x3d89d495u,0x3e31de6au,0x3e762b6bu};
 static const uint32_t base[4]={0x3b6f459eu,0x3b665beau,0x3b70b6b7u,0x3b814d72u};
 static const uint32_t slope[4]={0x3e7cd35bu,0x3e62339cu,0x3e6ca57au,0x3e858794u};
 work->target[5]=convert_truncated(ssx3_native_original_mul_f32(value,24000.0f));
 for(unsigned i=0;i<4;i++){
  double sample=(double)work->target[5];
  if(work->target[5]<0)sample=ssx3_native_pc24_add_registers(sample,4294967296.0);
  sample=ssx3_native_pc24_mul_extended(sample,from_bits(ratio[i]));
  work->target[1+i]=convert_truncated(ssx3_native_pc24_store_extended(sample));
 }
 for(unsigned i=0;i<4;i++){
  double sample=ssx3_native_pc24_mul_pair_extended(value,from_bits(slope[i]));
  sample=ssx3_native_pc24_add_registers(sample,ssx3_native_pc24_load_extended(from_bits(base[i])));
  sample=ssx3_native_pc24_mul_extended(sample,24000.0f);
  work->target[14+i]=convert_truncated(ssx3_native_pc24_store_extended(sample));
 }
}

/* 25C1AC stores the clamped scale once, then computes the eight ordered
 * title tap factors and the final decay value. */
void ssx3_sound_effect_convert_decay(struct ssx3_sound_effect_convert_work *work,float value)
{
 static const uint32_t factors[8]={0x3d23ef28u,0x3cadddf4u,0x3e938d1eu,0x3ec0370du,0x3f1a9047u,0x3f1fa323u,0x3f5a1672u,0x3f425cd5u};
 float scale=1.0f;
 if(ssx3_native_original_compare_f32(value,2.5f)==SSX3_NUM_LESS)
  scale=ssx3_native_original_sub_mul_f32(value,from_bits(0x3f4ccccdu),from_bits(0x3f169696u));
 for(unsigned i=0;i<8;i++)
  work->target[6+i]=convert_truncated(ssx3_native_original_mul3_f32(scale,from_bits(factors[i]),24000.0f));
 work->target[18]=convert_truncated(ssx3_native_original_mul_f32(scale,24000.0f));
}

/* 25C5CD uses the real 48 kHz rate and publishes both Q23 coefficients in
 * source order after 25C42D's filter calculation. */
int ssx3_sound_effect_convert_input_filter(struct ssx3_sound_effect_convert_work *work,int32_t high_gain,float frequency)
{
 float alpha,output;
 int error=ssx3_sound_effect_filter(0,high_gain,frequency,48000.0f,&alpha,&output);
 if(error)return error;
 work->target[37]=convert_truncated(ssx3_native_original_mul_f32(alpha,8388608.0f));
 work->target[38]=convert_truncated(ssx3_native_original_mul_f32(output,8388608.0f));
 return 0;
}

int ssx3_sound_effect_convert_prefix(struct ssx3_sound_effect_convert_work *work,const struct ssx3_sound_effect_listener *listener)
{
 if(!work||!listener)return EINVAL;
 ssx3_sound_effect_convert_prepare(work,listener);
 int error=ssx3_sound_effect_convert_input_filter(work,listener->room_hf,listener->hf_reference);if(error)return error;
 uint32_t sum=(uint32_t)listener->room+(uint32_t)listener->reflections;int32_t signed_sum;
 memcpy(&signed_sum,&sum,sizeof signed_sum);float gain;
 error=ssx3_sound_effect_integer_gain(signed_sum,&gain);if(error)return error;
 ssx3_sound_effect_convert_output_mix(work,gain);
 ssx3_sound_effect_convert_delay_scale(work,listener->reflections_delay);
 sum=(uint32_t)listener->room+(uint32_t)listener->reverb;
 memcpy(&signed_sum,&sum,sizeof signed_sum);
 error=ssx3_sound_effect_integer_gain(signed_sum,&gain);if(error)return error;
 ssx3_sound_effect_convert_output_pair(work,gain);
 ssx3_sound_effect_convert_delays(work,listener->reverb_delay);
 ssx3_sound_effect_convert_decay(work,work->decay_factor);
 return 0;
}

static uint32_t target_bits(int32_t value)
{uint32_t bits;memcpy(&bits,&value,sizeof bits);return bits;}
static int32_t target_signed(uint32_t bits)
{int32_t value;memcpy(&value,&bits,sizeof value);return value;}
static double load_unsigned_integer(uint32_t bits)
{
 int32_t signed_value=target_signed(bits);double value=(double)signed_value;
 if(signed_value<0)value=ssx3_native_pc24_add_registers(value,4294967296.0);
 return value;
}
static uint32_t align_sample(uint32_t value)
{return (value+1u)&~UINT32_C(3);}

/* 25C62E: derive a filter from the actual delay and listener values. */
static int network_filter(uint32_t delay,const struct ssx3_sound_effect_listener *listener,int32_t *first,int32_t *second)
{
 /* 25C808 stores these three arguments before each individual call. */
 float frequency=ssx3_native_original_load_store_f32(listener->hf_reference);
 float ratio=ssx3_native_original_load_store_f32(listener->decay_hf_ratio);
 float decay=ssx3_native_original_load_store_f32(listener->decay_time);
 double value=ssx3_native_pc24_mul_extended(load_unsigned_integer(delay),from_bits(0x382ec33eu));
 value=ssx3_native_pc24_divide_memory(value,decay);
 value=ssx3_native_pc24_mul_extended(value,from_bits(0xc5bb8000u));
 float stored=ssx3_native_pc24_store_extended(value);
 int32_t low=convert_truncated(stored);
 if(ssx3_native_original_compare_f32(ratio,1.0f)==SSX3_NUM_LESS)
  stored=ssx3_native_original_div_f32(stored,ratio);
 int32_t high=convert_truncated(stored);uint32_t delta=(uint32_t)high-(uint32_t)low;
 int32_t signed_delta;memcpy(&signed_delta,&delta,sizeof signed_delta);
 float alpha,output;int error=ssx3_sound_effect_filter(low,signed_delta,frequency,24000.0f,&alpha,&output);
 if(error)return error;
 *first=convert_truncated(ssx3_native_original_mul_f32(alpha,8388608.0f));
 *second=convert_truncated(ssx3_native_original_mul_f32(output,8388608.0f));
 return 0;
}

/* 25C808 produces the three stage filters, two output filters and four
 * feedback filters from the six actual filter computations. */
int ssx3_sound_effect_convert_filter_network(struct ssx3_sound_effect_convert_work *work,const struct ssx3_sound_effect_listener *listener)
{
 if(!work||!listener)return EINVAL;
 int32_t first,second;uint32_t value=target_bits(work->target[18]);
 int error=network_filter(value>>2,listener,&first,&second);if(error)return error;
 for(unsigned i=0;i<3;i++){work->target[40+3*i]=first;work->target[41+3*i]=second;}
 error=network_filter(value,listener,&first,&second);if(error)return error;
 for(unsigned i=0;i<2;i++){work->target[61+3*i]=first;work->target[62+3*i]=second;}
 for(unsigned i=0;i<4;i++){
  error=network_filter(work->delay_sizes[8+i],listener,&first,&second);if(error)return error;
  work->target[49+3*i]=first;work->target[50+3*i]=second;
 }
 return 0;
}

/* 25C9F0..25CC73: source alignment, ordered pair/ring limiting, signed
 * coefficient saturation and byte conversion. Integer operations wrap at
 * 32 bits, and the rare rescale path retains its actual F32 factor store. */
void ssx3_sound_effect_convert_finish(struct ssx3_sound_effect_convert_work *work)
{
 for(unsigned i=0;i<14;i++)work->delay_sizes[i]=align_sample(work->delay_sizes[i])-1u;
 for(unsigned i=0;i<19;i++)work->target[i]=target_signed(align_sample(target_bits(work->target[i])));
 uint32_t first=target_bits(work->target[0]);
 for(unsigned i=1;i<=5;i++)work->target[i]=target_signed(target_bits(work->target[i])+first);
 uint32_t previous=0;
 for(unsigned i=0;i<4;i++){
  unsigned index=6+2*i;
  uint32_t a=target_bits(work->target[index]),b=target_bits(work->target[index+1]);
  uint32_t span=(a>b?a:b)-previous,limit=work->delay_sizes[i];
  if(span>limit){
   double numerator=load_unsigned_integer(limit),denominator=load_unsigned_integer(span);
   float ratio=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_registers(numerator,denominator));
   double x=ssx3_native_pc24_mul_extended(load_unsigned_integer(a-previous),ratio);
   work->target[index]=target_signed(align_sample(target_bits(convert_truncated(ssx3_native_pc24_store_extended(x)))));
   x=ssx3_native_pc24_mul_extended(load_unsigned_integer(b-previous),ratio);
   work->target[index+1]=target_signed(align_sample(target_bits(convert_truncated(ssx3_native_pc24_store_extended(x)))));
  }else{
   work->target[index]=target_signed(a-previous);
   work->target[index+1]=target_signed(b-previous);
  }
  previous=b;
 }
 for(unsigned i=0;i<4;i++){
  unsigned index=14+i;uint32_t value=target_bits(work->target[index]);
  if(value>work->delay_sizes[4+i])work->target[index]=target_signed(work->delay_sizes[4+i]);
 }
 if(target_bits(work->target[18])>work->delay_sizes[12])work->target[18]=target_signed(work->delay_sizes[12]);
 for(unsigned i=19;i<27;i++){
  if(work->target[i]>0x7fffff)work->target[i]=0x7fffff;
  else if(work->target[i]<-0x7fffff)work->target[i]=-0x7fffff;
 }
 for(unsigned i=0;i<19;i++)work->target[i]=target_signed(target_bits(work->target[i])<<2);
}

int ssx3_sound_effect_convert(const native_audio_effect_config *effect,const struct ssx3_sound_effect_listener *listener,uint32_t output[66])
{
 if(!effect||!listener||!output)return EINVAL;
 struct ssx3_sound_effect_convert_work work={0};
 for(unsigned i=0;i<14;i++){
  if(!effect->delay_frames[i]||effect->delay_frames[i]>UINT32_MAX/4)return ENOTSUP;
  work.delay_sizes[i]=effect->delay_frames[i]*4u-1u;
 }
 int error=ssx3_sound_effect_convert_prefix(&work,listener);if(error)return error;
 error=ssx3_sound_effect_convert_filter_network(&work,listener);if(error)return error;
 ssx3_sound_effect_convert_cross_gain(&work,work.cross_blend);
 ssx3_sound_effect_convert_finish(&work);
 for(unsigned i=0;i<66;i++)output[i]=target_bits(work.target[i]);
 return 0;
}
