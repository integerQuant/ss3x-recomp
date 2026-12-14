#include "rendering/commands/blit_producer.h"
#include "rendering/renderer/owner.h"
#include <stdlib.h>
int ssx3_renderer_blit_pools_open(struct ssx3_renderer *r)
{
 if (r->blit_pools[0] || r->blit_pools[1]) return 0;
 struct ssx3_fullscreen_blit_command *p=calloc(2,sizeof *p);if (!p) return 0;
 for (unsigned i=0;i<2;i++) p[i].base.ops=&ssx3_fullscreen_blit_command_ops;
 r->blit_pools[0]=p;r->blit_pools[1]=p+1;return 1;
}
void ssx3_renderer_blit_pools_close(struct ssx3_renderer *r)
{
 free(r->blit_pools[0]);r->blit_pools[0]=r->blit_pools[1]=NULL;r->blit_cursor=NULL;
}
void ssx3_renderer_blit_pool_reset(struct ssx3_renderer *r,unsigned bank)
{ r->blit_cursor=r->blit_pools[bank]; }
void ssx3_native_produce_blit(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const struct ssx3_native_blit_source *in)
{
 /* The owner admits source object, texture table and actual state-stack room. */
 if (in->texture_index>=2048u) {ssx3_renderer_native_fail(r);return;}
 if (!ssx3_renderer_state_scope_available(r)) {ssx3_renderer_native_fail(r);return;}
 struct ssx3_render_state *next=r->current_draw_state+1;
 *next=*r->current_draw_state;r->current_draw_state=next;
 *next=r->globals->default_state;
 next->sort_mode=(next->sort_mode&0x03ffffffu)|0x64000000u;
 next->raster=(next->raster&0xfff3ffffu)|0x00100000u;
 next->raster&=0xfffe7fffu;
 next->raster=(next->raster&0xffff8a7fu)|0xa00u;
 if (r->blit_cursor>=r->blit_pools[0]+2) {ssx3_renderer_native_fail(r);r->current_draw_state--;return;}
 struct ssx3_fullscreen_blit_command *cmd=r->blit_cursor++;
 cmd->target=NULL;cmd->target_selector=in->texture_index;
 struct ssx3_render_state snapshot=*r->current_draw_state;
 if (!ssx3_command_bank_submit_target(r,banks,&cmd->base,&snapshot,(int32_t)in->texture_index,&cmd->target))ssx3_renderer_native_fail(r);
 r->current_draw_state--;
}
