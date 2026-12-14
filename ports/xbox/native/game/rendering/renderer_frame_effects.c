#include "rendering/renderer_frame.h"
#include "rendering/renderer_owner.h"
#include "scene/mesh_strip_producer.h"
#include <string.h>

void ssx3_renderer_frame_advance(int32_t *physical,int32_t *source,int extra)
{
 uint32_t bits=(uint32_t)*physical+1u;
 memcpy(physical,&bits,sizeof bits);
 if(!extra){
  bits=(uint32_t)*source+1u;
  memcpy(source,&bits,sizeof bits);
 }
}

/* 1C49E0's real allocation/cache/stream rollover. Peak-use counters with no
 * execution consumer are absent. Command resources remain owned by their
 * actual pools; moving a frame counter never invents GPU retirement. */
int ssx3_renderer_frame_rotate_reset_map(struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,int extra)
{
 ssx3_renderer_frame_advance(&r->frame_number,&r->source_frame_number,extra);
 int32_t selected=r->frame_number%2;
 if(selected<0)return 0;
 unsigned bank=(unsigned)selected,previous_bank=bank;
 struct ssx3_mesh_root_owner *previous_root=NULL;
 if(!ssx3_command_bank_preserve_root(banks,bank,&previous_root))return 0;
 ssx3_command_bank_select(banks,bank);
 /* The source resets the allocation end/cursor here, but retains the old
  * tree root until after mapping, whose real rendezvous can reenter. */
 banks->bank[bank].used=0;
 r->geometry_chain_cursor=r->geometry_chain_pools[bank];
 r->glyph_cursor=r->glyph_pools[bank];
 r->weather_cursor=r->weather_pools[bank];
 r->quad_cursor=r->quad_pools[bank];
 r->patch_cursor=r->patch_pools[bank];
 r->occlusion_cursor=r->occlusion_pools[bank];
 r->animated_points_cursor=r->animated_points_pools[bank];
 r->animated_points_variant_cursor=r->animated_points_variant_pools[bank];
 r->mesh_strip_cursor=r->mesh_strip_pools[bank];
 r->indexed_strip_cursor=r->indexed_strip_pools[bank];
 r->strip_cursor=r->strip_pools[bank];
 r->line_cursor=r->line_pools[bank];
 r->mesh_draw_cursor=r->mesh_draw_pools[bank];
 r->mesh_secondary_cursor=r->mesh_secondary_pools[bank];
 r->quad_batch_cursor=r->quad_batch_pools[bank];
 r->blit_cursor=r->blit_pools[bank];
 r->wrapped_points_cursor=r->wrapped_points_pools[bank];
 r->texture_target_cursor=r->texture_target_pools[bank];
 r->default_target_cursor=r->default_target_pools[bank];
 r->clear_cursor=r->clear_pools[bank];
 r->grid_cursor=r->grid_pools[bank];
 r->glyph_draw_count=0;r->line_draw_count=0;
 for(unsigned i=0;i<32;i++)r->matrix_banks[bank][i].key.projection=-1.0f;
 r->matrix_previous=UINT32_MAX;r->matrix_bank_enabled[bank]=0;r->matrix_dirty=1;
 if(!ssx3_renderer_streams_select(r)){ssx3_command_bank_release_preserved(banks,previous_root);return 0;}
 ssx3_renderer_mesh_strip_instances_reset(r);
 /* 1C50DF reloads the live frame after the actual map. Root refresh must
  * retain the active traversal pool selected by any intervening reentry. */
 selected=r->frame_number%2;
 if(selected<0){ssx3_command_bank_release_preserved(banks,previous_root);return 0;}
 bank=(unsigned)selected;
 r->previous_patch_command=NULL;
 r->previous_patch_record=NULL;
 r->previous_patch_sequence=0;
 r->previous_patch_snapshot=UINT32_MAX;
 r->query_next=bank*256u;
 struct ssx3_mesh_root_owner *current_root=NULL;
 if(!ssx3_command_bank_preserve_root(banks,bank,&current_root)){ssx3_command_bank_release_preserved(banks,previous_root);return 0;}
 banks->bank[bank].root=NULL;
 ssx3_command_bank_refresh_root(banks,bank);
 if(bank==previous_bank)ssx3_command_bank_discard_preserved(banks,previous_root);
 else ssx3_command_bank_release_preserved(banks,previous_root);
 ssx3_command_bank_discard_preserved(banks,current_root);
 return 1;
}
