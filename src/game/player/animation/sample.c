#include "player/animation/segment.h"
#include "services/numeric/renderer_numeric.h"
#include <stdint.h>
#include <string.h>
static double load(float v){return ssx3_native_pc24_load_extended(v);}
static double mul(double a,float b){return ssx3_native_pc24_mul_extended(a,b);}
static double add(double a,float b){return ssx3_native_pc24_add_memory_extended(a,b);}
static double sub(double a,float b){return ssx3_native_pc24_sub_memory_extended(a,b);}
static float store(double a){return ssx3_native_pc24_store_extended(a);}
static float polynomial(const struct ssx3_animation_component *c,float t)
{
 const float *k=c->coefficients;
 if(c->kind==0)return 0.0f;
 if(c->kind==1)return k[0];
 if(c->kind==5) {
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(t,k[3]);
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL)return store(add(mul(load(k[0]),t),k[1]));
  double right=mul(sub(load(t),k[3]),k[2]);
  double left=mul(load(k[3]),k[0]);
  return store(add(ssx3_native_pc24_add_registers(right,left),k[1]));
 }
 double value=add(mul(load(k[0]),t),k[1]);
 if(c->kind>=3)value=add(mul(value,t),k[2]);
 if(c->kind>=4)value=add(mul(value,t),k[3]);
 return store(value);
}
static float quantized(const struct ssx3_animation_component *c,size_t index,float fraction,int interpolate)
{
 float current=ssx3_native_original_u32_f32(c->integer_keys[index]);
 if(!interpolate)return store(add(mul(load(current),c->coefficients[1]),c->coefficients[0]));
 float next=ssx3_native_original_u32_f32(c->integer_keys[index+1]);
 double value=sub(load(next),current);value=mul(value,fraction);value=add(value,current);
 value=mul(value,c->coefficients[1]);return store(add(value,c->coefficients[0]));
}
/* 20F970 adds the signed frame times the original interleaved stream
 * stride to each component pointer. The bytes before stream zero can be
 * another encoded stream; use only bytes retained from the actual bank. */
static int adjacent_key(const struct ssx3_animation_segment *segment,
 const struct ssx3_animation_component *c,int32_t index,uint32_t *value)
{
 if(!segment->bank_bytes||!c->stream_width)return 0;
 int64_t at=(int64_t)segment->bank_offset+(int64_t)c->stream_offset+
  (int64_t)index*(int64_t)c->stream_stride;
 if(at<0||(uint64_t)at>segment->bank_size||c->stream_width>segment->bank_size-(size_t)at)return 0;
 const unsigned char *p=segment->bank_bytes+(size_t)at;
 *value=p[0];if(c->stream_width>=2)*value|=(uint32_t)p[1]<<8;
 if(c->stream_width==4)*value|=(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
 return 1;
}
int ssx3_animation_segment_sample(const struct ssx3_animation_segment *segment,
 size_t first,size_t count,float time,float *out)
{
 if(!segment||!out||!count||!segment->components||first>segment->component_count||
    count>segment->component_count-first)return 0;
 float half=ssx3_native_original_mul_f32(time,0.5f);
 int32_t frame=ssx3_float_to_game_int(time),half_frame=ssx3_float_to_game_int(half);
 float whole=ssx3_native_original_i32_f32(frame);
 float frac=ssx3_native_original_sub_f32(time,whole);
 whole=ssx3_native_original_i32_f32(half_frame);
 float half_frac=ssx3_native_original_sub_f32(half,whole);
 if(ssx3_native_original_compare_f32(frac,0x1.0624dep-10f)==SSX3_NUM_LESS)frac=0.0f;
 if(ssx3_native_original_compare_f32(half_frac,0x1.0624dep-10f)==SSX3_NUM_LESS)half_frac=0.0f;
 int interpolate=!ssx3_native_float_equal(frac,0.0f)||!ssx3_native_float_equal(half_frac,0.0f);
 /* Admit every backing span once, including the original shared interpolation
  * branch's next-key access even when a particular fraction is zero. */
 for(size_t i=0;i<count;i++) {
  const struct ssx3_animation_component *c=&segment->components[first+i];
  if(c->kind<6)continue;
  int32_t index=c->kind==7?half_frame:frame;
  if(index<0){uint32_t unused;
   if(!adjacent_key(segment,c,index,&unused)||(interpolate&&!adjacent_key(segment,c,index+1,&unused)))return 0;
   continue;
  }
  if((size_t)index>=c->key_count||
     (interpolate&&(size_t)index+1>=c->key_count)||
     (c->kind==9?!c->float_keys:!c->integer_keys))return 0;
 }
 for(size_t i=0;i<count;i++) {
  const struct ssx3_animation_component *c=&segment->components[first+i];
  if(c->kind<6)out[i]=polynomial(c,time);
  else if((c->kind==7?half_frame:frame)<0){
   int32_t index=c->kind==7?half_frame:frame;uint32_t a=0,b=0;
   adjacent_key(segment,c,index,&a);if(interpolate)adjacent_key(segment,c,index+1,&b);
   float fraction=c->kind==7?half_frac:frac;
   if(c->kind==9){float av,bv;memcpy(&av,&a,4);memcpy(&bv,&b,4);
    if(!interpolate)out[i]=av;else out[i]=store(add(mul(sub(load(bv),av),fraction),av));
   }else{float av=ssx3_native_original_u32_f32(a);double value=load(av);
    if(interpolate){float bv=ssx3_native_original_u32_f32(b);value=add(mul(sub(load(bv),av),fraction),av);}
    out[i]=store(add(mul(value,c->coefficients[1]),c->coefficients[0]));
   }
  }
  else if(c->kind==9) {
   size_t index=(size_t)frame;
   if(!interpolate)memcpy(&out[i],&c->float_keys[index],sizeof(float));
   else {
    double value=sub(load(c->float_keys[index+1]),c->float_keys[index]);
    value=mul(value,frac);out[i]=store(add(value,c->float_keys[index]));
   }
  } else out[i]=quantized(c,(size_t)(c->kind==7?half_frame:frame),
                          c->kind==7?half_frac:frac,interpolate);
 }
 return 1;
}
