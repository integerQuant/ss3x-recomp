#include "grid/motion/deform_segments.h"
#include "services/numeric/renderer_numeric.h"
#include "player/physics/step_time.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static float length(__m128 v)
{
 v=_mm_mul_ps(v,v);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));
 return _mm_cvtss_f32(_mm_sqrt_ps(v));
}
static float mul(float a,float b)
{return ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(a,b));}
static float add(float a,float b)
{return ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(a),b);}
static float spring_factor(float rest,float distance)
{
 double q=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(rest),distance);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(q,1.0f));
}
int ssx3_grid_deform_segments_frame(struct ssx3_grid_deform_segments *s,int32_t frequency,const float zero[4])
{
 if(!s||!s->nodes||!zero||s->count<2)return EINVAL;
 if(!s->acceleration||!s->torque)return ENODATA;
 float dt=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(1.0f),ssx3_native_original_i32_f32(frequency));
 float rest=mul(s->spacing,s->value[6]),damping=mul(dt,s->value[0]);
 float negative_drag=ssx3_native_original_negate_f32(s->value[1]);
 float (*accel)[4]=s->acceleration;float *torque=s->torque;
 for(int32_t i=0;i<s->count;i++){_mm_storeu_ps(accel[i],_mm_setzero_ps());torque[i]=0;}
 __m128 gravity=_mm_set_ps(0,-980.0f,0,0);
 for(int32_t i=1;i<s->count-1;i++){
  struct ssx3_grid_deform_segment *prev=&s->nodes[i-1],*cur=&s->nodes[i],*next=&s->nodes[i+1];
  __m128 p=_mm_loadu_ps(prev->position),q=_mm_loadu_ps(cur->position),r=_mm_loadu_ps(next->position);
  __m128 left=_mm_sub_ps(p,q),right=_mm_sub_ps(r,q);
  __m128 spring=_mm_add_ps(_mm_mul_ps(left,_mm_set1_ps(spring_factor(rest,length(left)))),
                             _mm_mul_ps(right,_mm_set1_ps(spring_factor(rest,length(right)))));
  spring=_mm_mul_ps(spring,_mm_set1_ps(s->value[0]));
  __m128 dv=_mm_sub_ps(_mm_add_ps(_mm_loadu_ps(prev->velocity),_mm_loadu_ps(next->velocity)),
                        _mm_mul_ps(_mm_loadu_ps(cur->velocity),_mm_set1_ps(2.0f)));
  spring=_mm_add_ps(spring,_mm_mul_ps(dv,_mm_set1_ps(damping)));
  spring=_mm_add_ps(spring,_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(cur->velocity),_mm_set1_ps(negative_drag)),gravity));
  _mm_storeu_ps(accel[i],spring);
  double d=ssx3_native_pc24_sub_extended(prev->angle,cur->angle);
  d=ssx3_native_pc24_add_memory_extended(d,next->angle);
  d=ssx3_native_pc24_sub_memory_extended(d,cur->angle);
  double vel=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(next->angular_velocity),prev->angular_velocity);
  double twice=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(cur->angular_velocity),
                                              ssx3_native_pc24_load_extended(cur->angular_velocity));
  vel=ssx3_native_pc24_sub_registers(vel,twice);
  d=ssx3_native_pc24_add_registers(d,ssx3_native_pc24_mul_extended(vel,dt));
  d=ssx3_native_pc24_mul_extended(d,s->value[2]);
  double drag=ssx3_native_pc24_mul_pair_extended(cur->angular_velocity,s->value[3]);
  torque[i]=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_registers(d,drag));
 }
 for(int32_t i=1;i<s->count-1;i++){
  _mm_storeu_ps(accel[i],_mm_add_ps(_mm_loadu_ps(accel[i]),_mm_loadu_ps(s->nodes[i].force)));
  torque[i]=add(torque[i],s->nodes[i].value_40);
 }
 double dt2=ssx3_native_pc24_mul_pair_extended(dt,dt);
 float linear_k=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(dt2,s->value[0]));
 float linear_k3=mul(linear_k,dt);
 float denominator=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
  ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(linear_k),ssx3_native_pc24_load_extended(linear_k)),1.0f));
 __m128 den=_mm_set1_ps(denominator),guess=_mm_rcp_ps(den);
 __m128 inverse=_mm_sub_ps(_mm_add_ps(guess,guess),_mm_mul_ps(_mm_mul_ps(den,guess),guess));
 for(int32_t i=1;i<s->count-1;i++){
  struct ssx3_grid_deform_segment *n=&s->nodes[i];
  __m128 neighbor=_mm_add_ps(_mm_loadu_ps(accel[i-1]),_mm_loadu_ps(accel[i+1]));
  __m128 dv=_mm_mul_ps(neighbor,_mm_set1_ps(linear_k3));dv=_mm_mul_ps(dv,inverse);
  dv=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(accel[i]),_mm_set1_ps(dt)),dv);dv=_mm_mul_ps(dv,inverse);
  __m128 velocity=_mm_add_ps(_mm_loadu_ps(n->velocity),dv);_mm_storeu_ps(n->velocity,velocity);
  _mm_storeu_ps(n->position,_mm_add_ps(_mm_loadu_ps(n->position),_mm_mul_ps(velocity,_mm_set1_ps(dt))));
  double ad=ssx3_native_pc24_mul_pair_extended(dt,s->value[2]);
  ad=ssx3_native_pc24_mul_extended(ad,dt);
  float angular_den=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_add_registers(ad,ad),1.0f));
  double t=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(torque[i-1]),torque[i+1]);
  t=ssx3_native_pc24_mul_extended(t,s->value[2]);for(int j=0;j<3;j++)t=ssx3_native_pc24_mul_extended(t,dt);
  t=ssx3_native_pc24_divide_memory(t,angular_den);
  t=ssx3_native_pc24_add_registers(t,ssx3_native_pc24_mul_pair_extended(dt,torque[i]));
  float spill=ssx3_native_pc24_store_extended(t);
  spill=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(spill),angular_den);
  n->angular_velocity=add(spill,n->angular_velocity);
  n->angle=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(dt,n->angular_velocity),n->angle);
 }
 for(int32_t i=0;i<s->count;i++){memcpy(s->nodes[i].force,zero,16);s->nodes[i].value_40=0;}
 return 0;
}

int ssx3_grid_deform_segments_frame_time(struct ssx3_grid_deform_segments *s,const struct ssx3_player_step_time *time,const float zero[4])
{
 int e=ssx3_player_step_time_validate(time);if(e)return e;
 return ssx3_grid_deform_segments_frame(s,(int32_t)time->rate,zero);
}
