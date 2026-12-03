#ifndef SSX3_NATIVE_FOG_H
#define SSX3_NATIVE_FOG_H
#include <stdint.h>

enum ssx3_fog_curve { SSX3_FOG_LINEAR, SSX3_FOG_EXPONENTIAL, SSX3_FOG_EXPONENTIAL_SQUARED };
/* Semantic game coefficients generated at the actual fog-state update.
 * Layout also supplies the named Vulkan uniform following the common 208-byte prefix. */
struct ssx3_native_fog_uniforms {
    float parameters[4]; /* intercept, slope; remaining components reserved */
    uint32_t control[4]; /* enabled, curve, absolute result; remaining component reserved */
};
struct ssx3_native_fog_input {
    uint32_t enabled, mode;
    float start, end, density;
};
void ssx3_native_fog_coefficients(struct ssx3_native_fog_uniforms *,
                                  const struct ssx3_native_fog_input *);
#endif
