#ifndef SSX3_NATIVE_FE_UBER_POSE_H
#define SSX3_NATIVE_FE_UBER_POSE_H
#include <stdint.h>
struct ssx3_native_first_state;
int ssx3_fe_uber_update_pose(struct ssx3_native_first_state *,unsigned player,uint8_t *initialized,int *error);
#endif
