#include "frontend/scenes/scene_draw.h"
#include "frontend/scenes/scene_pose.h"
#include "scene/mesh/palette_page.h"
#include "scene/mesh/secondary_pool.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/matrix_math.h"
#include <string.h>
static void draw_secondary_pose(struct ssx3_menu_scene_lifetime *actor_owner,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,unsigned pass,const float first[4],const float second[4],struct ssx3_menu_pose_snapshot *supplied)
{
 if(!r||r->native_error)return;
 if(!actor_owner||!r->owner||!r->owner->world||!banks||pass>=4||!first||!second){ssx3_renderer_native_fail(r);return;}
 struct ssx3_menu_scene_lifetime *loan=actor_owner;
 if(!ssx3_menu_scene_lifetime_retain(loan)){ssx3_renderer_native_fail(r);return;}
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(loan);struct ssx3_render_world *world=r->owner->world;
 struct ssx3_menu_pose_snapshot *pose=NULL;
 if(supplied){if(ssx3_menu_scene_pose_retain(supplied))pose=supplied;}
 else if(scene)pose=ssx3_menu_scene_pose_borrow(scene);
 if(!scene||!scene->ready||scene->pose_pending||scene->inverse_bind.count>64||scene->inverse_bind.count>scene->pose_count||!pose||pose->origin!=scene->pose_origin||scene->inverse_bind.count>pose->count||
  (scene->inverse_bind.count&&!scene->inverse_bind.inverse_bind))goto failed;
 for(size_t i=0;i<scene->inverse_bind.count;i++){
  memcpy(world->menu_mesh_scratch[i],pose->current[i],sizeof world->menu_mesh_scratch[i]);
  ssx3_native_matrix_multiply(world->menu_mesh_scratch[i],scene->inverse_bind.inverse_bind[i]);
 }
 if(!scene->separate_variants&&!ssx3_renderer_mesh_palette_build(r,(const float (*)[16])world->menu_mesh_scratch,
  scene->inverse_bind.count,scene->shared_influences[pass],scene->shared_count[pass],world->mesh_packed_influences,world->mesh_packed_store_variant))goto failed;
 for(size_t i=0;i<scene->group_count;i++){
  struct ssx3_menu_mesh_scene_group *group=&scene->groups[i];if(!group->draw_enabled[pass])continue;
  size_t selected=scene->separate_variants?group->selected_variant:0;
  if(selected>=group->pass_count[pass]||!group->passes[pass])goto failed;
  struct ssx3_menu_mesh_call *call=&group->passes[pass][selected];if(!call->mesh.ready)continue;
  if(scene->separate_variants&&!ssx3_renderer_mesh_palette_build(r,(const float (*)[16])world->menu_mesh_scratch,
   scene->inverse_bind.count,call->local_influences,call->local_count,world->mesh_packed_influences,world->mesh_packed_store_variant))goto failed;
  if(group->morph_weight_count<0||group->first_weight>pose->weight_count||
     (size_t)group->morph_weight_count>pose->weight_count-group->first_weight)goto failed;
  if(call->mesh.mesh.morph.target_count<0||(size_t)call->mesh.mesh.morph.target_count>(size_t)group->morph_weight_count)goto failed;
  for(int i=0;i<call->mesh.mesh.morph.target_count;i++)if(!pose->weight_initialized[group->first_weight+(size_t)i])goto failed;
  (supplied?ssx3_native_produce_mesh_secondary_sample:ssx3_native_produce_mesh_secondary)(r,banks,loan,&call->mesh.mesh,pose->weights+group->first_weight,
   (size_t)group->morph_weight_count,(group->sort_key==1||group->sort_key==2)?first:second);
  if(r->native_error)goto done;
 }
 goto done;
failed:
 ssx3_renderer_native_fail(r);
done:
 ssx3_menu_scene_pose_release(&pose);
 ssx3_menu_scene_lifetime_release(&loan);
}

void ssx3_menu_scene_draw_secondary(struct ssx3_menu_scene_lifetime *owner,struct ssx3_renderer *r,struct ssx3_command_banks *banks,unsigned pass,const float first[4],const float second[4])
{draw_secondary_pose(owner,r,banks,pass,first,second,NULL);}
void ssx3_menu_scene_draw_secondary_pose(struct ssx3_menu_scene_lifetime *owner,struct ssx3_renderer *r,struct ssx3_command_banks *banks,unsigned pass,const float first[4],const float second[4],struct ssx3_menu_pose_snapshot *pose)
{if(!pose){if(r)ssx3_renderer_native_fail(r);return;}draw_secondary_pose(owner,r,banks,pass,first,second,pose);}
