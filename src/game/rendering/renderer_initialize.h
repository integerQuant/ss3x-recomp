#ifndef SSX3_NATIVE_RENDERER_INITIALIZE_H
#define SSX3_NATIVE_RENDERER_INITIALIZE_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_renderer_owner;
struct ssx3_native_view_matrix_stack;
/* All external inputs are owned/admitted by the real startup actor. Failure
 * retains any partial native owners for their actual teardown path. */
int ssx3_renderer_initialize_resources(struct ssx3_renderer_owner *,
 struct ssx3_native_view_matrix_stack *,float (*view_backing)[16],size_t view_capacity,
 const uint8_t gamma_curve[256]);
#endif
