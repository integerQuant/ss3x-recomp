#include "rendering/commands/strip_producer.h"
#include "services/numeric/renderer_numeric.h"
#include <stdlib.h>
#include <string.h>
int ssx3_renderer_strip_pools_open(struct ssx3_renderer *r)
{
 if (r->strip_pools[0] || r->strip_pools[1]) return 0;
 struct ssx3_strip_chain_command *p=calloc(0x3000u,sizeof *p);
 if (!p) return 0;
 for (unsigned i=0;i<0x3000u;i++) p[i].base.ops=&ssx3_strip_chain_command_ops;
 r->strip_pools[0]=p;r->strip_pools[1]=p+0x1800u;
 return 1;
}
void ssx3_renderer_strip_pools_close(struct ssx3_renderer *r)
{
 free(r->strip_pools[0]);r->strip_pools[0]=r->strip_pools[1]=NULL;
 r->strip_cursor=NULL;
}
void ssx3_renderer_strip_pool_reset(struct ssx3_renderer *r,unsigned bank)
{ r->strip_cursor=r->strip_pools[bank]; }
static uint32_t doubled_clamped(int32_t value)
{
 uint32_t bits=(uint32_t)value<<1;int32_t v;memcpy(&v,&bits,sizeof v);
 if (v<0) return 0;if (v>255) return 255;return (uint32_t)v;
}
void ssx3_native_produce_strip(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 int32_t count,const struct ssx3_native_strip_vertex *input)
{
 if (r->globals->strip_disable_flags&1u) return;
 uint32_t sum_bits=r->quad_vertices_used+(uint32_t)count;int32_t sum;
 memcpy(&sum,&sum_bits,sizeof sum);
 if (sum>=0x8000) return;
 unsigned bank=(unsigned)(r->frame_number%2);ptrdiff_t used=r->strip_cursor-r->strip_pools[bank];
 if (used==0x1800u || banks->bank[(unsigned)(r->frame_number%2)].used==SSX3_RENDER_COMMAND_CAPACITY) return;
 /* These are allocation/stream admission failures, not source capacity declines. */
 if (!r->mapped_quad_vertices || sum<0 ||
     (count>0 && (uint64_t)r->quad_vertices_used+(uint32_t)count>0x8000u) ||
     r->strip_cursor>=r->strip_pools[0]+0x3000u) { ssx3_renderer_native_fail(r);return; }
 unsigned first=r->quad_vertices_used;r->quad_vertices_used=sum_bits;
 struct ssx3_glyph_vertex *out=(struct ssx3_glyph_vertex *)r->mapped_quad_vertices+first;
 struct ssx3_strip_chain_command *cmd=r->strip_cursor++;
 cmd->source_flags=1;
 for (int32_t i=0;i<count;i++) {
  memcpy(&out[i].x,input[i].position,3*sizeof(float));
  uint32_t a=doubled_clamped(input[i].alpha),red=doubled_clamped(input[i].red);
  uint32_t green=doubled_clamped(input[i].green),blue=doubled_clamped(input[i].blue);
  out[i].color=(((a<<8)|red)<<8|green)<<8|blue;
 }
 if (r->current_draw_state->texture_id[0]>=0) {
  cmd->source_flags|=2;
  for (int32_t i=0;i<count;i++) {
   memcpy(&out[i].u,&input[i].u,sizeof(float));
   memcpy(&out[i].v,&input[i].v,sizeof(float));
  }
 }
 cmd->count=(uint16_t)count;cmd->first_vertex=first;cmd->next=NULL;
 unsigned slot=ssx3_renderer_select_state_snapshot(r);
 if (ssx3_renderer_has_error(r)) return;
 cmd->scale=r->matrix_banks[(unsigned)(r->frame_number%2)][slot].snapshot_parameter;
 struct ssx3_render_state state=*r->current_draw_state;
 if (!ssx3_command_bank_submit(r,banks,&cmd->base,&state)) {ssx3_renderer_native_fail(r);return;}
 r->glyph_draw_count+=(uint32_t)count-2u;
}
static int32_t signed_bits(uint32_t bits)
{ int32_t value;memcpy(&value,&bits,sizeof value);return value; }
void ssx3_native_produce_strip_grid(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const struct ssx3_native_strip_grid *grid)
{
 uint32_t rows_bits=(uint32_t)grid->row_count-1u;
 int32_t rows=signed_bits(rows_bits);
 int32_t vertices=signed_bits((uint32_t)grid->column_count*2u);
 uint32_t total_bits=rows_bits*(uint32_t)vertices;
 int32_t end_delta=signed_bits((uint32_t)grid->end_column-(uint32_t)grid->start_column);
 int32_t first_count=grid->column_count<end_delta ? grid->column_count : end_delta;
 int32_t wrap_count=signed_bits((uint32_t)grid->column_count-(uint32_t)first_count);
 uint32_t sum_bits=r->quad_vertices_used+total_bits;
 if (signed_bits(sum_bits)>=0x8000) return;
 unsigned bank=(unsigned)(r->frame_number%2);ptrdiff_t used=r->strip_cursor-r->strip_pools[bank];
 if (signed_bits(0x1800u-(uint32_t)used)<rows ||
     signed_bits(SSX3_RENDER_COMMAND_CAPACITY-(uint32_t)banks->bank[(unsigned)(r->frame_number%2)].used)<rows) return;
 if (rows<=0) return;
 /* The owner admits row and stream bounds, including the wrapped columns. */
 if (!r->mapped_quad_vertices || signed_bits(sum_bits)<0 || vertices<0 ||
     (uint64_t)r->quad_vertices_used+(uint64_t)(uint32_t)vertices*(uint32_t)rows>0x8000u) {
  ssx3_renderer_native_fail(r);return;
 }
 for (int32_t row=0;row<rows;row++) {
  const struct ssx3_native_strip_grid_vertex *row0=grid->rows[row];
  const struct ssx3_native_strip_grid_vertex *row1=grid->rows[row+1];
  if (r->strip_cursor>=r->strip_pools[0]+0x3000u) {ssx3_renderer_native_fail(r);return;}
  struct ssx3_strip_chain_command *cmd=r->strip_cursor++;
  /* Original checks the incremented cursor, after reserving the command. */
  bank=(unsigned)(r->frame_number%2);
  if (r->strip_cursor-r->strip_pools[bank]>=0x1800) return;
  cmd->source_flags=3;
  unsigned first=r->quad_vertices_used;r->quad_vertices_used+=(uint32_t)vertices;
  struct ssx3_glyph_vertex *out=(struct ssx3_glyph_vertex *)r->mapped_quad_vertices+first;
  float multiplier=grid->alpha_multiplier;
  int32_t written=0;
  for (int phase=0;phase<2;phase++) {
   int32_t n=phase ? wrap_count : first_count;
   int32_t col=phase ? 0 : grid->start_column;
   for (int32_t j=0;j<n;j++,col++) {
    const struct ssx3_native_strip_grid_vertex *a=&row0[col],*b=&row1[col];
    uint8_t alpha=ssx3_native_strip_grid_alpha(a->alpha,multiplier);
    multiplier=ssx3_native_original_add_f32(multiplier,grid->alpha_step);
    const struct ssx3_native_strip_grid_vertex *pair[2]={a,b};
    for (int k=0;k<2;k++) {
     const struct ssx3_native_strip_grid_vertex *v=pair[k];
     struct ssx3_glyph_vertex *dst=&out[written++];
     memcpy(&dst->x,v->position,3*sizeof(float));
     dst->color=(((uint32_t)alpha<<8|v->red)<<8|v->green)<<8|v->blue;
     memcpy(&dst->u,&v->u,sizeof(float));memcpy(&dst->v,&v->v,sizeof(float));
    }
   }
  }
  cmd->count=(uint16_t)vertices;cmd->first_vertex=first;cmd->next=NULL;
  unsigned slot=ssx3_renderer_select_state_snapshot(r);
  if (ssx3_renderer_has_error(r)) return;
  cmd->scale=r->matrix_banks[(unsigned)(r->frame_number%2)][slot].snapshot_parameter;
  struct ssx3_render_state state=*r->current_draw_state;
  if (!ssx3_command_bank_submit(r,banks,&cmd->base,&state)) {ssx3_renderer_native_fail(r);return;}
  r->glyph_draw_count+=(uint32_t)vertices-2u;
 }
}
