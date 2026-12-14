#include "physics/control/manager_empty.h"
#include "player/manager/manager.h"
#include "player/physics/step.h"
#include "physics/triggers/proximity.h"
#include "player/state/reset.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "gameplay/states/state_transition.h"
#include "services/process/game_process_context.h"
#include "gameplay/course/course.h"
#include "services/process/process_callbacks.h"
#include "services/process/execution_manager.h"
#include "services/game/game_services.h"
#include "services/game/game_services_data.h"
#include "frontend/riders/character_process.h"
#include "player/state/lifecycle.h"
#include "physics/control/human.h"
#include "player/state/owner.h"
#include "player/manager/rules.h"
#include "player/manager/selection.h"
#include "frontend/startup/owner.h"
#include "audio/process/sound_process.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

/* 13860's real 1A470 reset preserves the identifiers initialized by 1AA30. */
static void danger_reset(struct ssx3_danger_manager *d)
{
 d->registration_error=0;d->count=0;
 for(unsigned i=0;i<64;i++){
  d->states[i]=2;
  d->secondary[i].next=i+1<64?&d->secondary[i+1]:NULL;
 }
 for(unsigned i=0;i<6;i++)d->group_count[i]=d->group_state[i]=0;
 d->active=NULL;d->free_list=&d->secondary[0];d->flags=0;
}
static int empty_slots(const struct ssx3_player_manager *m)
{
 for(unsigned i=0;i<6;i++)if(m->players[i])return 0;
 for(unsigned i=0;i<2;i++)if(m->humans[i]||m->owned_humans[i])return 0;
 for(unsigned i=0;i<5;i++)if(m->computers[i]||m->computer_actors[i])return 0;
 return m->mission_riders[0]==NULL;
}
int ssx3_player_manager_initialize_empty(struct ssx3_player_manager *m,
 const struct ssx3_player_reset_services *s,struct ssx3_animation_runtime *animation,
 struct ssx3_native_file_channel *files,const int *priority)
{
 if(m&&m->domain_timing.owner)return EBUSY;
 if(m&&(m->shutdown_stage||(m->danger&&m->danger->frame_stage)))return EBUSY;
 if(!m||!s||!animation||!files||!priority||!m->constructed||m->construction_error||
    s->players!=m||s->module!=m->gameplay||!s->module||!s->module->process||
    !s->service_data||!s->service_data->owner||!s->characters||!m->focus||!m->danger)return EINVAL;
 if(m->player_count||m->human_count||m->computer_count||m->computer_actor_count||m->mission_count||
    m->focus->count||m->focus->state||m->danger->active||m->animation.owner.registry||!empty_slots(m))return EBUSY;
 if(m->empty_init_complete||m->empty_init_failure||m->populated_init.stage)return EBUSY;
 /* 139C0 consumes the live 33921C value before its real 4FBD0 restore.
  * Its Replay branch dereferences actual Humans, so it is not admitted here. */
 if(s->characters->active_selections[13]||s->module->process->game_mode.replay_active)return ENOTSUP;
 m->focus->state=0;m->focus->current=-1;danger_reset(m->danger);
 m->state_flag_14=m->state_flag_15=m->state_flag_8d=0;
 m->player_count=m->human_count=m->computer_count=m->computer_actor_count=m->mission_count=0;
 m->source_1c=0;m->state=0;ssx3_player_manager_set_state(m,1);
 memset(m->players,0,sizeof m->players);memset(m->humans,0,sizeof m->humans);
 memset(m->computers,0,sizeof m->computers);memset(m->computer_actors,0,sizeof m->computer_actors);
 memset(m->mission_riders,0,sizeof m->mission_riders);
 int e=ssx3_player_animation_source_construct(&m->animation,animation);if(e)goto failed;
 enum ssx3_animation_runtime_result result=ssx3_player_animation_source_load(&m->animation,files,priority);
 if(result!=SSX3_ANIMATION_RUNTIME_OK){
  e=result==SSX3_ANIMATION_RUNTIME_NATIVE&&animation->native_error?animation->native_error:
    result==SSX3_ANIMATION_RUNTIME_NOMEM?ENOMEM:
    result==SSX3_ANIMATION_RUNTIME_BUSY?EBUSY:
    result==SSX3_ANIMATION_RUNTIME_INVALID?EINVAL:EIO;
  goto failed;
 }
 /* 139C0 obtains kinds 0, 1 and 7 in order, then its kind-0 virtual 0
  * restores the same active selection backing after the zero-count loop. */
 for(unsigned i=0;i<3;i++){
  static const unsigned kinds[3]={0,1,7};int present=0;
  e=ssx3_game_services_kind_access(s->service_data->owner,kinds[i],&present);if(e)goto failed;
  if(i<2&&!present){e=ENODATA;goto failed;}
 }
 int native=0;if(!ssx3_game_services_restore_active_selection_snapshot(s->service_data->owner,&native)){e=native?native:EIO;goto failed;}
 e=ssx3_player_manager_initialize_proximity(m);if(e)goto failed;
 e=ssx3_player_manager_physics_epoch(m);if(e)goto failed;
 m->physics_tick_present=0;m->tick=0;m->state_ticks=0;m->source_1c=0;m->source_18=-1;
 m->source_20=m->source_24=0;m->empty_init_complete=1;return 0;
 failed:m->empty_init_failure=e;return e;
}
static int close_initialization_continue(struct ssx3_player_manager *m,struct ssx3_native_file_channel *files,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m||!files)return EINVAL;
 out->operation_error=m->empty_init_failure;
 if(m->player_count||m->human_count||m->computer_count||m->computer_actor_count||m->mission_count)return EBUSY;
 struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_animation_source_close_continue(&m->animation,files,&child);
 if(!out->operation_error)out->operation_error=child.operation_error;out->cleanup_error=child.cleanup_error;
 if(!child.completed)return e?e:EBUSY;
 m->empty_init_complete=0;m->empty_init_failure=0;m->empty_frame_failure=0;out->completed=1;return out->cleanup_error;
}
int ssx3_player_manager_shutdown_initialization_continue(struct ssx3_player_manager *m,struct ssx3_native_file_channel *files,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m||m->shutdown_stage!=6)return EINVAL;
 return close_initialization_continue(m,files,out);
}
int ssx3_player_manager_shutdown_initialization(struct ssx3_player_manager *m,struct ssx3_native_file_channel *files)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_player_manager_shutdown_initialization_continue(m,files,&out);return out.completed?out.cleanup_error:e;
}
int ssx3_player_manager_close_initialization_continue(struct ssx3_player_manager *m,struct ssx3_native_file_channel *files,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m)return EINVAL;
 if(m->shutdown_stage||(m->danger&&m->danger->frame_stage)||m->populated_init.stage)return EBUSY;
 return close_initialization_continue(m,files,out);
}
int ssx3_player_manager_close_initialization(struct ssx3_player_manager *m,struct ssx3_native_file_channel *files)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_player_manager_close_initialization_continue(m,files,&out);return out.completed?out.cleanup_error:e;
}
static int empty_danger(const struct ssx3_danger_manager *d)
{
 if(d->registration_error||d->active||d->count)return 0;
 for(unsigned i=0;i<6;i++)if(d->group_count[i])return 0;
 return 1;
}
static int32_t signed_word(uint32_t x){int32_t n;memcpy(&n,&x,4);return n;}
int ssx3_player_manager_frame_empty(struct ssx3_player_manager *m,const struct ssx3_player_reset_services *s)
{
 if(m&&(m->state3_pose_frame.stage||m->cancellations.pose.active))return EBUSY;
 if(m&&m->danger&&m->danger->registration_error)return m->danger->registration_error;
 if(m&&(m->shutdown_stage||(m->danger&&m->danger->frame_stage)))return EBUSY;
 if(!m||!s||!m->constructed||m->construction_error||s->players!=m||s->module!=m->gameplay||
    !m->focus||!m->danger||!s->module||!s->module->process||!s->module->state_service.initialized)return EINVAL;
 if(m->empty_init_failure)return m->empty_init_failure;
 if(!m->empty_init_complete)return EBUSY;
 if(m->empty_frame_failure)return m->empty_frame_failure;
 if(m->player_count||m->human_count||m->computer_count||m->computer_actor_count||m->mission_count||
    m->focus->count||m->focus->state||!empty_danger(m->danger)||!empty_slots(m))return ENOTSUP;
 if(m->state!=1&&m->state!=2&&m->state!=5&&m->state!=6)return ENOTSUP;
 if(m->previous_state!=0&&m->previous_state!=1&&m->previous_state!=2&&m->previous_state!=5&&m->previous_state!=6)return ENOTSUP;
 if(signed_word(m->tick)%6==0&&m->ranking_kind)return ENOTSUP;
 /* 15440: all reached exit methods are empty. Entry 155E0 clears +15;
  * publish +08 after entry, then invoke the current state's update. */
 if(m->previous_state!=m->state){
  if(m->state==2)m->state_flag_15=0;
  m->previous_state=m->state;
 }
 if(m->state==1)ssx3_player_manager_set_state(m,2);
 else if(m->state==2)ssx3_player_manager_set_state(m,5);
 else if(m->state==5){
  m->state_ticks=signed_word((uint32_t)m->state_ticks+1u);
  /* 12AA0 returns true after its real zero-Human traversal. */
  ssx3_player_manager_set_state(m,6);
  /* CB080(5,0,0) publishes only; zero final byte does not call CAC90. */
  int e=ssx3_gameplay_state_request_deferred(s->module,5,0);
  if(e){m->empty_frame_failure=e;return e;}
 }
 int e=ssx3_player_manager_update_proximity(m,s);if(e){m->empty_frame_failure=e;return e;}
 /* 1B7E0's no-entry/no-object-set path, including its shared tick and
  * alternating phase. 1AA80's empty DangerMan traversal has no effects. */
 if(m->focus->current<0||signed_word(m->tick-(uint32_t)m->focus->current)>=20){
  m->focus->current=signed_word(m->tick);m->focus->enabled=!m->focus->enabled;
 }
 ++m->tick;return 0;
}

/* Continuation for 13860's populated normal-input 139C0. Source's 27510(0)
 * polls 26910 and yields to the real service threads; the caller of step does
 * the same without inventing a file completion, frame, or clock tick. */
int ssx3_player_manager_begin_populated(struct ssx3_player_manager *m,
 const struct ssx3_player_reset_services *s,const struct ssx3_player_lifecycle_inputs *parents,
 struct ssx3_native_game_action_owner *actions,struct ssx3_animation_runtime *animation,
 struct ssx3_native_file_channel *files,const int *priority)
{
 if(m&&m->domain_timing.owner)return EBUSY;
 if(m&&(m->shutdown_stage||(m->danger&&m->danger->frame_stage)))return EBUSY;
 if(!m||!s||!parents||!actions||!animation||!files||!priority||!m->constructed||m->construction_error||
    !m->gameplay||m->gameplay->players!=m||!m->gameplay->world||!m->gameplay->process||!m->gameplay->process->frontend||
    s->module!=m->gameplay||s->players!=m||parents->gameplay!=m->gameplay||
    parents->characters!=s->characters||parents->service_data!=s->service_data||
    !s->characters||!s->service_data||!s->service_data->owner||parents->services!=s->service_data->owner||
    s->service_data->mode_selection!=&m->gameplay->process->game_mode.selection||
    !parents->sound||parents->sound->files!=files||m->gameplay->process->frontend->files!=files||
    m->gameplay->process->frontend->actions!=actions||m->gameplay->process->frontend->services!=parents->services||
    !m->focus||!m->danger)return EINVAL;
 if(m->player_count||m->human_count||m->computer_count||m->computer_actor_count||m->mission_count||
    m->focus->count||m->focus->state||m->danger->active||m->animation.owner.registry||!empty_slots(m)||
    m->empty_init_complete||m->empty_init_failure||m->populated_init.stage||m->mission_construct.stage||m->phase_construct.kind||
    m->phase_retire_kind||m->phase_rebuild_stage||m->phase_append_stage||m->course_reset_stage||
    m->transition_reset_stage||m->sound_start_borrowers||m->actor_registry_borrowers||
    m->state3_prefix_stage||m->state3_preframe.stage||m->state3_input.stage||m->state3_control.stage||
    m->state3_animation.stage||(m->state3_pose_frame.stage||m->cancellations.pose.active)||m->state3_course_progress.stage||
    m->state3_effect_frame.stage||m->state3_post_effects.stage||m->state3_wake_frame.stage||m->state3_spark_frame.stage||m->mission_construct.stage||m->frame.active||m->state3_physics_effects.active||m->state3_through_physics_effects.stage)return EBUSY;
 if(m->gameplay->views||m->gameplay->course_input||m->gameplay->state_two.active||
    m->gameplay->state_three.stage||m->gameplay->state_three_update.stage||
    m->gameplay->state_service.state_one_stage||m->gameplay->state_service.state_one_update_stage||
    m->gameplay->state_service.state_four_stage)return EBUSY;
 if(m->gameplay->process->game_mode.replay_active)return ENOTSUP;
 uint32_t n=s->characters->active_selections[13];if(n<1||n>2)return ENOTSUP;
 if(s->mode!=&m->gameplay->process->game_mode.selection||s->track!=&m->gameplay->process->ai_paths.data||
    s->world!=m->gameplay->player_world||s->render_world!=m->gameplay->world->render||
    s->settings!=m->gameplay->world->light_settings||!s->world||!s->render_world||
    !s->scripts||!s->animations||!s->catalog)return ENODATA;
 m->populated_init.stage=1;m->populated_init.index=0;
 m->populated_init.reset=s;m->populated_init.parents=parents;m->populated_init.actions=actions;
 m->populated_init.runtime=animation;m->populated_init.files=files;m->populated_init.priority=priority;
 return 0;
}
static int populated_fail(struct ssx3_player_manager *m,int error)
{
 if(!m->populated_init.failure){m->populated_init.failure=error?error:EIO;
  struct ssx3_player *p=m->populated_init.index<2&&m->owned_humans[m->populated_init.index]?&m->owned_humans[m->populated_init.index]->player:NULL;
  fprintf(stderr,"native rider initialization failed: error=%d stage=%u index=%u count=%u controller=%d load=%d reset_pending=%u load_error=%d scene=%u/%d prefix=%u/%d reset_error=%d physics_error=%d course_reset=%u/%u\n",
   m->populated_init.failure,m->populated_init.stage,m->populated_init.index,m->populated_init.count,m->populated_init.controller,
   p?p->load_state:-1,p?p->load_reset_pending:0,p?p->load_error:0,p?p->scene_load.stage:0,p?p->scene_load.failure:0,
   p?p->load_prefix.started:0,p?p->load_prefix.failure:0,p?p->reset.failure:0,p?p->physics.input_failure:0,m->course_reset_stage,m->course_reset_index);
 }
 return m->populated_init.failure;
}
int ssx3_player_manager_step_populated(struct ssx3_player_manager *m,int *ready)
{
 if(m&&(m->shutdown_stage||(m->danger&&m->danger->frame_stage)))return EBUSY;
 if(!m||!ready)return EINVAL;*ready=0;
 if(m->domain_timing.owner)return EBUSY;
 if(!m->populated_init.stage)return EINVAL;
 if(m->populated_init.cancelling)return EBUSY;
 if(m->populated_init.failure)return m->populated_init.failure;
 const struct ssx3_player_reset_services *s=m->populated_init.reset;
 const struct ssx3_player_lifecycle_inputs *parents=m->populated_init.parents;
 struct ssx3_game_services_owner *services=s->service_data->owner;
 int e=0,native=0,present=0;
 if(m->populated_init.stage==1){
  m->focus->state=0;m->focus->current=-1;danger_reset(m->danger);
  m->state_flag_14=m->state_flag_15=m->state_flag_8d=0;
  m->player_count=m->human_count=m->computer_count=m->computer_actor_count=m->mission_count=0;
  m->source_1c=0;m->state=0;ssx3_player_manager_set_state(m,1);
  memset(m->players,0,sizeof m->players);memset(m->humans,0,sizeof m->humans);
  memset(m->computers,0,sizeof m->computers);memset(m->computer_actors,0,sizeof m->computer_actors);
  memset(m->mission_riders,0,sizeof m->mission_riders);
  e=ssx3_player_animation_source_construct(&m->animation,m->populated_init.runtime);if(e)return populated_fail(m,e);
  enum ssx3_animation_runtime_result r=ssx3_player_animation_source_load(&m->animation,m->populated_init.files,m->populated_init.priority);
  if(r!=SSX3_ANIMATION_RUNTIME_OK){e=r==SSX3_ANIMATION_RUNTIME_NATIVE&&m->populated_init.runtime->native_error?m->populated_init.runtime->native_error:r==SSX3_ANIMATION_RUNTIME_NOMEM?ENOMEM:r==SSX3_ANIMATION_RUNTIME_BUSY?EBUSY:r==SSX3_ANIMATION_RUNTIME_INVALID?EINVAL:EIO;return populated_fail(m,e);}
  for(unsigned i=0;i<3;i++){static const unsigned kinds[3]={0,1,7};
   e=ssx3_game_services_kind_access(services,kinds[i],&present);if(e)return populated_fail(m,e);
   if(i<2&&!present)return populated_fail(m,ENODATA);
  }
  /* Source reads 33921C after all three kind getters, not at begin. */
  uint32_t count=s->characters->active_selections[13];
  if(count<1||count>2)return populated_fail(m,ENOTSUP);
  m->populated_init.count=count;m->populated_init.stage=2;
 }
 while(m->populated_init.stage==2){
  unsigned i=m->populated_init.index;
  if(i==m->populated_init.count){m->populated_init.stage=4;break;}
  e=ssx3_player_manager_controller(s->characters,s->service_data,i,&m->populated_init.controller);
  if(e)return populated_fail(m,e);
  e=ssx3_player_human_create(&m->owned_humans[i],parents);if(e)return populated_fail(m,e);
  struct ssx3_player_human *h=m->owned_humans[i];if(!h)return populated_fail(m,ENOMEM);
  struct ssx3_player *p=&h->player;
  m->players[i]=p;p->manager_owner=m;p->selection_index=(int32_t)i;p->local_human_index=(int32_t)i;
  int32_t scheme;e=ssx3_player_manager_selection_value(s->characters,s->service_data,i,&scheme);if(e)return populated_fail(m,e);
  e=ssx3_player_human_bind_input_values(h,m->populated_init.actions,m->populated_init.controller,scheme);if(e)return populated_fail(m,e);
  e=ssx3_player_prepare_focus(p,m->focus);if(e)return populated_fail(m,e);
  e=ssx3_player_prepare_metrics(p);if(e)return populated_fail(m,e);
  e=ssx3_player_manager_apply_human_rules(p,&m->gameplay->process->frontend->frontend_rules,i);if(e)return populated_fail(m,e);
  p->effect_scalar_364=0.0f;
  m->populated_init.stage=3;
 }
 if(m->populated_init.stage==3){
  unsigned i=m->populated_init.index;struct ssx3_player_human *h=m->owned_humans[i];
  int loaded=0;e=ssx3_player_human_load(h,m->populated_init.files,s,&loaded);if(e)return populated_fail(m,e);
  if(!loaded)return 0;
  e=ssx3_player_manager_selection_order(s->service_data->mode_selection,i,i);if(e)return populated_fail(m,e);
  m->humans[i]=&h->player;++m->populated_init.index;m->populated_init.stage=2;
  return 0;
 }
 if(m->populated_init.stage==4){
  if(!ssx3_game_services_restore_active_selection_snapshot(services,&native))return populated_fail(m,native?native:EIO);
  m->player_count=(int32_t)m->populated_init.count;m->human_count=(int32_t)m->populated_init.count;
  m->populated_init.stage=5;
 }
 if(m->populated_init.stage==5){
  int pending=0;e=ssx3_player_manager_reset_all_for_transition_attempt(m,services,&pending);
  if(e){if(pending)return 0;return populated_fail(m,e);}
  m->source_20=m->source_24=0;m->empty_init_complete=1;
  memset(&m->populated_init,0,sizeof m->populated_init);*ready=1;
 }
 return 0;
}
int ssx3_player_manager_cancel_populated_continue(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m)return EINVAL;
 if(m->domain_timing.owner&&(m->populated_init.stage||m->cancellations.populated.active))return EBUSY;
 if(m->shutdown_stage||(m->danger&&m->danger->frame_stage))return EBUSY;
 if(m->populated_init.stage){struct ssx3_native_gameplay_state *g=m->gameplay;
  if(!g||!g->process||!g->process->callbacks)return EINVAL;
  if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
  if(g->loading_prefix&&g->loading_prefix->worker_task&&(!g->loading_prefix->worker_manager||
     ssx3_native_execution_manager_pending(g->loading_prefix->worker_manager)==g->loading_prefix->worker_task))return EBUSY;
 }
 struct ssx3_runtime_cancel *c=&m->cancellations.populated;ssx3_runtime_cancel_begin(c,m->populated_init.failure);
 ssx3_runtime_cancel_cleanup(c,m->populated_init.cleanup_error);
 if(!m->populated_init.stage)return ssx3_runtime_cancel_complete(c,out);
 if(m->gameplay&&m->gameplay->course_input)return ssx3_runtime_cancel_pending(c,out,EBUSY);
 m->populated_init.cancelling=1;
 if(c->cursor==0){if(m->course_reset_stage||m->cancellations.course_reset.active){struct ssx3_sound_cancel_outcome child={0};
   int e=ssx3_player_manager_cancel_course_reset_continue(m,&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);
  }c->cursor=1;
 }
 if(c->cursor==1){while(c->index<2){unsigned i=c->index;
   if(m->owned_humans[i]){struct ssx3_player *p=&m->owned_humans[i]->player;
    if(p->load_finalizing)return ssx3_runtime_cancel_pending(c,out,EBUSY);
    struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_quiesce_gameplay_continue(p,&child);
    ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);
   }++c->index;
  }c->index=0;c->cursor=2;
 }
 if(c->cursor==2){while(c->index<2){unsigned i=1-c->index;
   if(m->owned_humans[i]){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_human_close_continue(&m->owned_humans[i],&child);
    ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);
   }m->players[i]=NULL;m->humans[i]=NULL;++c->index;
  }m->human_count=m->player_count=0;c->cursor=3;
 }
 struct ssx3_sound_cancel_outcome child={0};int e=close_initialization_continue(m,m->populated_init.files,&child);ssx3_runtime_cancel_join(c,&child);
 if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);
 memset(&m->populated_init,0,sizeof m->populated_init);return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_player_manager_cancel_populated(struct ssx3_player_manager *m)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_player_manager_cancel_populated_continue(m,&out);
 return out.completed?out.cleanup_error:e;
}
