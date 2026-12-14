#ifndef SSX3_NATIVE_FONT_DRAW_H
#define SSX3_NATIVE_FONT_DRAW_H

#include "rendering/fonts/glyph_producer.h"
#include "services/startup/font_load.h"

/* Native font style and its immutable loaded data. The renderer's texture
 * table owns texture_selector throughout this instance's drawing lifetime. */
struct ssx3_native_font_instance {
    struct ssx3_loaded_font *asset;
    int16_t texture_selector;
    float base_scale_x, base_scale_y;
    float scale_x, scale_y;
    float shadow_x, shadow_y;
    float color[4], shadow_color[4];
};
void ssx3_native_font_style_init(struct ssx3_native_font_instance *,
                                 struct ssx3_loaded_font *, int16_t);
/* Text ownership admits a complete NUL-terminated native byte/UTF16 string
 * before entry. These functions preserve partial glyph emission on capacity. */
void ssx3_native_font_draw8(struct ssx3_renderer *, struct ssx3_command_banks *,
                            struct ssx3_native_font_instance *, float, float,
                            const uint8_t *);
void ssx3_native_font_draw16(struct ssx3_renderer *, struct ssx3_command_banks *,
                             struct ssx3_native_font_instance *, float, float,
                             const uint16_t *);

#endif
