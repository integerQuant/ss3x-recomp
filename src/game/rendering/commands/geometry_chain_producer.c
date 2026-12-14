#include "rendering/commands/geometry_chain_producer.h"
#include "rendering/renderer/grid_cache.h"
#include <stdlib.h>
int ssx3_renderer_geometry_chain_pools_open(struct ssx3_renderer *r)
{
 if (r->geometry_chain_pools[0] || r->geometry_chain_pools[1]) return 0;
 struct ssx3_geometry_chain_command *p=calloc(0x1400u,sizeof *p);
 if (!p) return 0;
 for (unsigned i=0;i<0x1400u;i++) p[i].base.ops=&ssx3_geometry_chain_command_ops;
 r->geometry_chain_pools[0]=p;r->geometry_chain_pools[1]=p+0xa00u;
 return 1;
}
void ssx3_renderer_geometry_chain_pools_close(struct ssx3_renderer *r)
{
 free(r->geometry_chain_pools[0]);r->geometry_chain_pools[0]=r->geometry_chain_pools[1]=NULL;
 r->geometry_chain_cursor=NULL;
}
void ssx3_renderer_geometry_chain_pool_reset(struct ssx3_renderer *r,unsigned bank)
{ r->geometry_chain_cursor=r->geometry_chain_pools[bank]; }
void ssx3_native_produce_geometry_chain(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const struct ssx3_native_geometry_chain_input *in)
{
 if (r->globals->geometry_chain_disabled) return;
 if(!in||!in->cache||!in->entry||in->range!=&in->entry->range){ssx3_renderer_native_fail(r);return;}
 /* The typed caller resolves the live resource after the disable check. */
 enum ssx3_geometry_material_class material=in->material;
 struct ssx3_render_state *current=r->current_draw_state;
 switch (material) {
 case SSX3_GEOMETRY_MATERIAL_0: current->flags&=~3u;break;
 case SSX3_GEOMETRY_MATERIAL_1: current->flags=(current->flags&~1u)|2u;break;
 case SSX3_GEOMETRY_MATERIAL_2: current->flags=(current->flags&~2u)|1u;break;
 case SSX3_GEOMETRY_MATERIAL_3: current->flags|=3u;break;
 }
 struct ssx3_render_state snapshot=*current;
 struct ssx3_command_record *record=ssx3_command_bank_reserve(r,banks,&snapshot);
 if (!record) {ssx3_renderer_native_fail(r);return;}
 struct ssx3_render_state *state=ssx3_command_record_state(record);
 state->sort_mode=(state->sort_mode&0x03ffffffu)^(in->priority_class<<26);
 state->sort_mode=(state->sort_mode&~31u)|(in->record_mode&31u);
 state->sort_mode=(state->sort_mode&~0x00ffffe0u)|((uint32_t)in->priority<<5);
 state->texture_id[0]=in->texture_ids[0];
 state->texture_id[1]=in->texture_ids[1];
 state->texture_id[2]=in->texture_ids[2];
 if (r->geometry_chain_cursor>=r->geometry_chain_pools[0]+0x1400u) {ssx3_renderer_native_fail(r);return;}
 struct ssx3_geometry_chain_command *cmd=r->geometry_chain_cursor++;
 r->glyph_draw_count+=110u;
 cmd->range=in->range;cmd->grid_index=in->grid_index;cmd->next=NULL;cmd->mode=in->mode;
 if(!ssx3_command_record_attach_grid(record,&cmd->base,in->cache,in->entry))ssx3_renderer_native_fail(r);
}
