#include "frontend/scenes/actor.h"
#include "frontend/scenes/scene_pose.h"
#include "scene/mesh/hierarchy_asset.h"
#include "rendering/renderer/owner.h"
#include <limits.h>
#include <string.h>
/* 80E10: cache each actual logical group lookup after 81630's pose setup.
 * The two final selectors address board_rootg and board_childg. */
int ssx3_menu_actor_resolve_pose_bones(struct ssx3_menu_actor *actor)
{
 static const char *const names[14]={"head","hips","handleft","forearmleft",
  "thighleft","shinleft","footleft","handright","forearmright",
  "thighright","shinright","footright","board_rootg","board_childg"};
 if(!actor||!actor->lifetime||!ssx3_menu_scene_lifetime_retain(actor->lifetime))return 0;
 struct ssx3_menu_scene_lifetime *loan=actor->lifetime;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(loan);
 int ok=0;
 if(!scene||scene!=actor->scene)goto done;
 const struct ssx3_menu_mesh_scene_group *group[2]={NULL,NULL};
 for(size_t i=0;i<scene->group_count;i++) {
  int32_t key=scene->groups[i].sort_key;
  if((unsigned)key<2u)group[key]=&scene->groups[i];
 }
 if(!group[0]||!group[1]||!group[0]->hierarchy||!group[1]->hierarchy)goto done;
 for(unsigned i=0;i<14;i++) {
  const struct ssx3_menu_mesh_scene_group *g=group[i>=12];
  int32_t index=ssx3_mesh_hierarchy_find_name(g->hierarchy,names[i]);
  if(index<0)actor->pose_bone_indices[i]=-1;
  else {
   if(g->first_matrix>(size_t)INT32_MAX-(size_t)index)goto done;
   actor->pose_bone_indices[i]=(int32_t)(g->first_matrix+(size_t)index);
  }
 }
 actor->pose_bones_resolved=1;ok=1;
done:
 ssx3_menu_scene_lifetime_release(&loan);return ok;
}
/* 81710. The two root transforms are source actor state, while both reset
 * vectors are genuine process inputs; cached indices were established by the
 * real 80E10 operation after the initial scene setup. */
int ssx3_menu_actor_update_pose(struct ssx3_menu_actor *actor,struct ssx3_renderer *renderer)
{
 if(!actor||!renderer||!renderer->owner||!renderer->owner->world||
    !actor->lifetime||actor->stop_busy||actor->stop_phase)return 0;
 struct ssx3_menu_scene_lifetime *loan=actor->lifetime;
 if(!ssx3_menu_scene_lifetime_retain_existing(loan))return 0;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(loan);
 struct ssx3_render_world *world=renderer->owner->world;
 int ok=0;float roots[2][8];
 if(!scene||scene!=actor->scene)goto done;
 memcpy(roots[0],actor->current_transform,sizeof roots[0]);
 memcpy(roots[1],actor->transform_override?actor->current_transform:actor->target_transform,sizeof roots[1]);
 if(!actor->transform_override) {
  if(!actor->pose_bones_resolved||!scene->bone_positions||!scene->bone_rotations)goto done;
  for(unsigned i=12;i<14;i++) {
   int32_t index=actor->pose_bone_indices[i];
   if(index<0||(size_t)index>=scene->pose_count)goto done;
   memcpy(scene->bone_positions[index],world->homogeneous_origin,4*sizeof(float));
   memcpy(scene->bone_rotations[index],world->initial_actor_transform+4,4*sizeof(float));
  }
 }
 if(!ssx3_menu_scene_compose_pose(scene,roots,world)||!ssx3_menu_scene_update_pose_matrices(scene))goto done;
 actor->draw_visible=1;ok=1;
done:
 ssx3_menu_scene_lifetime_release(&loan);return ok;
}

int ssx3_menu_actor_finish_initial_pose(struct ssx3_menu_actor *actor,struct ssx3_renderer *renderer)
{
 if(!actor||!renderer||!renderer->owner||!renderer->owner->world||!actor->lifetime||
    actor->stop_busy||actor->stop_phase)return 0;
 struct ssx3_menu_scene_lifetime *loan=actor->lifetime;
 if(!ssx3_menu_scene_lifetime_retain_existing(loan))return 0;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(loan);
 int ok=0;float roots[2][8];
 if(!scene||scene!=actor->scene)goto done;
 memcpy(roots[0],renderer->owner->world->initial_actor_transform,sizeof roots[0]);
 memcpy(roots[1],renderer->owner->world->initial_actor_transform,sizeof roots[1]);
 if(!ssx3_menu_scene_compose_pose(scene,roots,renderer->owner->world))goto done;
 if(!ssx3_menu_actor_resolve_pose_bones(actor))goto done;
 ok=1;
done:
 ssx3_menu_scene_lifetime_release(&loan);return ok;
}
