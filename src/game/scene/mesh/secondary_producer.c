#include "scene/mesh/secondary_pool.h"
#include "rendering/renderer/internal.h"
#include "rendering/commands/command_banks.h"
#include "rendering/fonts/glyph_producer.h"
#include "frontend/scenes/scene_lifetime.h"
#include <string.h>
#include <stdlib.h>

static void destroy_secondary_snapshot(struct ssx3_command *base)
{
 struct ssx3_mesh_secondary_command *owned=(struct ssx3_mesh_secondary_command *)base;
 ssx3_menu_scene_lifetime_release(&owned->scene_owner);ssx3_mesh_morph_snapshot_release(&owned->morph_snapshot);free(owned->part_palettes);free(owned);
}
/* 1C0D10: morph and snapshot occur even when drawing is suppressed. The
 * caller owns the live mesh and its backing through execution/discard. */
static void produce_secondary(struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,struct ssx3_menu_scene_lifetime *owner,
 struct ssx3_native_mesh *mesh,const float *weights,size_t weight_count,const float draw_vector[4],unsigned sampled)
{
 if(!r)return;
 if(r->native_error)return;
 if(!banks||!owner||!mesh||!draw_vector){ssx3_renderer_native_fail(r);return;}
 struct ssx3_mesh_secondary_command local={0};struct ssx3_mesh_morph_snapshot *morph=NULL;
 struct ssx3_menu_scene_lifetime *borrow=owner;
 if(!ssx3_menu_scene_lifetime_retain_existing(borrow)){ssx3_renderer_native_fail(r);return;}
 if(mesh->lifetime!=borrow){ssx3_renderer_native_fail(r);goto done;}
 if(mesh->morph.target_count<0||(size_t)mesh->morph.target_count>weight_count||
    (mesh->morph.target_count&&!weights)){ssx3_renderer_native_fail(r);goto done;}
 if(!sampled)ssx3_mesh_morph_update_weights(&mesh->morph,weights);
 (void)ssx3_renderer_select_state_snapshot(r);
 if(r->native_error)goto done;
 struct ssx3_render_state *state=r->current_draw_state;
 uint32_t mode=(state->sort_mode&~0x01000000u)|0x02000000u;
 uint32_t key=((uint32_t)(int32_t)r->target_sort_id<<8)|0x32u;
 key<<=5;mode^=(key^mode)&0x00ffffe0u;state->sort_mode=mode;
 if(r->globals->mesh_disable_flags)goto done;
 if(mesh->morph.target_count){
  if(mesh->morph.active>1){ssx3_renderer_native_fail(r);goto done;}
  morph=sampled?ssx3_mesh_morph_snapshot_sample(&mesh->morph,weights,weight_count):
   ssx3_mesh_morph_snapshot_create(mesh->second_stream[mesh->morph.active]);
  if(!morph){ssx3_renderer_native_fail(r);goto done;}
 }
 if(!r->mesh_secondary_cursor || !r->mesh_secondary_pools[0] ||
    r->mesh_secondary_cursor>=r->mesh_secondary_pools[0]+0x200) {
  ssx3_renderer_native_fail(r);goto done;
 }
 struct ssx3_mesh_secondary_command *slot=r->mesh_secondary_cursor++;
 local.base=slot->base;local.scene_owner=borrow;local.mesh=mesh;
 struct ssx3_mesh_secondary_command *command=&local;
 memcpy(command->draw_vector,draw_vector,sizeof command->draw_vector);
 command->palette_selector=r->mesh_palette_selector;
 if(command->palette_selector>=r->mesh_palette_count||!r->mesh_palettes||mesh->part_count<0){ssx3_renderer_native_fail(r);goto done;}
 size_t count=(size_t)mesh->part_count;
 struct ssx3_mesh_part_palette *pages=count?malloc(count*sizeof *pages):NULL;
 if(count&&!pages){ssx3_renderer_native_fail(r);goto done;}
 for(size_t i=0;i<count;i++)
  if(!ssx3_renderer_capture_part_palette(r,command->palette_selector,&mesh->parts[i],&pages[i])){
   free(pages);ssx3_renderer_native_fail(r);goto done;
  }
 free(command->part_palettes);command->part_palettes=pages;command->part_palette_count=count;
 struct ssx3_render_state snapshot=*state;
 struct ssx3_command_record *record=ssx3_command_bank_reserve(r,banks,&snapshot);
 if(!record){ssx3_renderer_native_fail(r);goto done;}
 struct ssx3_mesh_secondary_command *owned=malloc(sizeof *owned);
 if(!owned){ssx3_renderer_native_fail(r);goto done;}
 *owned=*command;command->part_palettes=NULL;command->part_palette_count=0;owned->morph_snapshot=morph;
 if(morph&&!ssx3_mesh_morph_snapshot_retain(morph)){free(owned->part_palettes);free(owned);ssx3_renderer_native_fail(r);goto done;}
 if(!ssx3_menu_scene_lifetime_retain_existing(owned->scene_owner)){ssx3_mesh_morph_snapshot_release(&owned->morph_snapshot);free(owned->part_palettes);free(owned);ssx3_renderer_native_fail(r);goto done;}
 if(!ssx3_command_record_attach_owned_mesh(record,&owned->base,owned->scene_owner,destroy_secondary_snapshot)){
  destroy_secondary_snapshot(&owned->base);ssx3_renderer_native_fail(r);
 }
done:
 ssx3_mesh_morph_snapshot_release(&morph);
 free(local.part_palettes);
 ssx3_menu_scene_lifetime_release(&borrow);
}

void ssx3_native_produce_mesh_secondary(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 struct ssx3_menu_scene_lifetime *owner,struct ssx3_native_mesh *mesh,const float *weights,size_t count,const float vector[4])
{produce_secondary(r,banks,owner,mesh,weights,count,vector,0);}

void ssx3_native_produce_mesh_secondary_sample(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 struct ssx3_menu_scene_lifetime *owner,struct ssx3_native_mesh *mesh,const float *weights,size_t count,const float vector[4])
{produce_secondary(r,banks,owner,mesh,weights,count,vector,1);}
