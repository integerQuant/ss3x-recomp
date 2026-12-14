#include "frontend/scenes/particles.h"
#include "frontend/scenes/actor.h"
#include "player/state/owner.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/mesh_scene.h"
#include "scene/mesh_hierarchy_asset.h"
#include <limits.h>

/* 134790 selects logical group zero for the body and one for the four
 * board-child lookups. Keep the actual mesh scene alive through the lookup;
 * source lookup returns the matching local index plus that group's matrix base. */
int ssx3_menu_particles_resolve_bones(struct ssx3_menu_particle_collection *list)
{
 static const char *const names[26]={
  "head","neck","upperspine","middlespine","lowerspine","hips",
  "clavicleleft","bicepleft","biceptwistleft","forearmleft","handleft",
  "clavicleright","bicepright","biceptwistright","forearmright","handright",
  "thighleft","shinleft","footleft","thighright","shinright","footright",
  "board_childg","board_childg","board_childg","board_childg"
 };
 if(!list||!list->mesh_owner)return 0;
 struct ssx3_menu_scene_lifetime *loan=list->mesh_owner;
 if(!ssx3_menu_scene_lifetime_retain_existing(loan))return 0;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(loan);
 int ok=0;
 if(!scene)goto done;
 const struct ssx3_menu_mesh_scene_group *group[2]={NULL,NULL};
 for(size_t i=0;i<scene->group_count;i++) {
  int32_t key=scene->groups[i].sort_key;
  if((unsigned)key<2u)group[key]=&scene->groups[i];
 }
 if(!group[0]||!group[1]||!group[0]->hierarchy||!group[1]->hierarchy)goto done;
 for(unsigned i=0;i<26;i++) {
  const struct ssx3_menu_mesh_scene_group *g=group[i>=22];
  int32_t index=ssx3_mesh_hierarchy_find_name(g->hierarchy,names[i]);
  if(index<0)list->bone_indices[i]=-1;
  else {
   if(g->first_matrix>(size_t)INT32_MAX-(size_t)index)goto done;
   list->bone_indices[i]=(int32_t)(g->first_matrix+(size_t)index);
  }
 }
 list->bones_resolved=1;ok=1;
done:
 ssx3_menu_scene_lifetime_release(&loan);
 return ok;
}

int ssx3_menu_particles_bind_scene(struct ssx3_menu_particle_collection *list,
 struct ssx3_menu_scene_lifetime *owner)
{
 if(!list||list->close_phase||list->close_busy)return 0;
 if(owner&&!ssx3_menu_scene_lifetime_retain(owner))return 0;
 struct ssx3_menu_scene_lifetime *old=list->mesh_owner;
 list->mesh_owner=owner;list->pending_actor_scene=NULL;list->pending_player_scene=NULL;list->bones_resolved=0;
 ssx3_menu_scene_lifetime_release(&old);
 return 1;
}

int ssx3_menu_particles_bind_actor_scene(struct ssx3_menu_particle_collection *list,
 struct ssx3_menu_actor *actor)
{
 if(!list||!actor||list->actor!=actor||!actor->scene||actor->lifetime||
    list->close_phase||list->close_busy)return 0;
 struct ssx3_menu_scene_lifetime *old=list->mesh_owner;
 list->mesh_owner=NULL;list->pending_actor_scene=actor->scene;list->bones_resolved=0;
 ssx3_menu_scene_lifetime_release(&old);
 return 1;
}
int ssx3_menu_particles_publish_actor_scene(struct ssx3_menu_particle_collection *list)
{
 if(!list||!list->actor||!list->pending_actor_scene||!list->actor->lifetime||
    list->actor->scene!=list->pending_actor_scene||
    ssx3_menu_scene_lifetime_scene(list->actor->lifetime)!=list->pending_actor_scene)return 0;
 return ssx3_menu_particles_bind_scene(list,list->actor->lifetime);
}

/* 26994 binds the actual Player scene before load/adoption. The pending
 * pointer is a direct borrow from Player, not an invented scene owner. */
int ssx3_player_particles_bind_scene(struct ssx3_menu_particle_collection *list)
{
 if(!list||!list->player||!list->player->scene_load.scene||
    list->player->scene_lifetime||list->close_phase||list->close_busy)return 0;
 struct ssx3_menu_scene_lifetime *old=list->mesh_owner;
 list->mesh_owner=NULL;list->pending_player_scene=list->player->scene_load.scene;
 list->bones_resolved=0;ssx3_menu_scene_lifetime_release(&old);return 1;
}
int ssx3_player_particles_publish_scene(struct ssx3_menu_particle_collection *list)
{
 if(!list||!list->player||!list->pending_player_scene||!list->player->scene_lifetime||
    ssx3_menu_scene_lifetime_scene(list->player->scene_lifetime)!=list->pending_player_scene)return 0;
 return ssx3_menu_particles_bind_scene(list,list->player->scene_lifetime);
}
