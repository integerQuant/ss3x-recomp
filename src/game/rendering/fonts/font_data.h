#ifndef SSX3_NATIVE_FONT_DATA_H
#define SSX3_NATIVE_FONT_DATA_H
#include <stddef.h>
#include <stdint.h>
/* Native font backing is decoded and validated once when loaded; entries are
 * owned by the font during production. Queued commands retain only vertices. */
struct ssx3_native_glyph {
 uint16_t codepoint; uint8_t width, height; uint16_t u, v;
 int8_t advance, offset_x, offset_y; uint8_t unused;
};
struct ssx3_native_font {
 const struct ssx3_native_glyph *glyphs, *fallback;
 size_t count; int32_t first, last;
};
#endif
