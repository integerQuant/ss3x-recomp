#ifndef SSX3_NATIVE_PARTICLE_NOISE_H
#define SSX3_NATIVE_PARTICLE_NOISE_H
/* Process-owned noise values used by the actual particle update. */
#include <stdint.h>
struct ssx3_particle_noise { float samples[161]; float frequency; };
/* One real process owner: other converted consumers of the original LCG
 * and noise table must share this same object. */
struct ssx3_particle_process_inputs { struct ssx3_particle_noise noise; uint32_t lcg_state; };
void ssx3_particle_process_inputs_initialize(struct ssx3_particle_process_inputs *);
void ssx3_particle_noise_initialize(struct ssx3_particle_noise *);
/* 11EC70 with three octaves. The original signed remainder can index before
 * the noise array; admission refuses that unconverted input case. */
int ssx3_particle_noise_three(const struct ssx3_particle_noise *,float input,float *out);
#endif
