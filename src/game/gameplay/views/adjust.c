#include "gameplay/views/adjust.h"
#include "player/state/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static float st(double x){return ssx3_native_pc24_store_extended(x);}
static float add(float a,float b){return st(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(a),b));}
static float sub(float a,float b){return st(ssx3_native_pc24_sub_extended(a,b));}
static float mul(float a,float b){return st(ssx3_native_pc24_mul_pair_extended(a,b));}
static int lt(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_LESS;}
static int gt(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_GREATER;}
static __m128 square(__m128 v){__m128 a=_mm_mul_ps(v,v);a=_mm_add_ps(a,_mm_shuffle_ps(a,a,0xb1));return _mm_add_ps(a,_mm_shuffle_ps(a,a,0x4e));}
static float length(__m128 v){return _mm_cvtss_f32(_mm_sqrt_ps(square(v)));}
static __m128 cross(__m128 a,__m128 b){__m128 x=_mm_mul_ps(a,_mm_shuffle_ps(b,b,0xc9));__m128 y=_mm_mul_ps(_mm_shuffle_ps(b,b,0xc9),_mm_shuffle_ps(a,a,0xd2));return _mm_sub_ps(_mm_shuffle_ps(x,x,0xc9),y);}
static float smooth(float x){float x2=mul(x,x);double a=ssx3_native_pc24_mul_pair_extended(x2,3.0f),b=ssx3_native_pc24_mul_pair_extended(x2,x);b=ssx3_native_pc24_add_registers(b,b);float r=st(ssx3_native_pc24_sub_registers(a,b));return gt(r,1.0f)?1.0f:r;}
static int admit(struct ssx3_game_view_adjust *a,const float *up){return a&&a->position&&a->position->calculation&&a->position->calculation->target.player&&up?0:EINVAL;}
/* 65ED0: 62830 keeps the smoothed displacement in the camera owner. */
int ssx3_game_view_adjust_motion(struct ssx3_game_view_adjust *a,const struct ssx3_game_view_sample *s,float distance,float retention,const float up[4],const float zero[4])
{
 if(admit(a,up)||!s||!zero)return EINVAL;struct ssx3_game_view_calculation *c=a->position->calculation;
 __m128 camera=_mm_loadu_ps(c->camera_position),next=camera;
 if(gt(s->speed,0.0f)){
  __m128 direction=_mm_loadu_ps(s->velocity);float n=length(_mm_sub_ps(_mm_loadu_ps(c->target_position),camera));
  direction=_mm_mul_ps(direction,_mm_set1_ps(ssx3_native_original_div_f32(n,length(direction))));
  next=_mm_sub_ps(_mm_loadu_ps(c->target_position),_mm_sub_ps(direction,_mm_mul_ps(_mm_loadu_ps(up),_mm_set1_ps(distance))));
 }
 __m128 delta=s->mode4?_mm_sub_ps(next,camera):_mm_loadu_ps(zero);
 float inverse=sub(1.0f,retention);
 delta=_mm_add_ps(_mm_mul_ps(delta,_mm_set1_ps(inverse)),_mm_mul_ps(_mm_loadu_ps(a->motion_filter),_mm_set1_ps(retention)));
 _mm_storeu_ps(a->motion_filter,delta);_mm_storeu_ps(c->camera_position,_mm_add_ps(camera,delta));
 return ssx3_game_view_position_guard(a->position,up);
}
/* 65AA0 uses the actual Player +609 byte and the two real process refinement vectors. */
int ssx3_game_view_adjust_flag(struct ssx3_game_view_adjust *a,float lateral,float axial,float vertical,float retention,const float up[4],const float refinement[4],const float half[4])
{
 if(admit(a,up)||!refinement||!half)return EINVAL;struct ssx3_game_view_calculation *c=a->position->calculation;
 float value=c->target.player->camera_flag_609?1.0f:0.0f;
 double kept=ssx3_native_pc24_mul_pair_extended(retention,a->camera_flag_blend);
 double incoming=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(1.0f,retention),value);
 value=st(ssx3_native_pc24_add_registers(kept,incoming));a->camera_flag_blend=value;
 float scaled=mul(value,axial);
 __m128 vector=_mm_sub_ps(_mm_loadu_ps(c->camera_position),_mm_loadu_ps(c->target_position));
 __m128 sq=square(vector),r=_mm_rsqrt_ps(sq);
 __m128 term=_mm_sub_ps(_mm_loadu_ps(refinement),_mm_mul_ps(_mm_mul_ps(sq,r),r));
 vector=_mm_mul_ps(_mm_mul_ps(_mm_mul_ps(term,r),_mm_loadu_ps(half)),vector);
 vector=_mm_mul_ps(vector,_mm_set1_ps(scaled));
 float x[4];_mm_storeu_ps(x,vector);x[2]=add(x[2],mul(value,vertical));vector=_mm_loadu_ps(x);
 __m128 side=cross(_mm_loadu_ps(up),vector);
 if(gt(_mm_cvtss_f32(square(side)),0.0f))side=_mm_mul_ps(side,_mm_set1_ps(ssx3_native_original_div_f32(mul(value,lateral),length(side))));
 _mm_storeu_ps(c->camera_position,_mm_add_ps(_mm_loadu_ps(c->camera_position),_mm_add_ps(vector,side)));
 return ssx3_game_view_position_guard(a->position,up);
}
/* 65C10: actual four-state transition, including original speed threshold. */
int ssx3_game_view_adjust_transition(struct ssx3_game_view_adjust *a,const struct ssx3_game_view_sample *s,float threshold,float enter_time,float exit_time,const float up[4])
{
 if(admit(a,up)||!s)return EINVAL;struct ssx3_game_view_calculation *c=a->position->calculation;
 double scaled=ssx3_native_pc24_mul_pair_extended(s->speed,0.036f);
 int enabled=ssx3_native_pc24_compare_registers(scaled,ssx3_native_pc24_load_extended(threshold))==SSX3_NUM_LESS&&!s->mode1&&!s->mode5;
 if(a->transition_state==3&&enabled){_mm_storeu_ps(a->held_difference,_mm_sub_ps(_mm_loadu_ps(c->target_position),_mm_loadu_ps(c->camera_position)));a->transition=0.0f;a->transition_state=0;}
 else if(a->transition_state==2&&!enabled){a->transition=1.0f;a->transition_state=1;}
 else if(a->transition_state==0&&!enabled)a->transition_state=1;
 else if(a->transition_state==1&&enabled)a->transition_state=0;
 if(a->transition_state==0){double step=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(0x1.111112p-6f),enter_time);float n=st(ssx3_native_pc24_add_memory_extended(step,a->transition));a->transition=gt(n,1.0f)?1.0f:n;uint32_t bits;memcpy(&bits,&a->transition,4);if(bits==0x3f800000u)a->transition_state=2;}
 else if(a->transition_state==1){double step=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(0x1.111112p-6f),exit_time);float n=st(ssx3_native_pc24_subtract_reverse_memory(step,a->transition));a->transition=lt(n,0.0f)?0.0f:n;uint32_t bits;memcpy(&bits,&a->transition,4);if(bits==0)a->transition_state=3;}
 if(a->transition_state!=3){
  float w=smooth(a->transition),rest=sub(1.0f,w);
  __m128 target=_mm_loadu_ps(c->target_position),old=_mm_sub_ps(target,_mm_loadu_ps(c->camera_position));
  __m128 v=_mm_add_ps(_mm_mul_ps(old,_mm_set1_ps(rest)),_mm_mul_ps(_mm_loadu_ps(a->held_difference),_mm_set1_ps(w)));
  double total=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(length(v)),length(old));
  float desired=st(ssx3_native_pc24_mul_extended(total,0.5f));v=_mm_mul_ps(v,_mm_set1_ps(ssx3_native_original_div_f32(desired,length(v))));
  target=_mm_add_ps(_mm_mul_ps(target,_mm_set1_ps(rest)),_mm_mul_ps(_mm_loadu_ps(s->head_position),_mm_set1_ps(w)));
  _mm_storeu_ps(c->target_position,target);_mm_storeu_ps(c->camera_position,_mm_sub_ps(target,v));
 }
 return ssx3_game_view_position_guard(a->position,up);
}
