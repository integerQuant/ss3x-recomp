#ifndef SSX3_NATIVE_GRAPHICS_WAIT_H
#define SSX3_NATIVE_GRAPHICS_WAIT_H
#include "startup_native_graphics.h"
/* Join only the actual request already owned by this Source endpoint. The
 * original Reset/Present calls are synchronous. A finite host poll expiry
 * is not their completion; real native/cleanup failures remain failures. */
ssx3_native_graphics_outcome ssx3_graphics_join_operation(
 ssx3_startup_native_graphics_producer *,ssx3_native_graphics_outcome,
 ssx3_native_graphics_receipt *);
#endif
