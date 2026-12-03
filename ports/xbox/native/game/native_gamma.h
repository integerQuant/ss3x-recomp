#ifndef SSX3_NATIVE_GAMMA_H
#define SSX3_NATIVE_GAMMA_H
#include <stdint.h>
struct ssx3_renderer;
/* Curve is title data decoded/admitted by its loader, not a guest address.
 * The native presentation owner retains the installed LUT for actual frames. */
int ssx3_renderer_gamma_initialize(struct ssx3_renderer *,const uint8_t curve[256]);
#endif
