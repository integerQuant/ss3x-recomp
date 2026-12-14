#include "player/player_manager_transition_pose.h"
#include "player/player_manager.h"
#include "player/player_owner.h"
#include "player/player_reset.h"
#include "frontend/menu_animation_owner.h"
#include "frontend/menu_animation_update.h"
#include "frontend/menu_scene_lifetime.h"
#include "frontend/menu_scene_pose.h"
#include "rendering/renderer_owner.h"
#include <errno.h>

int ssx3_player_manager_transition_pose(struct ssx3_player_transition_pose *op,
 struct ssx3_player_manager *m,const struct ssx3_player_reset_services *s)
{
 if(!op||!m||!s||!s->render_world||!s->animations||!s->catalog||!s->random)return EINVAL;
 if(op->error)return op->error;
 if(op->manager&&(op->manager!=m||op->services!=s))return EBUSY;
 if(!op->manager){op->manager=m;op->services=s;}
 if(m->player_count<0||m->player_count>6)return op->error=ERANGE;
 while(op->index<m->player_count){
  struct ssx3_player *p=m->players[op->index];
  if(!p||p->manager_owner!=m||!p->scene_lifetime||!p->load_prefix.animation.animation)
   return op->error=ENODATA;
  struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
  if(!scene)return op->error=ENODATA;
  int e;
  if(op->stage==0){ /* 1F0B0(1.0): RiderAnim update and evaluation. */
   e=ssx3_player_animation_update(p->load_prefix.animation.animation,s->animations,s->catalog,s->random,
    p->load_prefix.character_mask,p->animation_filter,1.0f,s->render_world->identity_transform,p);
   if(e)return op->error=e;
   op->stage=1;
  }
  if(op->stage==1){ /* 24630: compose the actual Player scene pose. */
   e=ssx3_player_compose_pose(p,scene,s->render_world);if(e)return op->error=e;
   op->stage=2;
  }
  if(op->stage==2){ /* 20BC20: propagate the actual scene matrices. */
   if(!ssx3_menu_scene_update_pose_matrices(scene))return op->error=scene->pose_error?scene->pose_error:EIO;
   op->stage=0;++op->index;
  }
 }
 op->manager=NULL;op->services=NULL;op->index=0;return 0;
}
