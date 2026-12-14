#include "rendering/fonts/glyph_producer.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>
#include <xmmintrin.h>

/* 0A60F0: lower codepoints have no glyph, the first range is dense and the
 * rest sorted; a miss in the sparse range uses the font's actual fallback. */
const struct ssx3_native_glyph *ssx3_native_font_find_glyph(const struct ssx3_native_font *font, uint16_t code)
{
 if ((int32_t)code < font->first) return NULL;
 if ((int32_t)code <= font->last) return &font->glyphs[(size_t)((int32_t)code-font->first)];
 size_t lo=(size_t)(font->last-font->first), hi=font->count;
 do {
  size_t middle=(lo+hi)/2; uint16_t found=font->glyphs[middle].codepoint;
  if (code==found) return &font->glyphs[middle];
  if (code<found) hi=middle; else lo=middle+1;
 } while (lo<hi);
 return font->fallback;
}
void ssx3_native_produce_glyphs(struct ssx3_renderer *renderer,
 struct ssx3_command_banks *banks,const struct ssx3_glyph_draw *draw)
{
 if (ssx3_renderer_glyph_disabled(renderer) || !draw->text.data) return;
 const struct ssx3_render_state *state=draw->state?draw->state:ssx3_renderer_default_state(renderer);
 uint32_t green=ssx3_native_original_color_component(draw->color[1])&255u;
 uint32_t red=ssx3_native_original_color_component(draw->color[0]);
 uint32_t blue=ssx3_native_original_color_component(draw->color[2])&255u;
 uint32_t alpha=ssx3_native_original_color_component(draw->color[3])&255u;
 uint32_t color=(((red<<8)|green)<<8|blue)<<8|alpha;
 unsigned matrix=ssx3_renderer_select_state_snapshot(renderer);
 if (ssx3_renderer_has_error(renderer)) return;
 float x=draw->x; unsigned emitted=0;
 for (size_t i=0;i<draw->text.units;++i) {
  uint16_t code=draw->text.unit_bytes==1?((const uint8_t *)draw->text.data)[i]:
                                           ((const uint16_t *)draw->text.data)[i];
  if (!code) break;
  const struct ssx3_native_glyph *g=ssx3_native_font_find_glyph(draw->font,code);
  if (!g) continue;
  /* Original checks record capacity for every glyph, including subsequent
   * glyphs in the same command chain, before taking the vertex allocation. */
  if (!ssx3_renderer_can_reserve_glyph_vertices(renderer,4) ||
      !ssx3_renderer_glyph_source_allows(renderer) ||
      banks->bank[(unsigned)(renderer->frame_number%2)].used==SSX3_RENDER_COMMAND_CAPACITY) break;
  if (!ssx3_renderer_glyph_backing_available(renderer)) {ssx3_renderer_native_fail(renderer);return;}
  uint16_t first;
  struct ssx3_glyph_vertex *v=ssx3_renderer_reserve_glyph_vertices(renderer,4,&first);
  float x0=ssx3_native_original_mul_add_f32((float)g->offset_x,draw->scale_x,x);
  float x1=ssx3_native_original_mul_add_f32((float)g->width,draw->scale_x,x0);
  float y0=ssx3_native_original_mul_add_f32((float)g->offset_y,draw->scale_y,draw->y);
  float y1=ssx3_native_original_mul_add_f32((float)g->height,draw->scale_y,y0);
  float z=ssx3_native_original_mul_f32(draw->depth,ssx3_renderer_snapshot_depth_scale(renderer,matrix));
  float u0=ssx3_native_original_mul_f32((float)g->u,draw->scale_u);
  float u1=ssx3_native_original_mul_add_f32((float)g->width,draw->scale_u,u0);
  float v0=ssx3_native_original_mul_f32((float)g->v,draw->scale_v);
  float v1=ssx3_native_original_mul_add_f32((float)g->height,draw->scale_v,v0);
  v[0]=(struct ssx3_glyph_vertex){x0,y0,z,color,u0,v0};
  v[1]=(struct ssx3_glyph_vertex){x1,y0,z,color,u1,v0};
  v[2]=(struct ssx3_glyph_vertex){x0,y1,z,color,u0,v1};
  v[3]=(struct ssx3_glyph_vertex){x1,y1,z,color,u1,v1};
  x=ssx3_native_original_mul_add_f32((float)g->advance,draw->scale_x,x);
  struct ssx3_glyph_command *cmd=ssx3_renderer_reserve_glyph(renderer);
  cmd->next=NULL;cmd->mode=0;cmd->first_vertex=(int16_t)first;
  if (emitted) {
   if (!ssx3_renderer_link_previous_glyph(renderer,cmd)) {ssx3_renderer_native_fail(renderer);return;}
  } else {
   struct ssx3_render_state queued=*state;
   struct ssx3_command_record *record=ssx3_command_bank_reserve(renderer,banks,&queued);
   if (!record||!ssx3_command_record_attach_live_textures(record,&cmd->base)) { ssx3_renderer_native_fail(renderer); return; }
  }
  ssx3_renderer_account_glyph(renderer);
  emitted=1;
 }
}

void ssx3_native_produce_projected_glyphs(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
                                         const struct ssx3_projected_glyph_draw *draw)
{
 if (ssx3_renderer_projected_glyph_disabled(r) || !draw->text) return;
 const struct ssx3_render_state *state=draw->state?draw->state:ssx3_renderer_default_state(r);
 unsigned slot=ssx3_renderer_select_state_snapshot(r);
 if (ssx3_renderer_has_error(r)) return;
 const struct ssx3_matrix_slot *snapshot=&r->matrix_banks[(unsigned)(r->frame_number%2)][slot];
 float axis_x=ssx3_native_original_project_axis(snapshot->key.viewport[2],snapshot->first_transform[0],draw->scale_x,0.25f);
 float axis_y=ssx3_native_original_project_axis(snapshot->key.viewport[3],snapshot->first_transform[5],draw->scale_y,-0.25f);
 uint32_t green=ssx3_native_original_color_component(draw->color[1])&255u;
 uint32_t red=ssx3_native_original_color_component(draw->color[0]);
 uint32_t blue=ssx3_native_original_color_component(draw->color[2])&255u;
 uint32_t alpha=ssx3_native_original_color_component(draw->color[3])&255u;
 uint32_t color=(((red<<8)|green)<<8|blue)<<8|alpha;
 float x=draw->x; const uint8_t *text=draw->text;
 for (;;) {
  uint16_t code;
  if (draw->text_step_bytes==1) code=*text;
  else memcpy(&code,text,sizeof code);
  if (!code) return;
  const struct ssx3_native_glyph *g=ssx3_native_font_find_glyph(draw->font,code);
  text+=draw->text_step_bytes;
  if (!g) continue;
  if (!ssx3_renderer_can_reserve_glyph_vertices(r,4) ||
      !ssx3_renderer_glyph_source_allows(r) ||
      banks->bank[(unsigned)(r->frame_number%2)].used==SSX3_RENDER_COMMAND_CAPACITY) return;
  if (!ssx3_renderer_glyph_backing_available(r)) {ssx3_renderer_native_fail(r);return;}
  float center[4];
  center[0]=ssx3_native_original_glyph_center((float)g->width,(float)g->offset_x,draw->scale_x,x);
  center[1]=ssx3_native_original_glyph_center((float)g->height,(float)g->offset_y,draw->scale_y,draw->y);
  center[2]=draw->depth;center[3]=1.0f;
  x=ssx3_native_original_mul_add_f32((float)g->advance,draw->scale_x,x);
  float projected[4];
  ssx3_native_project_vector(projected,center,r->camera->first_transform);
  float inverse_w=ssx3_native_original_div_f32(1.0f,projected[3]);
  float half_x=ssx3_native_original_mul3_f32((float)g->width,inverse_w,axis_x);
  float half_y=ssx3_native_original_mul3_f32((float)g->height,inverse_w,axis_y);
  uint16_t first;
  struct ssx3_glyph_vertex *v=ssx3_renderer_reserve_glyph_vertices(r,4,&first);
  float u0=ssx3_native_original_mul_f32((float)g->u,draw->scale_u);
  float v0=ssx3_native_original_mul_f32((float)g->v,draw->scale_v);
  float u1=ssx3_native_original_mul_f32((float)((unsigned)g->u+g->width),draw->scale_u);
  float v1=ssx3_native_original_mul_f32((float)((unsigned)g->v+g->height),draw->scale_v);
  float nx=ssx3_native_original_negate_f32(half_x);
  float ny=ssx3_native_original_negate_f32(half_y);
  float xyz[4];
  __m128 origin=_mm_loadu_ps(center);
  _mm_storeu_ps(xyz,_mm_add_ps(origin,_mm_setr_ps(nx,ny,0.0f,0.0f)));
  v[0]=(struct ssx3_glyph_vertex){xyz[0],xyz[1],xyz[2],color,u0,v0};
  _mm_storeu_ps(xyz,_mm_add_ps(origin,_mm_setr_ps(half_x,ny,0.0f,0.0f)));
  v[1]=(struct ssx3_glyph_vertex){xyz[0],xyz[1],xyz[2],color,u1,v0};
  _mm_storeu_ps(xyz,_mm_add_ps(origin,_mm_setr_ps(nx,half_y,0.0f,0.0f)));
  v[2]=(struct ssx3_glyph_vertex){xyz[0],xyz[1],xyz[2],color,u0,v1};
  _mm_storeu_ps(xyz,_mm_add_ps(origin,_mm_setr_ps(half_x,half_y,0.0f,0.0f)));
  v[3]=(struct ssx3_glyph_vertex){xyz[0],xyz[1],xyz[2],color,u1,v1};
  struct ssx3_glyph_command *cmd=ssx3_renderer_reserve_glyph(r);
  cmd->next=NULL;cmd->mode=0;cmd->first_vertex=(int16_t)first;
  ssx3_renderer_account_glyph(r);
  struct ssx3_render_state queued=*state;
  struct ssx3_command_record *record=ssx3_command_bank_reserve(r,banks,&queued);
  if (!record||!ssx3_command_record_attach_live_textures(record,&cmd->base)) {ssx3_renderer_native_fail(r);return;}
 }
}
