#ifndef SSX3_NATIVE_FONT_RESOURCE_H
#define SSX3_NATIVE_FONT_RESOURCE_H
#include "rendering/fonts/font_draw.h"
#include "rendering/textures/texture_table.h"
struct ssx3_native_font_resource {
 struct ssx3_loaded_font data;
 struct ssx3_native_font_instance style;
 int32_t texture_id;
 unsigned constructed;
};
struct ssx3_font_resource_outcome {
 enum ssx3_font_load_result font;
 struct ssx3_texture_load_outcome texture;
};
/* Fresh native object: source1B0D50 style defaults and absent texture. */
void ssx3_native_font_resource_initialize(struct ssx3_native_font_resource *);
int ssx3_native_font_resource_load(struct ssx3_renderer *,struct ssx3_native_font_resource *,
 const char *,const void *,size_t,struct ssx3_font_resource_outcome *);
/* Queued glyph vertices contain no font pointer. The renderer's real texture
 * bindings/draws hold their own image leases across this original font release. */
int ssx3_native_font_resource_close(struct ssx3_renderer *,struct ssx3_native_font_resource *);
#endif
