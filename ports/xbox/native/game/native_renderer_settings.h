#ifndef SSX3_NATIVE_RENDERER_SETTINGS_H
#define SSX3_NATIVE_RENDERER_SETTINGS_H
#include <stdint.h>
struct ssx3_renderer_owner;
/* Actual 1B31D0 operation. The caller holds the renderer's real Source
 * operation admission for the duration. 1B9D20 already exists in native_camera. */
void ssx3_native_renderer_set_viewport_offset(struct ssx3_renderer_owner *,int32_t x,int32_t y);
#endif
