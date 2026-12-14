#include "physics/player_frame.h"
#include "player/player_owner.h"
#include "player/player_reset.h"
#include "frontend/menu_scene_lifetime.h"
#include "frontend/menu_animation_owner.h"
#include "frontend/menu_animation_update.h"
#include "rendering/renderer_owner.h"
#include <errno.h>
int ssx3_player_frame_pose(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->render_world||!p->scene_lifetime)return EINVAL;
 if(p->load_state!=7||p->reset.failure||p->physics.input_failure)return p->reset.failure?p->reset.failure:p->physics.input_failure?p->physics.input_failure:EBUSY;
 const struct ssx3_render_world *w=s->render_world;
 int e=ssx3_player_update_transform(p,w->normalization_refinement,w->normalization_half);if(e)return e;
 if(p->effect_owner_active)return 0;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!s->animations||!s->catalog||!s->random)return ENODATA;
 e=ssx3_player_animation_update(a,s->animations,s->catalog,s->random,p->load_prefix.character_mask,
  p->animation_filter,1.0f,w->identity_transform,p);if(e)return e;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 if(!scene)return ENODATA;
 return ssx3_player_compose_pose(p,scene,w);
}
