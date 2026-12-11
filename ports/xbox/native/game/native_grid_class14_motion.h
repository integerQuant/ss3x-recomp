#ifndef SSX3_NATIVE_GRID_CLASS14_MOTION_H
#define SSX3_NATIVE_GRID_CLASS14_MOTION_H
#include <stdint.h>
/* 1DE110 / 1DDE90: independent linear and two rotational channels. */
struct ssx3_grid_class14_motion {
 float stiffness_28,damping_2c,force_scale_30,angular_stiffness_34,angular_damping_38,torque_scale_3c;
 float force_40,velocity_44,rest_48,position_4c,angle_50,velocity_58,torque_5c,angle_60,velocity_68,torque_6c;
};
struct ssx3_player_step_time;
int ssx3_grid_class14_integrate_time(struct ssx3_grid_class14_motion *,const struct ssx3_player_step_time *);
void ssx3_grid_class14_integrate(struct ssx3_grid_class14_motion *,int32_t frequency);
#endif
