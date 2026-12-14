#include "player/player_reset.h"
#include "player/player_owner.h"
#include "frontend/menu_scene_lifetime.h"
#include "rendering/renderer_owner.h"
#include "gameplay/gameplay_owner.h"
#include "gameplay/game_view_layout.h"
#include "gameplay/game_view_controller.h"
#include "player/player_manager.h"
#include "player/player_step.h"
#include <errno.h>
#include <string.h>

int ssx3_player_reset_place(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const float position[4],const float direction[4],float lift,uint32_t animation)
{
 if(!p||!s||!s->world||!s->render_world||!s->placement_radius||!position||!direction)return EINVAL;
 const struct ssx3_render_world *w=s->render_world;
 int e=ssx3_player_physics_discontinuity(p);if(e)return e;
 e=ssx3_player_impact_reset(&p->impact_publication);if(e)return e;
 e=ssx3_player_place_geometry(p,s->world,position,direction,lift,*s->placement_radius,
  w->unit_axes[2],w->zero_vector,w->normalization_refinement,w->normalization_half);if(e)return e;
 memcpy(p->reset.vector_430,w->zero_vector,sizeof p->reset.vector_430);
 memcpy(p->reset.vector_440,w->zero_vector,sizeof p->reset.vector_440);
 p->reset.value_450=p->reset.value_454=0.0f;p->reset.value_36c=1.0f;
 p->reset.value_390=p->reset.value_394=0;
 memcpy(p->reset.vector_3a0,w->zero_vector,sizeof p->reset.vector_3a0);
 p->effect_intensity_3b0=0.0f;p->reset.value_3b8=0;p->reset.value_3b4=-1;
 p->reset.physics_3bc=0.0f;
 e=ssx3_player_spawn_animation(p,s->animations,s->catalog,s->random,animation,
  w->identity_transform,w->homogeneous_origin,w->unit_axes[2]);if(e)return e;
 if(!p->scene_lifetime)return ENODATA;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);if(!scene)return ENODATA;
 e=ssx3_player_finish_placement_pose(p,scene,w,p->physics.submode,s->course_progress);if(e)return e;
 if(!p->nearby.functional_active){e=ssx3_player_nearby_complete(&p->nearby,s->module?s->module->dynamic_objects:NULL);if(e)return e;}
 /*25DC5 tests exactly indices0/1. First-load NULL GameViewMan is genuine. */
 int32_t index=p->local_human_index;
 if(index==0||index==1){
  if(!s->module)return ENODATA;
   struct ssx3_native_game_view_layout *views=s->module->views;
   if(views){
    if(views->closing)return EBUSY;
    if(views->construction_error)return views->construction_error;
   if(!s->players||!views->controllers[index])return ENODATA;
   e=ssx3_game_view_controller_reset(views->controllers[index],ssx3_player_manager_tick(s->players));if(e)return e;
  }
 }
 return 0;
}
