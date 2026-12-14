#ifndef SSX3_NATIVE_ABORT_TEXTURE_H
#define SSX3_NATIVE_ABORT_TEXTURE_H
#include "rendering/fonts/glyph_producer.h"
#include "services/errors/abort_font.h"
#include "startup/graphics.h"
#include "rendering/textures/image_call.h"
struct ssx3_abort_texture {
 struct ssx3_native_texture *image;
 ssx3_native_graphics_outcome service;
 enum ssx3_vk_status status;
 struct ssx3_vk_error error;
};
/* The image slot remains authoritative even after an unsuccessful operation. */
int ssx3_abort_texture_create(struct ssx3_abort_texture *,ssx3_startup_native_graphics_producer *,const struct ssx3_native_abort_font *);
int ssx3_abort_texture_close(struct ssx3_abort_texture *,ssx3_startup_native_graphics_producer *);
#endif
