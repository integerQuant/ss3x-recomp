#include "grid/objects/class14_motion.h"
#include "services/numeric/renderer_numeric.h"
#include "player/physics/step_time.h"
#include <errno.h>
static float store(double x){return ssx3_native_pc24_store_extended(x);}
static float clamp_angle(float x)
{
 const float limit=0x1.657186p+0f;
 if(ssx3_native_original_compare_f32(x,-limit)==SSX3_NUM_LESS)return -limit;
 if(ssx3_native_original_compare_f32(x,limit)==SSX3_NUM_GREATER)return limit;
 return x;
}
/* Stores at 1DDEBD/CB and 1DDEF6/04 are real intermediate F32 spills. */
void ssx3_grid_class14_integrate(struct ssx3_grid_class14_motion *m,int32_t frequency)
{
 float hz=ssx3_native_original_i32_f32(frequency);
 float dt=store(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(1.0f),hz));
 double x=ssx3_native_pc24_mul_pair_extended(m->force_scale_30,m->force_40);
 double y=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(m->position_4c,m->rest_48),m->stiffness_28);
 float t=store(ssx3_native_pc24_sub_registers(x,y));
 x=ssx3_native_pc24_mul_pair_extended(m->damping_2c,m->velocity_44);
 t=store(ssx3_native_pc24_subtract_reverse_memory(x,t));
 m->position_4c=store(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_pair_extended(dt,m->velocity_44),m->position_4c));
 m->velocity_44=store(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_pair_extended(t,dt),m->velocity_44));
 x=ssx3_native_pc24_mul_pair_extended(m->torque_scale_3c,m->torque_5c);
 y=ssx3_native_pc24_mul_pair_extended(m->angular_stiffness_34,m->angle_50);
 t=store(ssx3_native_pc24_sub_registers(x,y));
 x=ssx3_native_pc24_mul_pair_extended(m->angular_damping_38,m->velocity_58);
 t=store(ssx3_native_pc24_subtract_reverse_memory(x,t));
 m->angle_50=store(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_pair_extended(dt,m->velocity_58),m->angle_50));
 m->velocity_58=store(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_pair_extended(t,dt),m->velocity_58));
 x=ssx3_native_pc24_mul_pair_extended(m->torque_scale_3c,m->torque_6c);
 y=ssx3_native_pc24_mul_pair_extended(m->angular_stiffness_34,m->angle_60);
 t=store(ssx3_native_pc24_sub_registers(x,y));
 x=ssx3_native_pc24_mul_pair_extended(m->velocity_68,m->angular_damping_38);
 t=store(ssx3_native_pc24_subtract_reverse_memory(x,t));
 m->angle_60=store(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_pair_extended(dt,m->velocity_68),m->angle_60));
 m->velocity_68=store(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_pair_extended(t,dt),m->velocity_68));
 m->angle_50=clamp_angle(m->angle_50);m->angle_60=clamp_angle(m->angle_60);
 m->force_40=m->torque_5c=m->torque_6c=0.0f;
}

int ssx3_grid_class14_integrate_time(struct ssx3_grid_class14_motion *m,const struct ssx3_player_step_time *time)
{
 if(!m)return EINVAL;int e=ssx3_player_step_time_validate(time);if(e)return e;
 ssx3_grid_class14_integrate(m,(int32_t)time->rate);return 0;
}
