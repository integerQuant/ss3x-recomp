#ifndef SSX3_NATIVE_PATCH_WARP_H
#define SSX3_NATIVE_PATCH_WARP_H
#include <stdint.h>
/* Genuine process-owned 1C74D0 controls and eight live matrices. The process
 * initializer supplies its authenticated initial controls and zero backing;
 * later setters mutate these same fields. */
struct ssx3_patch_warp {
 float amplitude_primary,amplitude_secondary,amplitude_rotation,radial_factor;
 int32_t time_frequency_integer;
 float rotation_frequency,secondary_phase_frequency,spatial_frequency;
 float base_primary,angle_primary,angle_secondary;
 float matrices[8][16];
};
/* Frame is the renderer's live +771C game sequence; identity/axis are the
 * existing actual process math owners. Each matrix publishes in source order. */
int ssx3_patch_warp_update(struct ssx3_patch_warp *,uint32_t frame,
 const float identity[16],const float axis[3]);
#endif
