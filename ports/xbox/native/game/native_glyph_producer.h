#ifndef SSX3_NATIVE_GLYPH_PRODUCER_H
#define SSX3_NATIVE_GLYPH_PRODUCER_H
#include "native_renderer_internal.h"
#include "native_command_banks.h"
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
/* 0A60F0. The loaded font owner admits lookup backing once; the returned
 * glyph is borrowed until that owner closes. The original lower-range miss
 * is NULL, while a sparse miss returns the actual fallback, which may be NULL. */
const struct ssx3_native_glyph *ssx3_native_font_find_glyph(
 const struct ssx3_native_font *,uint16_t codepoint);
struct ssx3_glyph_vertex { float x,y,z; uint32_t color; float u,v; };
_Static_assert(sizeof(struct ssx3_glyph_vertex)==24,"native glyph vertex stream layout");
struct ssx3_glyph_text {
 const void *data; size_t units; unsigned unit_bytes;
};
struct ssx3_glyph_draw {
 const struct ssx3_native_font *font; float x,y;
 struct ssx3_glyph_text text;
 float scale_x,scale_y,scale_u,scale_v;
 const float *color; float depth;
 const struct ssx3_render_state *state;
};
/* 1D07D0 inputs in authenticated argument order. `text_step_bytes` is the
 * original byte stride: only value 1 selects an 8-bit read, every other
 * value selects a 16-bit little-endian read and advances by that exact value.
 * The font/text owner admits every accessible byte at the operation boundary. */
struct ssx3_projected_glyph_draw {
 const struct ssx3_native_font *font; float x,y;
 const uint8_t *text; float scale_x,scale_y,scale_u,scale_v;
 uint32_t text_step_bytes; const float *color; float depth;
 const struct ssx3_render_state *state;
};
void ssx3_native_produce_projected_glyphs(struct ssx3_renderer *,struct ssx3_command_banks *,
                                          const struct ssx3_projected_glyph_draw *);
int ssx3_renderer_projected_glyph_disabled(const struct ssx3_renderer *);
/* These owner operations are pending connected renderer conversion. Vertex and
 * command storage is allocated at bank creation and held through real GPU use. */
int ssx3_renderer_glyph_pools_open(struct ssx3_renderer *);
void ssx3_renderer_glyph_pools_close(struct ssx3_renderer *);
void ssx3_renderer_glyph_pool_reset(struct ssx3_renderer *,unsigned);
int ssx3_renderer_glyph_disabled(const struct ssx3_renderer *);
const struct ssx3_render_state *ssx3_renderer_default_state(struct ssx3_renderer *);
unsigned ssx3_renderer_select_state_snapshot(struct ssx3_renderer *);
float ssx3_renderer_snapshot_depth_scale(struct ssx3_renderer *, unsigned);
int ssx3_renderer_can_reserve_glyph_vertices(struct ssx3_renderer *, unsigned);
int ssx3_renderer_glyph_source_allows(struct ssx3_renderer *);
int ssx3_renderer_glyph_backing_available(struct ssx3_renderer *);
struct ssx3_glyph_vertex *ssx3_renderer_reserve_glyph_vertices(struct ssx3_renderer *, unsigned, uint16_t *);
struct ssx3_glyph_command *ssx3_renderer_reserve_glyph(struct ssx3_renderer *);
int ssx3_renderer_link_previous_glyph(struct ssx3_renderer *,struct ssx3_glyph_command *);
void ssx3_renderer_account_glyph(struct ssx3_renderer *);
void ssx3_renderer_native_fail(struct ssx3_renderer *);
/* Numeric operations must reproduce authenticated original effective FP
 * policy, order and binary32 stores; implementations belong to FP conversion. */
float ssx3_native_original_mul_f32(float,float);
float ssx3_native_original_mul_add_f32(float,float,float);
/* Multiply by binary32 255.0 and apply the original 212958 conversion. */
uint32_t ssx3_native_original_color_component(float);
/* Caller owns valid NUL-terminated text within units and a loaded font. The
 * original operation has no typed return. Partial output remains committed. */
void ssx3_native_produce_glyphs(struct ssx3_renderer *,struct ssx3_command_banks *,
                                  const struct ssx3_glyph_draw *);
#endif
