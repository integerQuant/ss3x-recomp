#include "player/spray/spray.h"
#include "player/state/owner.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/mesh_scene.h"
#include "scene/mesh/hierarchy_asset.h"
#include <errno.h>
#include <limits.h>
/* 1407E0 resolves these names against Player's real scene group 0. Missing
 * names remain -1, as the original lookup does. */
int ssx3_player_spray_bind_bones(struct ssx3_player_spray *s,const struct ssx3_player *p)
{
 static const char *const names[30]={
 "shinleft","footleft","shinright","footright","thighleft","thighright","hips","lowerspine","middlespine","upperspine","neck","clavicleleft","handright","bicepleft","biceptwistleft",
 "shinleft","footleft","shinright","footright","thighleft","thighright","hips","lowerspine","middlespine","forearmleft","handleft","clavicleright","bicepright","biceptwistright","forearmright"};
 if(!s||!p||!s->bone_indices||!p->scene_lifetime)return EINVAL;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 if(!scene)return ENODATA;
 const struct ssx3_menu_mesh_scene_group *g=NULL;
 for(size_t i=0;i<scene->group_count;i++)if(scene->groups[i].sort_key==0){g=&scene->groups[i];break;}
 if(!g||!g->hierarchy)return ENODATA;
 for(unsigned i=0;i<30;i++){
  int32_t local=ssx3_mesh_hierarchy_find_name(g->hierarchy,names[i]);
  if(local<0)s->bone_indices[i]=-1;
  else{if(g->first_matrix>(size_t)INT32_MAX-(size_t)local)return EOVERFLOW;
   s->bone_indices[i]=(int32_t)(g->first_matrix+(size_t)local);}
 }
 s->bound=1;return 0;
}
