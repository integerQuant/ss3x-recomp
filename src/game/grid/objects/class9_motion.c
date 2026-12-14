#include "grid/objects/class9_motion.h"
#include "physics/contacts/impact.h"
#include "services/numeric/renderer_numeric.h"
#include <xmmintrin.h>
#include <stdint.h>
#include <string.h>

/* 1DFD80: the absolute input and sum are spilled before the clamp. */
void ssx3_grid_class9_impulse(struct ssx3_grid_class9_motion *m,float impulse)
{
 uint32_t bits;memcpy(&bits,&impulse,sizeof bits);bits&=0x7fffffffu;
 float magnitude;memcpy(&magnitude,&bits,sizeof magnitude);
 float total=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(magnitude),m->amplitude);
 m->amplitude=total;
 if(ssx3_native_original_compare_f32(total,1.0f)==SSX3_NUM_GREATER)m->amplitude=1.0f;
 enum ssx3_numeric_order speed=ssx3_native_original_compare_f32(m->velocity,0.0f);
 int negative=speed==SSX3_NUM_EQUAL ? ssx3_native_original_compare_f32(impulse,0.0f)==SSX3_NUM_LESS : speed==SSX3_NUM_LESS;
 m->velocity=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(m->amplitude,negative?-0.1f:0.1f));
}
/* 1E00B0: retain the original unordered admission and SSE reduction order. */
void ssx3_grid_class9_notify_motion(struct ssx3_grid_class9_motion *m,const struct ssx3_player_impact *impact)
{
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(m->amplitude,1.0f);
 if(order!=SSX3_NUM_LESS&&order!=SSX3_NUM_UNORDERED)return;
 __m128 v=_mm_mul_ps(_mm_loadu_ps(impact->origin),_mm_loadu_ps(impact->axis));
 v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));
 v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));
 float dot=_mm_cvtss_f32(v);
 double product=ssx3_native_pc24_mul_extended(dot,impact->strength);
 float impulse=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(product,0.001f));
 ssx3_grid_class9_impulse(m,impulse);
 if(!m->left_countdown)m->left_countdown=4;
 if(!m->right_countdown)m->right_countdown=4;
}
