#include "services/startup/font_load.h"
#include "services/numeric/renderer_numeric.h"

#include <stdlib.h>
#include <string.h>

static uint16_t le16(const unsigned char *p)
{
    return (uint16_t)((uint16_t)p[0] | (uint16_t)p[1] << 8);
}

static uint32_t le32(const unsigned char *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static int8_t signed_byte(unsigned char byte)
{
    int8_t result;
    memcpy(&result, &byte, sizeof result);
    return result;
}

static int range(size_t bytes, size_t offset, size_t count)
{
    return offset <= bytes && count <= bytes - offset;
}

void ssx3_native_font_close(struct ssx3_loaded_font *font)
{
    if (!font) return;
    free(font->atlas_rgba);
    free((void *)font->lookup.glyphs);
    memset(font, 0, sizeof *font);
}

enum ssx3_font_load_result ssx3_native_font_load(struct ssx3_loaded_font *out,
                                                const void *data, size_t bytes)
{
    if (!out || !data || out->lookup.glyphs || out->atlas_rgba)
        return SSX3_FONT_ARGUMENT;
    const unsigned char *file = data;
    if (!range(bytes, 0, 32)) return SSX3_FONT_BOUNDS;
    if (memcmp(file, "FNTF", 4)) return SSX3_FONT_FORMAT;
    unsigned count = le16(file + 10);
    if (!count || count > INT16_MAX) return SSX3_FONT_FORMAT;
    size_t glyph_offset = le32(file + 20), image_offset = le32(file + 28);
    if (!range(bytes, glyph_offset, (size_t)count * 12) ||
        !range(bytes, image_offset, 16)) return SSX3_FONT_BOUNDS;
    const unsigned char *image = file + image_offset;
    unsigned width = le16(image + 4), height = le16(image + 6);
    if (!width || width > INT16_MAX || !height || height > INT16_MAX)
        return SSX3_FONT_FORMAT;
    size_t pixels_offset = image_offset + 16;
    if (le32(image + 12) & 0x1000u) {
        if (!range(bytes, image_offset, 20)) return SSX3_FONT_BOUNDS;
        uint32_t relative = le32(image + 16);
        if (relative > bytes - image_offset) return SSX3_FONT_BOUNDS;
        pixels_offset = image_offset + relative;
    }
    size_t row_bytes = width / 2;
    if (!range(bytes, pixels_offset, row_bytes * height)) return SSX3_FONT_BOUNDS;

    /* 1B0E00 chooses a power of two STRICTLY above height, then the larger
     * of that value and width. Do not silently use the usual ceil-power2. */
    unsigned size = 2;
    while (size <= height) size *= 2;
    if (size < width) size = width;
    if (size > 4096) return SSX3_FONT_BOUNDS;
    struct ssx3_loaded_font made = {0};
    struct ssx3_native_glyph *glyphs = calloc(count, sizeof *glyphs);
    if (!glyphs) return SSX3_FONT_ALLOCATION;
    made.lookup.glyphs = glyphs;
    made.lookup.count = count;
    made.origin_x = (float)signed_byte(file[16]);
    made.origin_y = (float)signed_byte(file[17]);
    size_t space_offset = 0;
    for (unsigned i = 0; i < count; ++i) {
        const unsigned char *p = file + glyph_offset + (size_t)i * 12;
        struct ssx3_native_glyph *g = &glyphs[i];
        g->codepoint = le16(p);
        if (!i) made.lookup.first = made.lookup.last = g->codepoint;
        else if ((int32_t)g->codepoint == made.lookup.last + 1)
            ++made.lookup.last;
        if (g->codepoint == 32) space_offset = (size_t)i * 12;
        if (g->codepoint == 172) made.lookup.fallback = g;
        /* The nonbreaking-space substitution reads the original packed
         * space metrics, not a mutable decoded glyph or its codepoint. */
        if (g->codepoint == 160) p = file + glyph_offset + space_offset;
        g->width = p[2]; g->height = p[3];
        g->u = le16(p + 4); g->v = le16(p + 6);
        g->advance = signed_byte(p[8]);
        g->offset_x = signed_byte(p[9]); g->offset_y = signed_byte(p[10]);
        int32_t bottom = (int32_t)g->height + g->offset_y;
        if (bottom > made.line_height) made.line_height = bottom;
    }

    /* Ownership and all ranges are established above. Ordinary decoding now
     * writes directly to native backing; no word-level compatibility policy. */
    made.atlas_bytes = (size_t)size * size * 4;
    made.atlas_rgba = calloc(1, made.atlas_bytes);
    if (!made.atlas_rgba) {
        ssx3_native_font_close(&made);
        return SSX3_FONT_ALLOCATION;
    }
    made.atlas_size = size;
    float size_f = ssx3_native_original_i32_f32((int32_t)size);
    made.uv_scale = ssx3_native_original_div_f32(1.0f, size_f);
    const unsigned char *source = file + pixels_offset;
    uint8_t *destination = made.atlas_rgba;
    for (unsigned y = 0; y < height; ++y) {
        for (unsigned x = 0; x < width / 2; ++x) {
            unsigned packed = *source++;
            /* Original native texture content is A4R4G4B4 white with each
             * source nibble as alpha. Decode that format at this boundary;
             * graphics callers receive ordinary RGBA8 pixels. */
            destination[0] = destination[1] = destination[2] = 255;
            destination[3] = (uint8_t)((packed & 15u) * 17u);
            destination += 4;
            destination[0] = destination[1] = destination[2] = 255;
            destination[3] = (uint8_t)((packed >> 4) * 17u);
            destination += 4;
        }
        /* This also preserves the source's odd-width cursor arithmetic. */
        destination += (size - width) * 4u;
    }
    *out = made;
    return SSX3_FONT_LOADED;
}
