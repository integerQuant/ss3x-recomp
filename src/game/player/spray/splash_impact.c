#include "player/spray/spray.h"
#include "player/spray/game_splash.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <xmmintrin.h>
/* 14E850 -> 14E730: one real Splash per live GameView. */
int ssx3_splash_impact_all(const struct ssx3_game_splash_views *views,const struct ssx3_splash_tuning *t,float strength,const float point[4])
{
 if(!views||!t||!point||views->count>2)return EINVAL;
 for(size_t i=0;i<views->count;i++){
  struct ssx3_game_splash_manager *s=views->splash[i];if(!views->views[i]||!s)return ENODATA;
  __m128 d=_mm_sub_ps(_mm_loadu_ps(s->position),_mm_loadu_ps(point));d=_mm_mul_ps(d,d);
  d=_mm_add_ps(d,_mm_shuffle_ps(d,d,0xb1));d=_mm_add_ps(d,_mm_shuffle_ps(d,d,0x4e));
  float distance=_mm_cvtss_f32(_mm_sqrt_ps(d));
  double fraction=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(distance),t->radius);
  float proximity=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(fraction,1.0f));
  if(ssx3_native_original_compare_f32(proximity,0.0f)!=SSX3_NUM_GREATER||
     ssx3_native_original_compare_f32(s->field_1028,t->state_threshold)!=SSX3_NUM_GREATER)continue;
  double numerator=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_mul_pair_extended(strength,0x1.26e978p-5f),t->threshold);
  double denominator=ssx3_native_pc24_sub_extended(120.0f,t->threshold);
  float amount=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_registers(numerator,denominator));
  if(ssx3_native_original_compare_f32(amount,0.0f)==SSX3_NUM_LESS)amount=0;
  else if(ssx3_native_original_compare_f32(amount,1.0f)==SSX3_NUM_GREATER)amount=1;
  double add=ssx3_native_pc24_mul_pair_extended(t->scale,amount);
  add=ssx3_native_pc24_mul_extended(add,proximity);
  s->emission_accumulator=ssx3_native_pc24_add_store(add,s->emission_accumulator);
 }
 return 0;
}
