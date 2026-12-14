#include "rendering/geometry/rotated_quad.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>
/* 1D1E50: source is four vertices in a 48-byte stride on the shared stream. */
struct rotated_vertex { float center[3]; uint32_t color; float x,y,u,v; uint32_t untouched[4]; };
_Static_assert(sizeof(struct rotated_vertex)==48,"rotated vertex stride");
static uint32_t upper_clamped(float value)
{
 uint32_t bits=ssx3_native_original_color_component(value);int32_t signed_value;
 memcpy(&signed_value,&bits,sizeof bits);
 return signed_value>=255 ? 255u : bits;
}
void ssx3_native_produce_rotated_quads(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const struct ssx3_rotated_quad_input *in)
{
 if (r->globals->projected_glyph_disabled || in->count<=0) return;
 for (int32_t i=0;i<in->count;i++) {
  if (!ssx3_renderer_can_reserve_glyph_vertices(r,8) || !ssx3_renderer_glyph_source_allows(r) ||
      banks->bank[(unsigned)(r->frame_number%2)].used==SSX3_RENDER_COMMAND_CAPACITY) return;
  if (!ssx3_renderer_glyph_backing_available(r)) {ssx3_renderer_native_fail(r);return;}
  struct ssx3_glyph_command *cmd=ssx3_renderer_reserve_glyph(r);cmd->mode=1;
  struct ssx3_render_state state=*r->current_draw_state;
  struct ssx3_command_record *record=ssx3_command_bank_reserve(r,banks,&state);
  if (!record) {ssx3_renderer_native_fail(r);return;}
  uint16_t first;
  struct rotated_vertex *out=(struct rotated_vertex *)ssx3_renderer_reserve_glyph_vertices(r,8,&first);
  if (first&1u) {
   if (r->quad_vertices_used>=0x8000u) {ssx3_renderer_native_fail(r);return;}
   uint16_t unused_index;
   (void)ssx3_renderer_reserve_glyph_vertices(r,1,&unused_index);
  }
  float x,y;memcpy(&x,&in->extent[0],sizeof x);memcpy(&y,&in->extent[1],sizeof y);
  if(!ssx3_command_record_attach_live_textures(record,&cmd->base)){ssx3_renderer_native_fail(r);return;}
  cmd->first_vertex=(int16_t)((int16_t)first/2);cmd->next=NULL;
  float cosine,sine;
  if (!ssx3_native_original_sincos_f32(in->angle,&cosine,&sine)) {ssx3_renderer_native_fail(r);return;}
  memcpy(out[0].center,in->center,3*sizeof(float));
  uint32_t red=upper_clamped(in->color[0]);
  uint32_t green=upper_clamped(in->color[1]);
  uint32_t blue=upper_clamped(in->color[2]);
  uint32_t alpha=upper_clamped(in->color[3]);
  uint32_t color=(((red<<8)|(green&255u))<<8|(blue&255u))<<8|(alpha&255u);
  out[0].color=color;
  float ny=ssx3_native_original_negate_f32(y);
  float a=ssx3_native_original_mul_f32(ny,sine);
  float nx=ssx3_native_original_negate_f32(x);
  float b=ssx3_native_original_mul_f32(nx,cosine);
  out[0].x=ssx3_native_original_add_f32(b,a);
  float c=ssx3_native_original_mul_f32(ny,cosine);
  float d=ssx3_native_original_mul_f32(nx,sine);
  out[0].y=ssx3_native_original_sub_f32(c,d);
  memcpy(&out[0].u,&in->uv0[0],sizeof(float));memcpy(&out[0].v,&in->uv0[1],sizeof(float));
  float e=ssx3_native_original_mul_f32(cosine,x);
  memcpy(out[1].center,in->center,3*sizeof(float));out[1].color=color;
  out[1].x=ssx3_native_original_add_f32(e,a);
  float f=ssx3_native_original_mul_f32(sine,x);
  out[1].y=ssx3_native_original_sub_f32(c,f);
  memcpy(&out[1].u,&in->uv1[0],sizeof(float));memcpy(&out[1].v,&in->uv0[1],sizeof(float));
  float g=ssx3_native_original_mul_f32(sine,y);
  memcpy(out[2].center,in->center,3*sizeof(float));out[2].color=color;
  out[2].x=ssx3_native_original_add_f32(g,b);
  float h=ssx3_native_original_mul_f32(cosine,y);
  out[2].y=ssx3_native_original_sub_f32(h,d);
  memcpy(&out[2].u,&in->uv0[0],sizeof(float));memcpy(&out[2].v,&in->uv1[1],sizeof(float));
  memcpy(out[3].center,in->center,3*sizeof(float));out[3].color=color;
  out[3].x=ssx3_native_original_add_f32(g,e);
  out[3].y=ssx3_native_original_sub_f32(h,f);
  memcpy(&out[3].u,&in->uv1[0],sizeof(float));memcpy(&out[3].v,&in->uv1[1],sizeof(float));
  ssx3_renderer_account_glyph(r);
 }
}
void ssx3_native_produce_quad(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const struct ssx3_rotated_quad_input *in)
{
 if (r->globals->projected_glyph_disabled) return;
 if (!ssx3_renderer_can_reserve_glyph_vertices(r,8) || !ssx3_renderer_glyph_source_allows(r) ||
     banks->bank[(unsigned)(r->frame_number%2)].used==SSX3_RENDER_COMMAND_CAPACITY) return;
 if (!ssx3_renderer_glyph_backing_available(r)) {ssx3_renderer_native_fail(r);return;}
 struct ssx3_glyph_command *cmd=ssx3_renderer_reserve_glyph(r);cmd->mode=1;
 struct ssx3_render_state state=*r->current_draw_state;
 struct ssx3_command_record *record=ssx3_command_bank_reserve(r,banks,&state);
 if (!record) {ssx3_renderer_native_fail(r);return;}
 uint16_t first;
 struct rotated_vertex *out=(struct rotated_vertex *)ssx3_renderer_reserve_glyph_vertices(r,8,&first);
 if (first&1u) {
  if (r->quad_vertices_used>=0x8000u) {ssx3_renderer_native_fail(r);return;}
  uint16_t unused_index;(void)ssx3_renderer_reserve_glyph_vertices(r,1,&unused_index);
 }
 float x,y;memcpy(&x,&in->extent[0],sizeof x);memcpy(&y,&in->extent[1],sizeof y);
 if(!ssx3_command_record_attach_live_textures(record,&cmd->base)){ssx3_renderer_native_fail(r);return;}
 cmd->next=NULL;cmd->first_vertex=(int16_t)((int16_t)first/2);
 memcpy(out[0].center,in->center,3*sizeof(float));
 uint32_t red=upper_clamped(in->color[0]);
 uint32_t green=upper_clamped(in->color[1]);
 uint32_t blue=upper_clamped(in->color[2]);
 uint32_t alpha=upper_clamped(in->color[3]);
 uint32_t color=(((red<<8)|(green&255u))<<8|(blue&255u))<<8|(alpha&255u);
 float nx=ssx3_native_original_negate_f32(x);
 float ny=ssx3_native_original_negate_f32(y);
 memcpy(&out[0].x,&nx,sizeof nx);memcpy(&out[0].y,&ny,sizeof ny);out[0].color=color;
 memcpy(&out[0].u,&in->uv0[0],sizeof(float));memcpy(&out[0].v,&in->uv0[1],sizeof(float));
 memcpy(out[1].center,in->center,3*sizeof(float));out[1].color=color;
 memcpy(&out[1].x,&x,sizeof x);memcpy(&out[1].y,&ny,sizeof ny);
 memcpy(&out[1].u,&in->uv1[0],sizeof(float));memcpy(&out[1].v,&in->uv0[1],sizeof(float));
 memcpy(out[2].center,in->center,3*sizeof(float));out[2].color=color;
 memcpy(&out[2].x,&nx,sizeof nx);memcpy(&out[2].y,&y,sizeof y);
 memcpy(&out[2].u,&in->uv0[0],sizeof(float));memcpy(&out[2].v,&in->uv1[1],sizeof(float));
 memcpy(out[3].center,in->center,3*sizeof(float));out[3].color=color;
 memcpy(&out[3].x,&x,sizeof x);memcpy(&out[3].y,&y,sizeof y);
 memcpy(&out[3].u,&in->uv1[0],sizeof(float));memcpy(&out[3].v,&in->uv1[1],sizeof(float));
 ssx3_renderer_account_glyph(r);
}
