#include "rendering/commands/line_producer.h"
#include <stdlib.h>
#include <string.h>
int ssx3_renderer_line_pools_open(struct ssx3_renderer *r)
{
 if (r->line_pools[0] || r->line_pools[1]) return 0;
 struct ssx3_line_command *p=calloc(0x2000u,sizeof *p);if (!p) return 0;
 for (unsigned i=0;i<0x2000u;i++) p[i].base.ops=&ssx3_line_command_ops;
 r->line_pools[0]=p;r->line_pools[1]=p+0x1000u;
 return 1;
}
void ssx3_renderer_line_pools_close(struct ssx3_renderer *r)
{
 free(r->line_pools[0]);r->line_pools[0]=r->line_pools[1]=NULL;
 r->line_cursor=NULL;
}
void ssx3_renderer_line_pool_reset(struct ssx3_renderer *r,unsigned bank)
{ r->line_cursor=r->line_pools[bank]; }
static uint32_t doubled_clamped(int32_t value)
{
 uint32_t bits=(uint32_t)value<<1;int32_t result;memcpy(&result,&bits,sizeof result);
 if (result<0) return 0;if (result>255) return 255;return (uint32_t)result;
}
void ssx3_native_produce_line(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 int32_t count,const struct ssx3_native_line_vertex *input)
{
 if (r->globals->line_disabled) return;
 /* 1BACE0 adds in 32 bits and compares the result as signed. */
 uint32_t sum_bits=r->quad_vertices_used+(uint32_t)count;int32_t sum;
 memcpy(&sum,&sum_bits,sizeof sum);
 if (sum>=0x8000) return;
 unsigned bank=(unsigned)(r->frame_number%2); ptrdiff_t used=r->line_cursor-r->line_pools[bank];
 if (used==0x1000u || banks->bank[(unsigned)(r->frame_number%2)].used==SSX3_RENDER_COMMAND_CAPACITY) return;
 /* A negative/out-of-range native cursor or exhausted allocation is a real
  * ownership failure, not a fabricated normal source decline. */
 if (!r->mapped_quad_vertices || sum<0 ||
     (count>0 && (uint64_t)r->quad_vertices_used+(uint32_t)count>0x8000u) ||
     r->line_cursor>=r->line_pools[0]+0x2000u) {
  ssx3_renderer_native_fail(r);return;
 }
 unsigned first=r->quad_vertices_used;r->quad_vertices_used=sum_bits;
 struct ssx3_glyph_vertex *out=(struct ssx3_glyph_vertex *)r->mapped_quad_vertices+first;
 for (int32_t i=0;i<count;i++) {
  memcpy(&out[i].x,input[i].position,3*sizeof(float));
  uint32_t a=doubled_clamped(input[i].alpha);
  uint32_t red=doubled_clamped(input[i].red);
  uint32_t green=doubled_clamped(input[i].green);
  uint32_t blue=doubled_clamped(input[i].blue);
  out[i].color=(((a<<8)|red)<<8|green)<<8|blue;
  /* Source leaves the two texture coordinate words untouched. */
 }
 struct ssx3_line_command *cmd=r->line_cursor++;
 cmd->vertex_count=(uint32_t)count;cmd->first_vertex=first;cmd->next=NULL;
 r->line_draw_count+=(uint32_t)count-1u;r->glyph_draw_count+=(uint32_t)count-1u;
 struct ssx3_render_state state=*r->current_draw_state;
 if (!ssx3_command_bank_submit(r,banks,&cmd->base,&state)) ssx3_renderer_native_fail(r);
}
