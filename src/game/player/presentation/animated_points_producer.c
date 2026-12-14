#include "player/presentation/animated_points_producer.h"
#include <stdlib.h>
#include <string.h>
static float float_bits(uint32_t bits) { float value;memcpy(&value,&bits,sizeof value);return value; }
int ssx3_renderer_animated_points_pools_open(struct ssx3_renderer *r)
{
 if (r->animated_points_pools[0] || r->animated_points_pools[1]) return 0;
 struct ssx3_animated_points_command *p=calloc(0x800,sizeof *p);if (!p) return 0;
 /* 1D1740 runs once per object; reuse intentionally preserves subsequent
  * values in fields that the producer does not overwrite. */
 for (unsigned i=0;i<0x800;i++) {
  p[i].base.ops=&ssx3_animated_points_command_ops;
  p[i].effect.color_scale[3]=1.0f;
  p[i].effect.time_control[2]=float_bits(0x402ccccdu);
  p[i].effect.motion_curve[0]=float_bits(0xbf3ae148u);
  p[i].effect.motion_curve[1]=float_bits(0x3de76c8bu);
  p[i].motion_origin[3]=1.0f;
 }
 r->animated_points_pools[0]=p;r->animated_points_pools[1]=p+0x400;return 1;
}
void ssx3_renderer_animated_points_pools_close(struct ssx3_renderer *r)
{
 free(r->animated_points_pools[0]);r->animated_points_pools[0]=r->animated_points_pools[1]=NULL;
 r->animated_points_cursor=NULL;
}
void ssx3_renderer_animated_points_pool_reset(struct ssx3_renderer *r,unsigned bank)
{ r->animated_points_cursor=r->animated_points_pools[bank]; }
void ssx3_native_produce_animated_points(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const struct ssx3_animated_points_input *in)
{
 if (r->globals->animated_points_disabled || !in->count_word) return;
 if (r->animated_points_cursor>=r->animated_points_pools[0]+0x800) {ssx3_renderer_native_fail(r);return;}
 struct ssx3_animated_points_command *cmd=r->animated_points_cursor++;
 struct ssx3_render_state state=r->globals->default_state;
 state.raster=(state.raster&~0x7cu)|(r->current_draw_state->raster&0x7cu)|0x20000u;
 state.sort_mode=(state.sort_mode&0x03ffffffu)|0x1c000000u;
 state.sort_mode=(state.sort_mode&0xfeffffffu)|0x02000000u;
 state.texture_id[3]=r->current_draw_state->texture_id[0];
 if (!ssx3_command_bank_submit(r,banks,&cmd->base,&state)) {ssx3_renderer_native_fail(r);return;}
 /* Source populates this owned object after publication. The renderer actor
  * preserves the original ordering and admits the effect owner for its use. */
 cmd->first_word=in->first_word;
 cmd->effect.color_scale[2]=in->progress_rate;
 float frame=ssx3_native_original_i32_f32(in->frame_index);
 cmd->effect.color_scale[3]=ssx3_native_original_sub_product(1.0f,frame,in->progress_rate);
 cmd->effect.time_control[3]=in->time_step;
 cmd->effect.color_scale[0]=1.0f;
 for (unsigned i=0;i<4;i++) {
  float color=ssx3_native_original_div_f32(in->color[0][i],127.5f);
  if (i<3) cmd->color_origin[i]=color;else cmd->color_alpha_scale=color;
  for (unsigned j=0;j<3;j++)
   cmd->effect.color_basis[j][i]=ssx3_native_original_div_f32(in->color[j+1][i],127.5f);
  cmd->effect.destination[i]=in->destination[i];
  cmd->motion_origin[i]=in->motion[0][i];
  for (unsigned j=0;j<3;j++) cmd->effect.motion_basis[j][i]=in->motion[j+1][i];
  cmd->target_origin[i]=in->target[0][i];
  for (unsigned j=0;j<3;j++) cmd->effect.target_basis[j][i]=in->target[j+1][i];
 }
 cmd->effect.lifetime_gate[0]=in->size_input[3];
 uint32_t next_bits=(uint32_t)in->frame_index+1u;int32_t next;
 memcpy(&next,&next_bits,sizeof next);
 float next_frame=ssx3_native_original_i32_f32(next);
 cmd->effect.color_scale[1]=next_frame;
 cmd->effect.size_envelope[0]=ssx3_native_original_mul_f32(r->globals->effect_size_scale,in->size_input[2]);
 cmd->effect.size_envelope[1]=ssx3_native_original_mul_f32(r->globals->effect_size_scale,in->size_input[0]);
 cmd->effect.size_envelope[2]=ssx3_native_original_mul_f32(r->globals->effect_size_scale,in->size_input[4]);
 cmd->effect.lifetime_gate[1]=in->size_input[1];
 cmd->effect.time_control[0]=ssx3_native_original_sub_product(in->phase_initial,frame,in->time_step);
 cmd->effect.time_control[1]=in->phase_step;
 cmd->effect.motion_curve[2]=0.0f;
 int32_t source_count;memcpy(&source_count,&in->count_word,sizeof source_count);
 cmd->effect.motion_curve[3]=ssx3_native_original_add_div_f32(in->size_input[3],in->size_input[1],
   ssx3_native_original_i32_f32(source_count));
 uint32_t count=(uint16_t)in->count_word;if (count>0x4000u) count=0x4000u;
 cmd->point_count=(uint16_t)count;
 int32_t metric=ssx3_native_original_doubled_product_int(ssx3_native_original_i32_f32((int32_t)count),next_frame);
 r->glyph_draw_count+=(uint32_t)metric;
}
