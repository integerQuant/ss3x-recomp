#ifndef SSX3_NATIVE_AUDIO_PITCH_H
#define SSX3_NATIVE_AUDIO_PITCH_H
#include <stdint.h>
/* Source 2514DD/24E597/258DBE for the actual game frequency domain.
 * Uses guest x87 rounding-control bits, preserving the host FP environment.
 * Unsupported guest precision, unmasked exceptions and values outside the mapped Source call domain
 * decline without changing output. Parent/3D additions are a separate join. */
int ssx3_audio_source_pitch(uint32_t requested,uint32_t default_rate,uint16_t guest_cw,int32_t *out);
/* The currently mapped flags=0, no-parent/no-3D voice path applies 259BCC
 * clamp after the original frequency conversion. */
int ssx3_audio_source_pitch_2d(uint32_t,uint32_t,uint16_t,int32_t *);
#endif
