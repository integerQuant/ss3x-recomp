#ifndef SSX3_NATIVE_PRESENTATION_TIMING_H
#define SSX3_NATIVE_PRESENTATION_TIMING_H
#include "platform/common/frame_clock.h"
struct ssx3_startup_native_graphics_producer;
int ssx3_startup_native_graphics_pacing(const struct ssx3_startup_native_graphics_producer *,ssx3_frame_clock_frame *);
#endif
