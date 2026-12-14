#ifndef SSX3_NATIVE_ABORT_FONT_H
#define SSX3_NATIVE_ABORT_FONT_H
#include <stddef.h>
#include <stdint.h>
#include "rendering/fonts/font_data.h"
/* EA740/E9D70: this owner is separate from the regular menu font. */
struct ssx3_native_abort_font {
 struct ssx3_native_glyph *glyphs;
 size_t count;
 int32_t first, last, origin_x, origin_y, line_height;
 unsigned atlas_size,texture_size;
 uint8_t *atlas_rgba;
};
enum ssx3_abort_font_result { SSX3_ABORT_FONT_OK, SSX3_ABORT_FONT_ARGUMENT,
 SSX3_ABORT_FONT_FORMAT, SSX3_ABORT_FONT_BOUNDS, SSX3_ABORT_FONT_NOMEM };
enum ssx3_abort_font_result ssx3_native_abort_font_load(struct ssx3_native_abort_font *,const void *,size_t);
enum ssx3_abort_font_result ssx3_native_abort_font_load_executable(struct ssx3_native_abort_font *,const void *,size_t);
void ssx3_native_abort_font_close(struct ssx3_native_abort_font *);
#endif
