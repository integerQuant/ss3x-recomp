#ifndef SSX3_NATIVE_PARTICLE_SELECTION_H
#define SSX3_NATIVE_PARTICLE_SELECTION_H
#include <stdint.h>
struct ssx3_particle_noise;
struct ssx3_menu_particle_effect;
/* 134C6C–134DA0: actual effect gates and their process-owned noise/RNG.
 * A negative noise-table index is an explicit native admission failure. */
int ssx3_menu_particle_select(struct ssx3_menu_particle_effect *,float distance,
 struct ssx3_particle_noise *,uint32_t *process_rng,uint8_t *selected);
#endif
