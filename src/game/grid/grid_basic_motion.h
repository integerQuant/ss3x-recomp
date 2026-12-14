#ifndef SSX3_NATIVE_GRID_BASIC_MOTION_H
#define SSX3_NATIVE_GRID_BASIC_MOTION_H
#include <stdint.h>
/* 1E32B0 derived state; common animated position is owned by its base. */
struct ssx3_grid_basic_motion {
 int16_t mode;uint8_t enabled,finished;int32_t delay;
 float step,lower,upper;
};
void ssx3_grid_basic_motion_step(struct ssx3_grid_basic_motion *,float *position,float *previous);
#endif
