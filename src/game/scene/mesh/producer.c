#include "scene/mesh/producer.h"
#include "rendering/renderer/owner.h"
#include "rendering/textures/texture_table.h"
#include "frontend/scenes/scene_lifetime.h"
#include <stdlib.h>
#include <string.h>
int ssx3_renderer_mesh_draw_pools_open(struct ssx3_renderer *r)
{
 if (r->mesh_draw_pools[0] || r->mesh_draw_pools[1]) return 0;
 struct ssx3_mesh_draw_command *p=calloc(0x200,sizeof *p);if (!p) return 0;
 for (unsigned i=0;i<0x200;i++) p[i].base.ops=&ssx3_mesh_draw_command_ops;
 r->mesh_draw_pools[0]=p;r->mesh_draw_pools[1]=p+0x100;return 1;
}
int ssx3_renderer_mesh_draw_pools_close(struct ssx3_renderer *r)
{
 if(!r||!r->owner||r->owner->commands.traversal_depth)return 0;
 if(r->mesh_draw_pools[0])for(size_t i=0;i<0x200;i++)
  ssx3_menu_scene_lifetime_release(&r->mesh_draw_pools[0][i].scene_owner);
 free(r->mesh_draw_pools[0]);r->mesh_draw_pools[0]=r->mesh_draw_pools[1]=NULL;r->mesh_draw_cursor=NULL;
 free(r->mesh_scratch);r->mesh_scratch=NULL;r->mesh_scratch_cap=0;
 return 1;
}
void ssx3_renderer_mesh_draw_pool_reset(struct ssx3_renderer *r,unsigned bank)
{ r->mesh_draw_cursor=r->mesh_draw_pools[bank]; }
static void destroy_mesh_snapshot(struct ssx3_command *base)
{
 struct ssx3_mesh_draw_command *owned=(struct ssx3_mesh_draw_command *)base;
 ssx3_menu_scene_lifetime_release(&owned->scene_owner);ssx3_mesh_morph_snapshot_release(&owned->morph_snapshot);free(owned);
}
void ssx3_native_produce_mesh(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const struct ssx3_mesh_draw_input *in)
{
 if(!r)return;
 if(r->native_error)return;
 if(!banks||!in||!in->scene_owner||!in->mesh){ssx3_renderer_native_fail(r);return;}
 struct ssx3_mesh_draw_input input=*in;
 struct ssx3_menu_scene_lifetime *borrow=input.scene_owner;
 if(!ssx3_menu_scene_lifetime_retain_existing(borrow)){ssx3_renderer_native_fail(r);return;}
 struct ssx3_native_mesh *mesh=input.mesh;struct ssx3_mesh_morph_snapshot *morph=NULL;
 if(mesh->lifetime!=borrow){ssx3_renderer_native_fail(r);goto done;}
 if(mesh->morph.target_count<0||(size_t)mesh->morph.target_count>input.morph_weight_count||
    (mesh->morph.target_count&&!input.morph_weights)){ssx3_renderer_native_fail(r);goto done;}
 if(!input.sampled)ssx3_mesh_morph_update_weights(&mesh->morph,input.morph_weights);
 unsigned slot=ssx3_renderer_select_state_snapshot(r);
 if (r->native_error || r->globals->mesh_disable_flags || mesh->part_count<=0) goto done;
 if(mesh->morph.target_count){
  if(mesh->morph.active>1){ssx3_renderer_native_fail(r);goto done;}
  morph=input.sampled?ssx3_mesh_morph_snapshot_sample(&mesh->morph,input.morph_weights,input.morph_weight_count):
   ssx3_mesh_morph_snapshot_create(mesh->second_stream[mesh->morph.active]);
  if(!morph){ssx3_renderer_native_fail(r);goto done;}
 }
 const struct ssx3_mesh_part *part=mesh->parts;
 uint32_t index=0;
 do {
  if (!r->mesh_draw_cursor || !r->mesh_draw_pools[0] ||
      r->mesh_draw_cursor>=r->mesh_draw_pools[0]+0x200) {ssx3_renderer_native_fail(r);goto done;}
  struct ssx3_mesh_draw_command *template_slot=r->mesh_draw_cursor++;
  struct ssx3_mesh_draw_command local={.base=template_slot->base,.scene_owner=borrow,.mesh=mesh};
  struct ssx3_mesh_draw_command *cmd=&local;
  memcpy(cmd->render_parameters,r->mesh_render_parameters,sizeof cmd->render_parameters);
  cmd->effect_mode=r->mesh_effect_mode;cmd->material_selector=input.material_selector;
  float relative[4];
  ssx3_native_sse_sub4(relative,r->owner->world->zero_vector,r->camera->first_transform+12);
  if (!ssx3_native_pc24_transform(cmd->camera_relative,relative,r->camera->first_transform)) {
   ssx3_renderer_native_fail(r);goto done;
  }
  cmd->camera_relative[3]=1.0f;
  for (unsigned i=0;i<4;i++) {
   int32_t bank=r->frame_number%2;
   if (bank<0) {ssx3_renderer_native_fail(r);goto done;}
   cmd->viewport[i]=ssx3_native_original_i32_f32(r->matrix_banks[bank][slot].key.viewport[i]);
  }
  cmd->palette_selector=r->mesh_palette_selector;
  if(!ssx3_renderer_capture_part_palette(r,cmd->palette_selector,part,&cmd->part_palette)){ssx3_renderer_native_fail(r);goto done;}
  memcpy(&cmd->lighting,&r->mesh_lighting,sizeof cmd->lighting);
  cmd->part_index=index;
  struct ssx3_render_state snapshot=*r->current_draw_state;
  struct ssx3_command_record *record=ssx3_command_bank_reserve(r,banks,&snapshot);
  if (!record) {ssx3_renderer_native_fail(r);goto done;}
  /* Original reads the live table entry after reservation; load admission
   * must establish the slot and texture lifetime. */
  if (!part->primary_texture_slot || !*part->primary_texture_slot) {ssx3_renderer_native_fail(r);goto done;}
  struct ssx3_render_state *state=ssx3_command_record_state(record);
  if ((*part->primary_texture_slot)->kind==SSX3_GAME_TEXTURE_BC2)
   state->sort_mode=(state->sort_mode&0xfeffffffu)|0x02000000u;
  else state->sort_mode&=0xfcffffffu;
  state->raster=(state->raster&~0x00007f80u)|((input.raster_mode==24?100u:0u)<<7);
  state->raster|=0x00018000u;
  state->flags|=0xc3u;
  if (input.special_raster) {
   state->raster=(state->raster&0xffffff9fu)|0x1cu;
   state->sort_mode=(state->sort_mode&0xfeffffffu)|0x02000000u;
  } else state->raster=(state->raster&0xffffff97u)|0x14u;
  struct ssx3_mesh_draw_command *owned=malloc(sizeof *owned);
  if(!owned){ssx3_renderer_native_fail(r);goto done;}
  *owned=*cmd;owned->morph_snapshot=morph;
  if(morph&&!ssx3_mesh_morph_snapshot_retain(morph)){free(owned);ssx3_renderer_native_fail(r);goto done;}
  if(!ssx3_menu_scene_lifetime_retain_existing(owned->scene_owner)){ssx3_mesh_morph_snapshot_release(&owned->morph_snapshot);free(owned);ssx3_renderer_native_fail(r);goto done;}
  if(!ssx3_command_record_attach_owned_mesh(record,&owned->base,owned->scene_owner,destroy_mesh_snapshot)){
   destroy_mesh_snapshot(&owned->base);ssx3_renderer_native_fail(r);goto done;
  }
  ++part;++index;
 } while ((int32_t)index<(int32_t)mesh->part_count);
done:
 ssx3_mesh_morph_snapshot_release(&morph);
 ssx3_menu_scene_lifetime_release(&borrow);
}
