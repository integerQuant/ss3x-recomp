#include "rendering/commands/indexed_grid_producer.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/grid_cache.h"
#include <stdlib.h>
#include <string.h>
int ssx3_renderer_grid_pools_open(struct ssx3_renderer *r)
{
 if (r->grid_pools[0] || r->grid_pools[1]) return 0;
 struct ssx3_indexed_grid_command *p=calloc(0x400u,sizeof *p);
 if (!p) return 0;
 for (unsigned i=0;i<0x400u;i++) p[i].base.ops=&ssx3_indexed_grid_command_ops;
 r->grid_pools[0]=p;r->grid_pools[1]=p+0x200u;
 return 1;
}
void ssx3_renderer_grid_pools_close(struct ssx3_renderer *r)
{
 free(r->grid_pools[0]);r->grid_pools[0]=r->grid_pools[1]=NULL;
 r->grid_cursor=NULL;
}
void ssx3_renderer_grid_pool_reset(struct ssx3_renderer *r,unsigned bank)
{ r->grid_cursor=r->grid_pools[bank]; }
void ssx3_native_produce_indexed_grid(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const struct ssx3_native_indexed_grid_input *in)
{
 if(!in||!in->cache||!in->entry||in->range!=&in->entry->range){ssx3_renderer_native_fail(r);return;}
 unsigned bank=(unsigned)(r->frame_number%2);ptrdiff_t used=r->grid_cursor-r->grid_pools[bank];
 if (used==0x200u) return;
 /* Admission establishes valid state-stack space and the matrix/range owners. */
 if (r->grid_cursor>=r->grid_pools[0]+0x400u) {ssx3_renderer_native_fail(r);return;}
 if (!ssx3_renderer_state_scope_available(r)) {ssx3_renderer_native_fail(r);return;}
 struct ssx3_render_state *next=r->current_draw_state+1;
 *next=*r->current_draw_state;r->current_draw_state=next;
 *next=r->globals->default_state;
 next->texture_id[0]=in->texture_id;
 next->flags|=3u;
 next->sort_mode=(next->sort_mode&0x03ffffffu)|0x08000000u;
 next->sort_mode=(next->sort_mode&0xfeffffffu)|0x02000000u;
 next->sort_mode=(next->sort_mode&~0x00ffffe0u)|((uint32_t)in->priority<<5);
 next->raster=(next->raster&0xffe7ffffu)|0x00040000u;
 next->raster|=0x00018000u;
 next->raster=(next->raster&0xffff8a7fu)|0x00000a00u;
 next->raster=(next->raster&0xffffffa7u)|0x24u;
 struct ssx3_render_state snapshot=*next;
 struct ssx3_command_record *record=ssx3_command_bank_reserve(r,banks,&snapshot);
 if (!record) {ssx3_renderer_native_fail(r);r->current_draw_state--;return;}
 ssx3_command_record_set_mode(record,in->record_mode);
 if (r->grid_cursor>=r->grid_pools[0]+0x400u) {ssx3_renderer_native_fail(r);r->current_draw_state--;return;}
 struct ssx3_indexed_grid_command *cmd=r->grid_cursor++;
 cmd->range=in->range;
 memcpy(cmd->transform,in->transform,sizeof cmd->transform);
 cmd->grid_index=in->grid_index;
 if(!ssx3_command_record_attach_grid(record,&cmd->base,in->cache,in->entry)){
  ssx3_renderer_native_fail(r);r->current_draw_state--;return;
 }
 r->glyph_draw_count+=110u;
 r->current_draw_state--;
}
