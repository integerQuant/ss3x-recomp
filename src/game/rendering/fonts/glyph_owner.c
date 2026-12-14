#include "rendering/fonts/glyph_producer.h"
#include <stdlib.h>

/* Allocation occurs when the renderer creates its real owned pools. The bank
 * reset/close caller establishes all command and stream completion first. */
int ssx3_renderer_glyph_pools_open(struct ssx3_renderer *r)
{
 if (r->glyph_pools[0] || r->glyph_pools[1]) return 0;
 struct ssx3_glyph_command *a=calloc(0x3000u,sizeof *a);
 if (!a) return 0;
 struct ssx3_glyph_command *b=a+0x1800u;
 for (unsigned i=0;i<0x3000u;i++) a[i].base.ops=&ssx3_glyph_command_ops;
 r->glyph_pools[0]=a; r->glyph_pools[1]=b;
 
 return 1;
}
void ssx3_renderer_glyph_pools_close(struct ssx3_renderer *r)
{
 free(r->glyph_pools[0]);
 r->glyph_pools[0]=r->glyph_pools[1]=NULL;
 r->glyph_cursor=NULL;
}
void ssx3_renderer_glyph_pool_reset(struct ssx3_renderer *r,unsigned bank)
{
 r->glyph_cursor=r->glyph_pools[bank];
}
int ssx3_renderer_projected_glyph_disabled(const struct ssx3_renderer *r)
{ return r->globals->projected_glyph_disabled!=0; }
int ssx3_renderer_glyph_disabled(const struct ssx3_renderer *r)
{
 return (r->globals->glyph_disable_flags&1u)!=0;
}
const struct ssx3_render_state *ssx3_renderer_default_state(struct ssx3_renderer *r)
{
 return r->current_draw_state;
}
/* The renderer operation admission authenticates a nonnegative signed bank remainder,
 * a live stream mapping and selected snapshot before entering the producer. */
float ssx3_renderer_snapshot_depth_scale(struct ssx3_renderer *r,unsigned slot)
{
 return r->matrix_banks[(unsigned)(r->frame_number%2)][slot].first_transform[10];
}
int ssx3_renderer_can_reserve_glyph_vertices(struct ssx3_renderer *r,unsigned n)
{
 if (!r->mapped_quad_vertices) { ssx3_renderer_native_fail(r);return 0; }
 return n<0x8000u && r->quad_vertices_used<0x8000u-n;
}
int ssx3_renderer_glyph_source_allows(struct ssx3_renderer *r)
{
 /* Under established backing bounds, source's signed (cursor-base+12)/12
  * is used+1; this is not a conventional per-bank capacity test. */
 return r->glyph_cursor-r->glyph_pools[(unsigned)(r->frame_number%2)]+1!=0;
}
int ssx3_renderer_glyph_backing_available(struct ssx3_renderer *r)
{
 return r->glyph_cursor < r->glyph_pools[0]+0x3000u;
}
struct ssx3_glyph_vertex *ssx3_renderer_reserve_glyph_vertices(struct ssx3_renderer *r,
 unsigned n,uint16_t *first)
{
 unsigned old=r->quad_vertices_used; r->quad_vertices_used+=n; *first=(uint16_t)old;
 return (struct ssx3_glyph_vertex *)r->mapped_quad_vertices+old;
}
struct ssx3_glyph_command *ssx3_renderer_reserve_glyph(struct ssx3_renderer *r)
{
 return r->glyph_cursor++;
}
int ssx3_renderer_link_previous_glyph(struct ssx3_renderer *r,struct ssx3_glyph_command *cmd)
{
 if (cmd==r->glyph_pools[0]) return 0;
 (cmd-1)->next=cmd;return 1;
}
void ssx3_renderer_account_glyph(struct ssx3_renderer *r)
{
 r->glyph_draw_count+=2u;
}
