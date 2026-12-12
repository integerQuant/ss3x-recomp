#ifndef SSX3_NATIVE_FE_SETUP_POSE_H
#define SSX3_NATIVE_FE_SETUP_POSE_H
#include <stdint.h>
struct ssx3_native_first_state;
/* 89A90's two real per-context bytes; initialized by 899F0/8B8B0. */
struct ssx3_fe_setup_pose { uint8_t initial_animation,visible,audio_pending; };
int ssx3_fe_setup_update_pose(struct ssx3_native_first_state *,unsigned,struct ssx3_fe_setup_pose *,int *);
#endif
