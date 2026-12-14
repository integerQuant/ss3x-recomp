#include "rendering/fonts/font_draw.h"
#include "services/numeric/renderer_numeric.h"

void ssx3_native_font_style_init(struct ssx3_native_font_instance *font,
                                 struct ssx3_loaded_font *asset, int16_t texture)
{
    *font = (struct ssx3_native_font_instance){
        .asset = asset, .texture_selector = texture,
        .base_scale_x = 1.0f, .base_scale_y = 1.0f,
        .scale_x = 1.0f, .scale_y = 1.0f,
        .color = {1.0f, 1.0f, 1.0f, 1.0f},
        .shadow_color = {1.0f, 0.0f, 0.0f, 0.0f}
    };
}

/* 1B0F50/1B10B0 share their body; only the renderer virtual chosen differs.
 * Their respective 1C3220/1C3260 targets insert byte stride 1 or 2 and a null
 * optional state before calling the projected glyph producer. */
static void draw_text(struct ssx3_renderer *r, struct ssx3_command_banks *banks,
                        struct ssx3_native_font_instance *font, float x, float y,
                        const uint8_t *text, unsigned step)
{
    r->current_draw_state->texture_id[0] = font->texture_selector;
    float center_y = ssx3_native_original_mul_add_f32(font->asset->origin_y,
                                                       font->scale_y, y);
    float center_x = ssx3_native_original_mul_add_f32(font->asset->origin_x,
                                                       font->scale_x, x);
    struct ssx3_projected_glyph_draw draw = {
        .font = &font->asset->lookup, .x = center_x, .y = center_y,
        .text = text, .scale_x = font->scale_x, .scale_y = font->scale_y,
        .scale_u = font->asset->uv_scale, .scale_v = font->asset->uv_scale,
        .text_step_bytes = step, .color = font->color, .depth = 0.0f
    };
    if (!ssx3_native_float_equal(font->shadow_x, 0.0f) ||
        !ssx3_native_float_equal(font->shadow_y, 0.0f)) {
        struct ssx3_render_state *state = r->current_draw_state;
        uint32_t priority = state->sort_mode >> 26;
        uint32_t shadow_priority = priority ? priority - 1 : 0;
        state->sort_mode = (state->sort_mode & 0x03ffffffu) |
                          (shadow_priority << 26);
        /* Source computes/stores the y adjustment before x. The emitted
         * shadow uses its own color while retaining the same font/UV state. */
        draw.y = ssx3_native_original_add_f32(center_y, font->shadow_y);
        draw.x = ssx3_native_original_add_f32(center_x, font->shadow_x);
        draw.color = font->shadow_color;
        ssx3_native_produce_projected_glyphs(r, banks, &draw);
        state = r->current_draw_state;
        state->sort_mode = (state->sort_mode & 0x03ffffffu) | (priority << 26);
        if (ssx3_renderer_has_error(r)) return;
        draw.x = center_x; draw.y = center_y; draw.color = font->color;
    }
    /* The original reloads these style fields after the shadow call. */
    draw.scale_x = font->scale_x; draw.scale_y = font->scale_y;
    draw.scale_u = font->asset->uv_scale; draw.scale_v = font->asset->uv_scale;
    ssx3_native_produce_projected_glyphs(r, banks, &draw);
}

void ssx3_native_font_draw8(struct ssx3_renderer *r, struct ssx3_command_banks *banks,
                            struct ssx3_native_font_instance *font, float x, float y,
                            const uint8_t *text)
{
    draw_text(r, banks, font, x, y, text, 1);
}

void ssx3_native_font_draw16(struct ssx3_renderer *r, struct ssx3_command_banks *banks,
                             struct ssx3_native_font_instance *font, float x, float y,
                             const uint16_t *text)
{
    draw_text(r, banks, font, x, y, (const uint8_t *)text, 2);
}
