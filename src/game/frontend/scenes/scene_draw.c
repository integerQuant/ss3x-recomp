#include "frontend/scenes/scene_draw.h"
#include "frontend/scenes/scene_pose.h"
#include "scene/mesh/palette_page.h"
#include "scene/mesh/producer.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/matrix_math.h"
#include <string.h>
static void draw_pose(struct ssx3_menu_scene_lifetime *actor_owner,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,unsigned pass,
 unsigned char type2_mode,unsigned char other_mode,struct ssx3_menu_pose_snapshot *supplied)
{
 if(!r)return;
 if(r->native_error)return;
 if(!actor_owner||!r->owner||!r->owner->world||!banks||pass>=4){ssx3_renderer_native_fail(r);return;}
 struct ssx3_menu_scene_lifetime *borrow=actor_owner;
 if(!ssx3_menu_scene_lifetime_retain(borrow)){ssx3_renderer_native_fail(r);return;}
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(borrow);
 struct ssx3_render_world *world=r->owner->world;
 struct ssx3_menu_pose_snapshot *pose=NULL;
 if(supplied){if(ssx3_menu_scene_pose_retain(supplied))pose=supplied;}
 else if(scene)pose=ssx3_menu_scene_pose_borrow(scene);
 if(!scene||!scene->ready||scene->pose_pending||scene->inverse_bind.count>64||
    scene->inverse_bind.count>scene->pose_count||!pose||pose->origin!=scene->pose_origin||scene->inverse_bind.count>pose->count||
    (scene->inverse_bind.count&&!scene->inverse_bind.inverse_bind))goto failed;
 /* 149B10 uses the live pose as left source and inverse bind as right. */
 for(size_t i=0;i<scene->inverse_bind.count;i++) {
  memcpy(world->menu_mesh_scratch[i],pose->scaled[i],sizeof world->menu_mesh_scratch[i]);
  ssx3_native_matrix_multiply(world->menu_mesh_scratch[i],scene->inverse_bind.inverse_bind[i]);
 }
 if(!scene->separate_variants) {
  if(!ssx3_renderer_mesh_palette_build(r,(const float (*)[16])world->menu_mesh_scratch,
     scene->inverse_bind.count,scene->shared_influences[pass],scene->shared_count[pass],
     world->mesh_packed_influences,world->mesh_packed_store_variant))goto failed;
 }
 for(size_t i=0;i<scene->group_count;i++) {
  struct ssx3_menu_mesh_scene_group *group=&scene->groups[i];
  if(!group->draw_enabled[pass])continue;
  size_t selected=scene->separate_variants?group->selected_variant:0;
  if(selected>=group->pass_count[pass]||!group->passes[pass])goto failed;
  struct ssx3_menu_mesh_call *call=&group->passes[pass][selected];
  if(!call->mesh.ready)continue;
  if(scene->separate_variants &&
     !ssx3_renderer_mesh_palette_build(r,(const float (*)[16])world->menu_mesh_scratch,
       scene->inverse_bind.count,call->local_influences,call->local_count,
       world->mesh_packed_influences,world->mesh_packed_store_variant))goto failed;
  if(group->morph_weight_count<0||group->first_weight>pose->weight_count||
     (size_t)group->morph_weight_count>pose->weight_count-group->first_weight)goto failed;
  if(call->mesh.mesh.morph.target_count<0||(size_t)call->mesh.mesh.morph.target_count>(size_t)group->morph_weight_count)goto failed;
  for(int i=0;i<call->mesh.mesh.morph.target_count;i++)if(!pose->weight_initialized[group->first_weight+(size_t)i])goto failed;
  struct ssx3_mesh_draw_input input={.scene_owner=borrow,.mesh=&call->mesh.mesh,
    .morph_weights=pose->weights+group->first_weight,.morph_weight_count=(size_t)group->morph_weight_count,
    .material_selector=scene->material_selector,
    .special_raster=group->sort_key==2?type2_mode:other_mode,
    .raster_mode=0,.sampled=supplied!=NULL};
  ssx3_native_produce_mesh(r,banks,&input);
  if(r->native_error)goto done;
 }
 goto done;
failed:
 ssx3_renderer_native_fail(r);
done:
 ssx3_menu_scene_pose_release(&pose);
 ssx3_menu_scene_lifetime_release(&borrow);
}

void ssx3_menu_scene_draw(struct ssx3_menu_scene_lifetime *owner,struct ssx3_renderer *r,struct ssx3_command_banks *banks,unsigned pass,unsigned char type2,unsigned char other)
{draw_pose(owner,r,banks,pass,type2,other,NULL);}
void ssx3_menu_scene_draw_pose(struct ssx3_menu_scene_lifetime *owner,struct ssx3_renderer *r,struct ssx3_command_banks *banks,unsigned pass,unsigned char type2,unsigned char other,struct ssx3_menu_pose_snapshot *pose)
{if(!pose){if(r)ssx3_renderer_native_fail(r);return;}draw_pose(owner,r,banks,pass,type2,other,pose);}
