#include "player/spray/spray.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <stdint.h>
#include <string.h>
#include <xmmintrin.h>
/* 140CA0 mutates the supplied position using two draws from 301924. */
void ssx3_player_spray_scatter(const struct ssx3_player_spray *s,struct ssx3_render_world *w,float point[4])
{
 uint32_t bits;memcpy(&bits,&s->direction_13c,4);bits&=UINT32_C(0x7fffffff);
 float magnitude;memcpy(&magnitude,&bits,4);
 float center=ssx3_native_original_mul_f32(s->direction_13c,55.0f);
 float width=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(
  ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(1.0f),magnitude),55.0f));
 float low=ssx3_native_original_negate_f32(width);
 uint32_t *state=&w->particle_inputs.lcg_state;
 *state=((*state*UINT32_C(0x18fcd)-UINT32_C(0x16af84))&UINT32_C(0x7fffff))|UINT32_C(0x3f800000);
 float r;memcpy(&r,state,4);double sample=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(r),1.0f);
 double offset=ssx3_native_pc24_mul_registers(ssx3_native_pc24_sub_extended(width,low),sample);
 offset=ssx3_native_pc24_add_memory_extended(offset,low);
 float along=ssx3_native_pc24_add_store(offset,center);
 __m128 position=_mm_loadu_ps(point);
 position=_mm_add_ps(position,_mm_mul_ps(_mm_loadu_ps(s->basis0),_mm_set1_ps(along)));
 *state=((*state*UINT32_C(0x18fcd)-UINT32_C(0x16af84))&UINT32_C(0x7fffff))|UINT32_C(0x3f800000);
 memcpy(&r,state,4);sample=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(r),1.0f);
 float side=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_mul_extended(sample,20.0f),10.0f));
 position=_mm_add_ps(position,_mm_mul_ps(_mm_loadu_ps(s->basis2),_mm_set1_ps(side)));
 _mm_storeu_ps(point,position);
}
