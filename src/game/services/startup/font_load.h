#ifndef SSX3_NATIVE_FONT_LOAD_H
#define SSX3_NATIVE_FONT_LOAD_H

#include "rendering/fonts/font_data.h"

/* FFN bytes are used only during load. The font owns decoded glyphs and the
 * square RGBA8 atlas until its native texture has copied the atlas. Queued
 * text commands contain produced vertices and never retain a font pointer. */
struct ssx3_loaded_font {
    struct ssx3_native_font lookup;
    uint8_t *atlas_rgba;
    size_t atlas_bytes;
    unsigned atlas_size;
    float origin_x, origin_y, uv_scale;
    int32_t line_height;
};

enum ssx3_font_load_result {
    SSX3_FONT_LOADED, SSX3_FONT_ARGUMENT, SSX3_FONT_FORMAT,
    SSX3_FONT_BOUNDS, SSX3_FONT_ALLOCATION
};
enum ssx3_font_load_result ssx3_native_font_load(struct ssx3_loaded_font *,
                                                const void *, size_t);
void ssx3_native_font_close(struct ssx3_loaded_font *);

#endif
