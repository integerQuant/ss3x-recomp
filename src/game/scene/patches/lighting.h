#ifndef SSX3_NATIVE_PATCH_LIGHTING_H
#define SSX3_NATIVE_PATCH_LIGHTING_H
struct ssx3_quadratic_lighting;
#include <stdint.h>
/* The selected scene entry owns either an RGBA float tint or a byte RGB
 * tint. The process owner supplies the live fallback ARGB vector. */
struct ssx3_patch_tint_source {
 const float *preferred_rgba;
 const uint8_t *fallback_rgb;
};
void ssx3_native_patch_tint(const struct ssx3_patch_tint_source *,
 const float fallback_argb[4],float live_color_scale,float out_argb[4]);
/* The actual caller supplies its separate, live ARGB tint and the command's
 * captured lighting. They are distinct owners during this operation. */
void ssx3_native_patch_lighting_tint(struct ssx3_quadratic_lighting *,const float tint_argb[4]);
#endif
