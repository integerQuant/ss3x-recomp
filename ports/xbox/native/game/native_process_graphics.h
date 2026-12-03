#ifndef SSX3_NATIVE_PROCESS_GRAPHICS_H
#define SSX3_NATIVE_PROCESS_GRAPHICS_H
#include "native_graphics_owner.h"

/* The Source actor owns the endpoint and the device below it. MAIN owns and
 * pumps the existing window/core throughout these calls. After initialization
 * the same graphics object is passed to the real renderer constructor. */
struct ssx3_native_process_graphics {
 struct ssx3_graphics graphics;
 unsigned initialized;
};
/* Typed reconstruction of 205F90. The zeroed owner is stable until close;
 * any failure retains the real endpoint/partial native device for cleanup.
 * This is a function in the game call graph, not an alternate startup loop. */
int ssx3_native_process_graphics_initialize(struct ssx3_native_process_graphics *,
 ssx3_startup_native_graphics *);
/* Renderer, input and every image/resource reader must already be retired.
 * Pending work is settled without continuing the failed game initializer. */
int ssx3_native_process_graphics_close(struct ssx3_native_process_graphics *);
#endif
