#ifndef SSX3_NATIVE_PHYSICS_STAMP_H
#define SSX3_NATIVE_PHYSICS_STAMP_H
#include <stdint.h>
struct ssx3_native_physics_stamp {uint64_t owner,epoch,step;unsigned rate;uint32_t legacy_tick;};
int ssx3_native_physics_stamp_validate(const struct ssx3_native_physics_stamp *);
#endif
