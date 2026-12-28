#include "audio/process/sound_cancel_outcome.h"
#include "player/state/reset.h"
#include "services/process/actor.h"
#include "services/process/process_callbacks.h"
#include "player/state/owner.h"
#include "player/state/lifecycle.h"
#include "player/state/transition.h"
#include "player/state/reset_route.h"
#include "player/state/service_scale.h"
#include "player/manager/manager.h"
#include "player/animation/events.h"
#include "player/animation/sound.h"
#include "frontend/animation/owner.h"
#include "frontend/scenes/mesh_scene.h"
#include "frontend/scenes/scene_lifetime.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "services/modes/game_mode_selection.h"
#include "gameplay/states/transition_manager.h"
#include "gameplay/metrics/metrics.h"
#include "gameplay/metrics/scores.h"
#include "scripts/world/process.h"
#include "gameplay/views/view.h"
#include "gameplay/views/layout.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>

int ssx3_player_resume_course(struct ssx3_player *p,const struct ssx3_player_reset_services *s,int reset_camera)
{
 if(!p||!s||!s->module)return EINVAL;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists||!a->lists[2].head)return ENODATA;
 __m128 velocity=_mm_mul_ps(_mm_loadu_ps(p->transform+4),_mm_set1_ps(833.3334f));
 a->lists[2].head->transform_parameter=0;
 _mm_storeu_ps(p->velocity,velocity);p->velocity[2]=0.0f;
 int e=ssx3_player_effects_reset(p,s->renderer,s->effects,s->settings,ssx3_gameplay_module_splash_views(s->module));if(e)return e;
 if(reset_camera){
  struct ssx3_native_game_view_layout *views=s->module->views;
  if(!views||!views->owned_views[0]||!s->players)return ENODATA;
  e=ssx3_game_view_reset_player(views->owned_views[0],p,ssx3_player_manager_tick(s->players));if(e)return e;
  if(s->physics_step&&s->module->schedule.cameras.count&&p->local_human_index<0){
   struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
   if(!scene)return ENODATA;
   scene->physics_history.recovery_step=s->physics_step->stamp.step;
  }
 }
 return ssx3_wscript_process_enqueue_player_reset(s->scripts);
}

/*35630/25E00/25EF0: capture the real spawn before any metrics/Physics
 * operation; 2C580 is read only by the two authored offset branches. */
static int place_spawn(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 int group,int index,int offset,float lift,uint32_t animation)
{
 if(!s->track)return ENODATA;
 const struct ssx3_player_track_spawn *spawn=ssx3_player_track_find(s->track,group,index);if(!spawn)return ENODATA;
 float position[4]={spawn->position[0],spawn->position[1],spawn->position[2],1.0f};
 float direction[4]={spawn->direction[0],spawn->direction[1],spawn->direction[2],offset?0.0f:1.0f};
 if(offset){
  float scale;int e=ssx3_player_service_scale(s->characters,s->mode,(unsigned)p->selection_index,&scale);if(e)return e;
  double product=ssx3_native_pc24_mul_pair_extended(scale,90.0f);
  float distance=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(product,90.0f));
  _mm_storeu_ps(position,_mm_add_ps(_mm_loadu_ps(position),_mm_mul_ps(_mm_loadu_ps(direction),_mm_set1_ps(distance))));
 }
 return ssx3_player_reset_place(p,s,position,direction,lift,animation);
}
int ssx3_player_restart_event_spawn_index(struct ssx3_player *p,const struct ssx3_player_reset_services *s,int32_t index)
{
 if(!p||!s||!s->track||!p->metrics)return EINVAL;
 if(p->reset.failure)return p->reset.failure;if(p->reset.running)return EBUSY;
 const struct ssx3_player_track_spawn *spawn=ssx3_player_track_find(s->track,2,index);if(!spawn)return ENODATA;
 float position[4]={spawn->position[0],spawn->position[1],spawn->position[2],1.0f};
 float direction[4]={spawn->direction[0],spawn->direction[1],spawn->direction[2],1.0f};
 p->reset.running=1;float penalty=0;int e=ssx3_rider_metrics_course_reset(p->metrics,1,&penalty);
 if(!e)e=ssx3_player_physics_change_submode(p,s,0);
 if(!e)e=ssx3_player_physics_change_mode(p,s,0);
 if(!e)e=ssx3_player_reset_place(p,s,position,direction,0.0f,5);
 p->reset.running=0;if(e)p->reset.failure=e;return e;
}
int ssx3_player_restart_event_spawn(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{return ssx3_player_restart_event_spawn_index(p,s,1);}
static int reset_body(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!s->render_world||!p->physics.constructed)return ENODATA;
 const struct ssx3_render_world *w=s->render_world;
 p->physics.mode=3;p->physics.submode=13;
 p->reset.value_154=p->reset.value_158=0;p->reset.value_150=-1;
 int e=ssx3_player_reset_metrics(p);if(e)return e;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;if(!a||!a->lists)return ENODATA;
 ssx3_menu_animation_owner_reset(a,w->identity_transform);
 e=ssx3_player_prepare_spawn_stance(p,s->characters);if(e)return e;
 e=place_spawn(p,s,1,p->selection_index,1,0.0f,5);if(e)return e;
 if(!s->module||!s->module->process)return ENODATA;
 e=ssx3_player_reset_track(p,s->track,&s->module->process->player,0);if(e)return e;
 struct ssx3_player_reset_route route;
 e=ssx3_player_select_reset_route(s->characters,s->service_data,s->mode,s->courses,(unsigned)p->selection_index,&route);if(e)return e;
 if(route.kind==SSX3_PLAYER_RESET_STANDARD){
  e=ssx3_player_initial_physics_enter_six(p,s->animations,s->catalog,s->random,w->identity_transform,w->homogeneous_origin,w->unit_axes[2]);if(e)return e;
 }else if(route.kind==SSX3_PLAYER_RESET_SPECIAL){
  if(!s->special_lift)return ENODATA;
  e=place_spawn(p,s,2,p->selection_index,1,*s->special_lift,0x11f);if(e)return e;
  e=ssx3_player_transition_initial_special(p,s);if(e)return e;
  float contribution;e=ssx3_player_finish_jump_score(p,0,0,&contribution);if(e)return e;
  /*264E0 discards354F0's real result; it does not call2F040 here. */
 }else {
  float penalty;e=ssx3_rider_metrics_course_reset(p->metrics,1,&penalty);if(e)return e;
  e=ssx3_player_transition_initial_course(p,s);if(e)return e;
  e=place_spawn(p,s,route.spawn_group,route.spawn_player,0,0.0f,5);if(e)return e;
  e=ssx3_player_resume_course(p,s,0);if(e)return e;
 }
 if(!s->mode)return ENODATA;
 if(s->mode->session){p->effect_scalar_364=p->reset.scalar_acc;
  if(p->effect_value_370==3)p->effect_scalar_364=0.0f;else if(!p->effect_value_370)p->effect_scalar_364=1.0f;}
 p->surface_blend=0;p->effect_intensity_35c=0.0f;p->effect_mode_360=0;
 p->contact_elapsed_4d0=-1.0f;p->score_disqualified_4e0=0;
 if(!s->players)return ENODATA;p->contact_start_tick_4d4=ssx3_player_manager_tick(s->players);
 p->reset.value_4d8=p->reset.value_4dc=p->reset.value_5fc=0;
 p->effect_intensity_354=p->air_stream_intensity=0.0f;p->reset.value_600=0;
 if(!p->player_class||!p->player_class->reset_after_placement)return ENODATA;p->player_class->reset_after_placement(p);
 e=ssx3_player_effects_reset(p,s->renderer,s->effects,s->settings,ssx3_gameplay_module_splash_views(s->module));if(e)return e;
 p->camera_contact_value_604=0.0f;p->reset.flag_608=p->camera_flag_609=p->reset.flag_168=0;
 p->reset.value_16c=0;p->reset.value_170=-1;p->score_winner_178=1;
 if(!s->module)return ENODATA;
 if(s->module->views&&p->local_human_index>=0){
  struct ssx3_transition_manager *transition=ssx3_gameplay_module_transition(s->module,p->local_human_index);
  if(!transition)return ENODATA;
  if(ssx3_transition_manager_mode(transition)==1){e=ssx3_transition_manager_reset(transition);if(e)return e;}
 }
 p->reset.value_60c=0;return 0;
}
int ssx3_player_reset_abort_continue(struct ssx3_player *p,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!p)return EINVAL;
 out->operation_error=p->reset.failure;out->cleanup_error=p->reset.cleanup_error;
 if(p->reset.running)return EBUSY;
 if(!p->reset.failure){out->completed=1;return out->cleanup_error;}
 p->reset.aborting=1;
 struct ssx3_player_animation_sound_operation *rider=ssx3_player_rider_sound_operation(p);
 if(rider){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_animation_sound_abort_continue(rider,&child);
  if(!out->operation_error)out->operation_error=child.operation_error;
  if(child.cleanup_error&&!p->reset.cleanup_error)p->reset.cleanup_error=child.cleanup_error;
  out->cleanup_error=p->reset.cleanup_error;if(!child.completed)return e?e:EBUSY;
 }
 p->reset.aborting=0;out->completed=1;return out->cleanup_error;
}
int ssx3_player_reset_attempt_continue(struct ssx3_player *p,const struct ssx3_player_reset_services *s,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!p||!s)return EINVAL;
 out->operation_error=p->reset.failure;out->cleanup_error=p->reset.cleanup_error;
 if(p->manager_owner){struct ssx3_player_manager *m=p->manager_owner;
  int frame_owned=m->frame.active&&m->frame_executing&&!m->frame.error&&m->frame_operation&&
   s->players==m&&s->module==m->gameplay&&m->gameplay&&m->gameplay->process&&m->gameplay->process->callbacks&&
   ssx3_native_actor_operation_current(m->gameplay->process->callbacks->actor,m->frame_operation)&&
   p->selection_index>=0&&p->selection_index<6&&m->players[p->selection_index]==p;
  if(m->sound_start_borrowers||m->mission_construct.stage||
     ((m->frame.active||m->state3_physics_effects.active)&&!frame_owned))return EBUSY;
 }
 if(p->reset.running)return EBUSY;
 if(!p->reset.failure){
  if(p->load_state!=7){out->completed=1;return out->cleanup_error;}
  p->reset.running=1;int e=reset_body(p,s);p->reset.running=0;
  if(!e){out->completed=1;return out->cleanup_error;}p->reset.failure=e;
 }
 return ssx3_player_reset_abort_continue(p,out);
}
int ssx3_player_reset_attempt(struct ssx3_player *p,const struct ssx3_player_reset_services *s,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_player_reset_attempt_continue(p,s,&out);*completed=out.completed;
 return out.operation_error?out.operation_error:out.completed?out.cleanup_error:e;
}
int ssx3_player_reset(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{int completed=0;return ssx3_player_reset_attempt(p,s,&completed);}
