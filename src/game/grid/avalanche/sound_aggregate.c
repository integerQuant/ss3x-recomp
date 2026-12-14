#include "grid/avalanche/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
/* 138CA0: instance list order and node-list order are observable in the
 * SSE accumulation and x87 spills. The listener is the real selected
 * Player's current position. Count-zero still follows Source division. */
int ssx3_avalanche_sound_aggregate(const struct ssx3_avalanche_owner *o,
 const float listener[4],const float initial[4],struct ssx3_avalanche_sound_aggregate *out)
{
 if(!o||!o->constructed||!listener||!initial||!out)return EINVAL;
 struct ssx3_avalanche_sound_aggregate v={0};
 uint32_t bits=UINT32_C(0x497423f0);memcpy(&v.distance,&bits,4);
 bits=UINT32_C(0x4d5693a4);float limit;memcpy(&limit,&bits,4);
 float point[4]={listener[0],listener[1],listener[2],1.0f};
 __m128 origin=_mm_loadu_ps(point),sum=_mm_loadu_ps(initial);
 for(size_t i=0;i<16;i++){
  const struct ssx3_avalanche_active_instance *a=o->active_instances[i];
  if(!a||!a->definition)continue;
  for(const struct ssx3_avalanche_node *n=a->nodes;n;n=n->next_active){
   if(!n->definition)continue;
   __m128 pos=_mm_loadu_ps(n->sound_position),d=_mm_sub_ps(origin,pos);
   d=_mm_mul_ps(d,d);d=_mm_add_ps(d,_mm_shuffle_ps(d,d,0xb1));
   d=_mm_add_ps(d,_mm_shuffle_ps(d,d,0x4e));float distance=_mm_cvtss_f32(_mm_sqrt_ps(d));
   enum ssx3_numeric_order order=ssx3_native_original_compare_f32(distance,limit);
   if(order!=SSX3_NUM_LESS)continue;
   sum=_mm_add_ps(sum,pos);v.gain=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(v.gain),n->scale);
   order=ssx3_native_original_compare_f32(distance,v.distance);
   if(order==SSX3_NUM_LESS)v.distance=distance;
   v.has_kind2|=n->definition->kind==2;++v.count;
  }
 }
 float count=ssx3_native_original_i32_f32(v.count);
 __m128 x=_mm_set1_ps(count),r=_mm_rcp_ps(x);
 __m128 inverse=_mm_sub_ps(_mm_add_ps(r,r),_mm_mul_ps(_mm_mul_ps(x,r),r));
 _mm_storeu_ps(v.position,_mm_mul_ps(sum,inverse));
 v.gain=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(v.gain),count);
 *out=v;return 0;
}

/* 10FB50 computes the FF870 base volume from 138CA0 distance/gain. */
int32_t ssx3_avalanche_sound_volume(const struct ssx3_avalanche_sound_aggregate *v)
{
 if(!v)return 0;
 double x=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(v->distance),100.0f);
 x=ssx3_native_pc24_subtract_reverse_memory(x,100.0f);
 x=ssx3_native_pc24_divide_memory(x,100.0f);
 float first=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(x,127.0f));
 float second=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(first,v->gain));
 x=ssx3_native_pc24_divide_memory(ssx3_native_pc24_mul_pair_extended(second,127.0f),15.0f);
 uint32_t bits=ssx3_native_pc24_integer_low_word(x);int32_t result;memcpy(&result,&bits,4);
 if(result<0)return 0;if(result>127)return 127;return result;
}
