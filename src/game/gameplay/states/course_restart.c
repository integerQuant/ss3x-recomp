#include "gameplay/states/state_transition.h"
#include "gameplay/session/owner.h"
#include "gameplay/session/cancel.h"
#include "gameplay/session/schedule.h"
#include "gameplay/course/course_input.h"
#include "gameplay/views/process.h"
#include "gameplay/views/layout.h"
#include "gameplay/views/view.h"
#include "gameplay/views/controller.h"
#include "gameplay/world/world.h"
#include "audio/process/sound_process.h"
#include "audio/gameplay/sound_player_special.h"
#include "frontend/startup/owner.h"
#include "frontend/ui/context_lookup.h"
#include "frontend/ui/first_state_context.h"
#include "grid/actors/actor.h"
#include "grid/actors/actor_process.h"
#include "grid/avalanche/owner.h"
#include "physics/sound/player_queue.h"
#include "physics/triggers/course_trigger.h"
#include "player/manager/manager.h"
#include "player/state/process.h"
#include "rendering/effects/game_effect_buckets.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "rendering/scene/grid_crowd2d.h"
#include "rendering/scene/grid_crowd3d.h"
#include "rendering/scene/grid_effect_groups.h"
#include "replay/replay_owner.h"
#include "scripts/runtime/script_runtime.h"
#include "scripts/runtime/script_course.h"
#include "scripts/world/process.h"
#include "scripts/world/missions.h"
#include "services/game/game_music.h"
#include "services/game/game_services.h"
#include "services/modes/game_mode.h"
#include "services/process/game_process_context.h"
#include "services/process/runtime_cancel.h"
#include <errno.h>
#include <limits.h>
#include <string.h>

static int course_restart_finish_sound(struct ssx3_native_gameplay_state *g);
int ssx3_gameplay_course_restart_finish_sound_owned_continue(struct ssx3_native_gameplay_state *g,const void *caller,int *retained,struct ssx3_sound_cancel_outcome *out)
{
 if(!out||!retained)return EINVAL;*retained=0;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!caller)return EINVAL;
 if(g->course_restart.owner!=caller)return EBUSY;
 struct ssx3_sound_cancel_outcome saved=g->course_restart.retirement;g->course_restart.pending=0;
 int e=course_restart_finish_sound(g);
 if(g->course_restart.owner==caller){*retained=1;*out=g->course_restart.retirement;out->pending=g->course_restart.pending&&!out->operation_error&&!out->cleanup_error;}
 else if(!e){*out=saved;out->completed=1;}
 if(e&&*retained&&!out->pending&&!out->operation_error&&!out->cleanup_error){out->operation_error=e;g->course_restart.retirement.operation_error=e;}
 if(e&&*retained&&!out->pending&&!g->course_restart.error)g->course_restart.error=out->operation_error?out->operation_error:out->cleanup_error?out->cleanup_error:e;return e;
}

static int course_restart_script_acquire(struct ssx3_native_gameplay_state *g)
{
 if(g->course_restart.script)return 0;struct ssx3_native_game_process_context *p=g->process;
 int e=pthread_mutex_lock(&p->script_lock);if(e)return e;struct ssx3_native_script_runtime *r=p->script_runtime;
 if(p->script_retiring)e=EBUSY;else if(!r||r!=g->script_channels||r->channel_owner!=g||!r->course.channels_constructed)e=ENODATA;
 else if(r->phase_borrowers==UINT32_MAX)e=EOVERFLOW;else {++r->phase_borrowers;g->course_restart.script=r;}
 int unlock=pthread_mutex_unlock(&p->script_lock);return e?e:unlock;
}
static int course_restart_script_release_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 *out=(struct ssx3_sound_cancel_outcome){0};
 struct ssx3_native_script_runtime *r=g->course_restart.script;if(!r){out->completed=1;return 0;}struct ssx3_native_game_process_context *p=g->process;
 int e=pthread_mutex_lock(&p->script_lock);if(e){out->cleanup_error=e;return e;}
 if(p->script_runtime!=r||!r->phase_borrowers)e=EINVAL;else {--r->phase_borrowers;g->course_restart.script=NULL;out->completed=1;}
 int unlock=pthread_mutex_unlock(&p->script_lock);out->cleanup_error=unlock;return e?e:unlock;
}
static int course_restart_script_release(struct ssx3_native_gameplay_state *g)
{struct ssx3_sound_cancel_outcome out={0};return course_restart_script_release_continue(g,&out);}
static int course_restart_wscript_continue(struct ssx3_native_gameplay_state *g,unsigned kind,int *completed)
{
 struct ssx3_sound_cancel_outcome child={0};int retained=0;
 int e=ssx3_wscript_course_initialize_owned_continue(g->actor_registry->script_loan,g->process,&g->course_restart,kind,&retained,&child);
 g->course_restart.script_reset_owned=retained;*completed=child.completed;
 if(child.operation_error&&!g->course_restart.retirement.operation_error)g->course_restart.retirement.operation_error=child.operation_error;
 if(child.cleanup_error&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=child.cleanup_error;
 g->course_restart.pending=child.pending&&!g->course_restart.retirement.operation_error&&!g->course_restart.retirement.cleanup_error;
 int error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;
 if(error&&!g->course_restart.pending&&!g->course_restart.error)g->course_restart.error=error;
 return error?error:child.completed?0:EBUSY;
}
static int course_restart_body(struct ssx3_native_gameplay_state *g)
{
 if(g&&ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(!g||!g->process||!g->process->frontend||!g->process->frontend->services||!g->players||
    !g->actor_registry||!g->actor_registry->script_loan)return ENODATA;
 struct ssx3_wscript_process *script=g->actor_registry->script_loan;int e=0;
 if(g->course_restart.error)return g->course_restart.error;g->course_restart.pending=0;
 if(!g->course_restart.stage){if(script->course_reset_stage||g->process->avalanche.clear_active||g->process->avalanche.install)return EBUSY;
  int retained=0;struct ssx3_sound_cancel_outcome child={0};
  e=ssx3_native_gameplay_course_input_restart_owned_continue(g,&g->course_restart,&retained,&child);g->course_restart.input_owned=(unsigned)retained;
  if(child.operation_error&&!g->course_restart.retirement.operation_error)g->course_restart.retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){g->course_restart.pending=child.pending&&!g->course_restart.retirement.operation_error&&!g->course_restart.retirement.cleanup_error;return e?e:EBUSY;}
  if(e||child.operation_error||child.cleanup_error)return e?e:child.operation_error?child.operation_error:child.cleanup_error;
  g->course_restart.stage=1;}
 if(g->course_restart.stage==1){int done=0;e=course_restart_wscript_continue(g,1,&done);if(done)g->course_restart.stage=2;if(e)return e;if(!done)return EBUSY;}
 if(g->course_restart.stage==2){struct ssx3_game_effect_buckets *b=&g->process->effect_buckets;
  if(!g->actor_registry||b->actor_owner[1]!=&g->actor_registry->actors)return ENODATA;
  struct ssx3_grid_actor_bucket *bucket=&g->actor_registry->actors.buckets[1];
  if(!g->course_restart.merge_owned&&(bucket->merge_owner||bucket->merge_active||bucket->retiring))return EBUSY;
  if(b->merge_active||b->retiring)return EBUSY;
  struct ssx3_sound_cancel_outcome child={0};e=ssx3_grid_actor_process_flush_outcome(&g->actor_registry->actors,1,&g->course_restart,&child);
  if(bucket->merge_owner==&g->course_restart)g->course_restart.merge_owned=1;if(child.completed)g->course_restart.merge_owned=0;
  if(child.operation_error&&!g->course_restart.retirement.operation_error)g->course_restart.retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){g->course_restart.pending=child.pending&&!g->course_restart.retirement.operation_error&&!g->course_restart.retirement.cleanup_error;return e?e:EBUSY;}
  g->course_restart.stage=3;if(e||child.operation_error||child.cleanup_error){g->course_restart.error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;return g->course_restart.error;}}
 while(g->course_restart.stage==3||g->course_restart.stage==4){unsigned index=g->course_restart.stage==3?1:8;
  struct ssx3_game_effect_buckets *b=&g->process->effect_buckets;if(!g->actor_registry||b->actor_owner[index]!=&g->actor_registry->actors)return ENODATA;
  if(b->retiring||b->merge_active||b->merging)return EBUSY;
  struct ssx3_sound_cancel_outcome child={0};int retained=0;
  e=ssx3_grid_actor_process_retire_all_owned_continue(&g->actor_registry->actors,index,&g->course_restart,&retained,&child);
  g->course_restart.clear_owned=retained?index:0;
  if(child.operation_error&&!g->course_restart.retirement.operation_error)g->course_restart.retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=child.cleanup_error;
  if(child.operation_error&&!b->retire_operation_error)b->retire_operation_error=child.operation_error;
  if(child.cleanup_error&&!b->retire_cleanup_error)b->retire_cleanup_error=child.cleanup_error;
  if(!child.completed){g->course_restart.pending=child.pending&&!g->course_restart.retirement.operation_error&&!g->course_restart.retirement.cleanup_error;return e?e:EBUSY;}
  if(!b->first_error)b->first_error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;
  ++g->course_restart.stage;if(e||child.operation_error||child.cleanup_error){g->course_restart.error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;return g->course_restart.error;}}
 if(g->course_restart.stage==5){
  if(g->schedule.active||g->schedule.starting||g->schedule.aborting){
   if(!g->schedule.aborting&&g->actor_registry->actors.physics_owner==&g->schedule){
    if(g->schedule.running||g->schedule.stage||g->schedule.legacy)return EBUSY;
    int done=0;e=ssx3_grid_actor_physics_end(&g->actor_registry->actors,&g->schedule,&done);
    if(e||!done)return e?e:EPROTO;
   }
   struct ssx3_sound_cancel_outcome child={0};e=ssx3_gameplay_schedule_abort_continue(g,&child);
   if(child.operation_error&&!g->course_restart.retirement.operation_error)g->course_restart.retirement.operation_error=child.operation_error;
   if(child.cleanup_error&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=child.cleanup_error;
   if(!child.completed){g->course_restart.pending=child.pending&&!child.operation_error&&!child.cleanup_error;return e?e:EBUSY;}
   if(e||child.operation_error||child.cleanup_error)return child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;
  }
  ssx3_gameplay_presentation_reset(&g->schedule);
  ssx3_player_manager_set_state(g->players,3);g->course_restart.stage=6;
 }
 if(g->course_restart.stage==6){int retained=0;struct ssx3_sound_cancel_outcome child={0};
  e=ssx3_avalanche_clear_definitions_owned_continue(&g->process->avalanche,&g->course_restart,&retained,&child);g->course_restart.avalanche_owned=retained;
  if(child.operation_error&&!g->course_restart.retirement.operation_error)g->course_restart.retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){g->course_restart.pending=child.pending&&!g->course_restart.retirement.operation_error&&!g->course_restart.retirement.cleanup_error;return e?e:EBUSY;}
  g->course_restart.stage=7;if(e||child.operation_error||child.cleanup_error){g->course_restart.error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;return g->course_restart.error;}}
 if(g->course_restart.stage==7){if(!g->views||g->views->active_count>2||g->views->active_count>g->views->camera_count)return ENODATA;
  g->course_restart.tick=ssx3_player_manager_tick(g->players);g->course_restart.view=0;g->course_restart.stage=8;}
 if(g->course_restart.stage==8){while(g->course_restart.view<g->views->active_count){
  struct ssx3_game_view *view=g->views->owned_views[g->course_restart.view];if(!view)return ENODATA;
  e=ssx3_game_view_reset_active(view,g->course_restart.tick,&g->course_restart.view_stage);
  if(e){g->course_restart.error=e;return e;}g->course_restart.view_stage=0;++g->course_restart.view;}
  g->course_restart.stage=9;}
 if(g->course_restart.stage==9){if(!g->world)return ENODATA;e=ssx3_native_grid_actor_activate_objects(&g->world->parent.grid);if(e)return e;g->course_restart.stage=10;}
 if(g->course_restart.stage==10){if(!g->replay)return ENODATA;e=ssx3_native_replay_reset_recording(g->replay,g->players->human_count);if(e)return e;g->course_restart.view=0;g->course_restart.stage=11;}
 if(g->course_restart.stage==11){e=course_restart_script_acquire(g);if(e)return e;while(g->course_restart.view<2){
  struct ssx3_sound_cancel_outcome child={0};int retained=0;e=ssx3_script_course_cancel_channel_owned_continue(g->course_restart.script,g->course_restart.view,&g->course_restart,&retained,&child);
  if(retained)g->course_restart.script_touched|=1u<<g->course_restart.view;else g->course_restart.script_touched&=~(1u<<g->course_restart.view);
  if(child.operation_error&&!g->course_restart.retirement.operation_error)g->course_restart.retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){g->course_restart.pending=child.pending&&!g->course_restart.retirement.operation_error&&!g->course_restart.retirement.cleanup_error;return e?e:EBUSY;}
  ++g->course_restart.view;if(e||child.operation_error||child.cleanup_error){g->course_restart.error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;return g->course_restart.error;}}
  g->course_restart.view=0;g->course_restart.stage=12;}
 if(g->course_restart.stage==12){while(g->course_restart.view<2){struct ssx3_sound_cancel_outcome child={0};
  int retained=0;e=ssx3_script_course_reset_gameplay_channel_owned_continue(g->course_restart.script,g->course_restart.view+2,&g->course_restart,&retained,&child);
  if(retained)g->course_restart.script_touched|=1u<<(g->course_restart.view+2);else g->course_restart.script_touched&=~(1u<<(g->course_restart.view+2));
  if(child.operation_error&&!g->course_restart.retirement.operation_error)g->course_restart.retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){g->course_restart.pending=child.pending&&!g->course_restart.retirement.operation_error&&!g->course_restart.retirement.cleanup_error;return e?e:EBUSY;}
  ++g->course_restart.view;if(e||child.operation_error||child.cleanup_error){g->course_restart.error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;return g->course_restart.error;}}
  e=course_restart_script_release(g);if(e)return e;g->course_restart.view=0;g->course_restart.stage=13;}
 if(g->course_restart.stage==13){e=ssx3_player_course_trigger_restart(&g->process->player.course_triggers,&g->course_restart.trigger_stage,&g->course_restart.trigger_index);if(e)return e;
  g->course_restart.view=0;g->course_restart.view_stage=0;g->course_restart.stage=14;}
 if(g->course_restart.stage==14){while(g->course_restart.view<g->views->camera_count){struct ssx3_game_view *v=g->views->owned_views[g->course_restart.view];
  if(!v||!v->controller)return ENODATA;
  if(!g->course_restart.view_stage){struct ssx3_game_view_chase_controller *controller=v->controller;
   int available=controller->algorithms&&!controller->pending_algorithm&&!controller->algorithms->retiring&&!controller->replay_busy;
   e=ssx3_game_view_controller_restart(controller,g->course_restart.tick);
   if(e){if(available&&(controller->pending_algorithm||(controller->algorithms&&controller->algorithms->retiring)))g->course_restart.view_selection_owned=1;g->course_restart.error=e;return e;}g->course_restart.view_stage=1;}
  if(g->course_restart.view_stage==1){e=ssx3_game_view_controller_reset(v->controller,g->course_restart.tick);if(e){g->course_restart.error=e;return e;}g->course_restart.view_stage=2;}
  v->field_44c=0;if(!g->course_restart.view)v->flag_481=1;g->course_restart.view_stage=0;++g->course_restart.view;}
  g->course_restart.stage=15;}
 if(g->course_restart.stage==15){if(!g->crowd2d)return ENODATA;e=ssx3_grid_crowd2d_restart(g->crowd2d);if(e)return e;g->course_restart.stage=16;}
 if(g->course_restart.stage==16){if(!g->crowd3d)return ENODATA;e=ssx3_grid_crowd3d_restart(g->crowd3d);if(e)return e;g->course_restart.stage=17;}
 if(g->course_restart.stage==17){if(!g->effect_groups)return ENODATA;e=ssx3_grid_effect_groups_restart(g->effect_groups);if(e)return e;g->course_restart.stage=18;}
 if(g->course_restart.stage==18){if(!g->ui)return ENODATA;struct ssx3_ui_context *h=ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud"));
  if(h){int32_t result=0,native=0;if(!h->ops||!h->ops->context_event)return ENOTSUP;if(!h->ops->context_event(h,7,0,&result,&native))return native?native:EIO;}
  g->course_restart.stage=19;}
 if(g->course_restart.stage==19){int done=0;e=course_restart_wscript_continue(g,2,&done);if(done)g->course_restart.stage=20;if(e)return e;if(!done)return EBUSY;}
 if(g->course_restart.stage==20){e=ssx3_native_gameplay_course_input_reset(g);if(e)return e;g->course_restart.stage=21;}
 if(g->course_restart.stage==21){int present=0;e=ssx3_game_services_kind_access(g->process->frontend->services,0,&present);if(e)return e;if(!present)return ENODATA;g->course_restart.stage=22;}
 if(g->course_restart.stage==22){if(g->process->game_mode.selection.category==4&&g->players->human_count==1){e=ssx3_wscript_course_enter_challenges_owned(script,g,&g->course_restart);if(e)return e;}g->course_restart.stage=23;}
 if(g->course_restart.stage==23){e=ssx3_wscript_course_restart_programs_owned(script,&g->course_restart);if(e)return e;g->course_restart.stage=24;}
 if(g->course_restart.stage==24){e=ssx3_wscript_course_finish_exit_owned(script,&g->course_restart);if(e)return e;g->course_restart.script_reset_owned=0;g->course_restart.stage=25;}
 if(g->course_restart.stage==25){struct ssx3_native_game_audio *a=g->process->frontend->audio;
  if(!a||!a->owner||!a->owner->process||!a->owner->inherited.clock.actor)return ENODATA;struct ssx3_native_sound_context *sound=a->owner;
  e=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(e)return e;
  if(sound->process->published!=sound||sound->process->retiring||sound->process->closing)e=EBUSY;
  else if(sound->process->module_borrowers==UINT_MAX)e=EOVERFLOW;else{++sound->process->module_borrowers;g->course_restart.sound=sound;g->course_restart.stage=26;}
  int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(unlock&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=unlock;if(e||unlock)return e?e:unlock;}
 if(g->course_restart.stage==26){int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_native_sound_context_start_gameplay_owned_continue(g->course_restart.sound,g->players,&g->course_restart,&retained,&child);g->course_restart.sound_owned=retained;
  if(child.operation_error&&!g->course_restart.retirement.operation_error)g->course_restart.retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){g->course_restart.pending=child.pending&&!g->course_restart.retirement.operation_error&&!g->course_restart.retirement.cleanup_error;return e?e:EBUSY;}
  g->course_restart.stage=27;if(e||child.operation_error||child.cleanup_error){g->course_restart.error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;return g->course_restart.error;}}
 if(g->course_restart.stage==27){int event=g->process->game_mode.selection.event,category=g->process->game_mode.selection.category;
  if(((event>=8&&event<=13)||category==2||category==3)&&category!=4){int32_t next=0,previous=0;
   e=ssx3_game_mode_round_phases(&g->process->game_mode,&next,&previous);if(e)return e;
   if(next<=g->course_restart.sound->startgate_previous_mode){int found=0;e=ssx3_sound_player_queue_contains(g->course_restart.sound,0,0,&found);if(e)return e;
    if(!found){if(g->course_restart.sound->player_queue_evict.active)return EBUSY;
     e=ssx3_sound_player_queue_add(g->course_restart.sound,0,0,-1,0,0);if(g->course_restart.sound->player_queue_evict.active)g->course_restart.queue_owned=1;if(e){g->course_restart.error=e;return e;}}}}g->course_restart.stage=28;}
 if(g->course_restart.stage==28){struct ssx3_native_sound_context *sound=g->course_restart.sound;e=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(e)return e;
  if(!sound->process||!sound->process->module_borrowers)e=EINVAL;else{--sound->process->module_borrowers;g->course_restart.sound=NULL;g->course_restart.stage=29;}
  int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(unlock&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=unlock;if(e||unlock)return e?e:unlock;}
 return 0;
}
int ssx3_gameplay_course_restart_owned_continue(struct ssx3_native_gameplay_state *g,const void *caller,int *retained,struct ssx3_sound_cancel_outcome *out)
{
 if(!out||!retained)return EINVAL;*retained=0;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!caller)return EINVAL;
 if(g->course_restart.owner&&g->course_restart.owner!=caller)return EBUSY;
 if(g->course_restart.stage&&!g->course_restart.owner)return EBUSY;
 if(g->course_restart.owner==caller&&(g->course_restart.stage||g->course_restart.input_owned))*retained=1;
 if(g->course_restart.running){*out=g->course_restart.retirement;out->pending=out->completed=0;return EBUSY;}
 g->course_restart.owner=caller;g->course_restart.pending=0;g->course_restart.running=1;int e=course_restart_body(g);g->course_restart.running=0;
 if(!g->course_restart.stage&&!g->course_restart.input_owned){*out=g->course_restart.retirement;memset(&g->course_restart,0,sizeof g->course_restart);return e;}
 *retained=1;*out=g->course_restart.retirement;
 out->pending=g->course_restart.pending&&!out->operation_error&&!out->cleanup_error;
 out->completed=g->course_restart.stage>=29&&!g->course_restart.error;
 if(e&&!out->pending&&!out->operation_error&&!out->cleanup_error){out->operation_error=e;g->course_restart.retirement.operation_error=e;}
 if(e&&!out->pending&&!g->course_restart.error)g->course_restart.error=out->operation_error?out->operation_error:out->cleanup_error?out->cleanup_error:e;
 return e;
}
int ssx3_gameplay_course_restart(struct ssx3_native_gameplay_state *g)
{int retained=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_course_restart_owned_continue(g,g,&retained,&out);return out.completed&&out.operation_error?out.operation_error:e;}
int ssx3_gameplay_course_restart_ack_owned(struct ssx3_native_gameplay_state *g,const void *caller)
{if(!g||!caller)return EINVAL;if(g->course_restart.running||g->course_restart.owner!=caller||g->course_restart.stage!=29||g->course_restart.error||g->course_restart.sound||g->course_restart.script||g->course_restart.script_reset_owned||g->course_restart.merge_owned||g->course_restart.clear_owned||g->course_restart.avalanche_owned||g->course_restart.sound_owned||g->course_restart.input_owned)return EBUSY;memset(&g->course_restart,0,sizeof g->course_restart);return 0;}
static int course_restart_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!g->process)return EINVAL;
 struct ssx3_runtime_cancel *c=&g->cancellations.restart;
 int operation_error=g->course_restart.retirement.operation_error;
 if(!operation_error&&!g->course_restart.retirement.cleanup_error)operation_error=g->course_restart.error;
 ssx3_runtime_cancel_begin(c,operation_error);
 ssx3_runtime_cancel_join(c,&g->course_restart.retirement);

 if(c->cursor==0&&g->course_restart.stage==5&&g->schedule.aborting){
  struct ssx3_sound_cancel_outcome child={0};
  int e=ssx3_gameplay_schedule_abort_continue(g,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);
 }
 if(c->cursor==0&&g->course_restart.input_owned){struct ssx3_sound_cancel_outcome child={0};
  int e=ssx3_native_gameplay_course_input_abort_owned_continue(g,&g->course_restart,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);g->course_restart.input_owned=0;}

 struct ssx3_wscript_process *script=g->actor_registry?g->actor_registry->script_loan:NULL;
 if(!script&&g->course_restart.stage)return ssx3_runtime_cancel_pending(c,out,ENODATA);
 if(c->cursor==0&&g->course_restart.merge_owned){if(!g->actor_registry)return ssx3_runtime_cancel_pending(c,out,ENODATA);
  struct ssx3_grid_actor_bucket *bucket=&g->actor_registry->actors.buckets[1];
  if(bucket->merge_owner==&g->course_restart){struct ssx3_sound_cancel_outcome child={0};
   int error=ssx3_grid_actor_process_flush_outcome(&g->actor_registry->actors,1,&g->course_restart,&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,error,&child);}
  g->course_restart.merge_owned=0;
 }
 if(c->cursor==0&&g->course_restart.clear_owned){struct ssx3_sound_cancel_outcome child={0};int retained=0;
  if(!g->actor_registry)return ssx3_runtime_cancel_pending(c,out,ENODATA);
  struct ssx3_grid_actor_bucket *bucket=&g->actor_registry->actors.buckets[g->course_restart.clear_owned];
  if(bucket->retirement_owner==&g->course_restart){int error=ssx3_grid_actor_process_retire_all_owned_continue(&g->actor_registry->actors,g->course_restart.clear_owned,&g->course_restart,&retained,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,error,&child);}
  g->course_restart.clear_owned=0;
 }
 if(c->cursor==0&&g->course_restart.avalanche_owned){struct ssx3_sound_cancel_outcome child={0};
  int error=ssx3_avalanche_clear_definitions_join_owned_continue(&g->process->avalanche,&g->course_restart,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,error,&child);g->course_restart.avalanche_owned=0;
 }
 if(c->cursor==0){if(g->course_restart.stage==14&&g->course_restart.view_selection_owned){
   if(!g->views||g->course_restart.view>=g->views->camera_count)return ssx3_runtime_cancel_pending(c,out,EINVAL);
   struct ssx3_game_view *view=g->views->owned_views[g->course_restart.view];if(!view||!view->controller)return ssx3_runtime_cancel_pending(c,out,ENODATA);
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_game_view_controller_selection_abort_continue(view->controller,&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);g->course_restart.view_selection_owned=0;
  }c->cursor=1;}
 if(c->cursor==1){if(g->course_restart.script){while(g->course_restart.script_abort_index<4){
   unsigned i=g->course_restart.script_abort_index;if(g->course_restart.script_touched&(1u<<i)){struct ssx3_sound_cancel_outcome child={0};
    int e=i<2?ssx3_script_course_cancel_channel_join_owned_continue(g->course_restart.script,i,&g->course_restart,&child):ssx3_script_course_reset_gameplay_channel_join_owned_continue(g->course_restart.script,i,&g->course_restart,&child);
    ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);g->course_restart.script_touched&=~(1u<<i);}++g->course_restart.script_abort_index;}
   struct ssx3_sound_cancel_outcome release_out={0};int e=course_restart_script_release_continue(g,&release_out);ssx3_runtime_cancel_join(c,&release_out);
  if(!release_out.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&release_out);}
  c->cursor=2;}
 if(c->cursor==2){if(g->course_restart.sound){struct ssx3_native_sound_context *sound=g->course_restart.sound;
   if(g->course_restart.sound_owned)c->index=1;
   if(c->index){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_sound_context_cancel_gameplay_start_owned_continue(sound,&g->course_restart,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);g->course_restart.sound_owned=0;}
  }c->index=0;c->cursor=3;}
 if(c->cursor==3){if(g->course_restart.sound&&g->course_restart.queue_owned){
   {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_player_queue_abort_eviction_continue(g->course_restart.sound,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}
   g->course_restart.queue_owned=0;}c->cursor=4;}
 if(c->cursor==4){if(g->course_restart.sound){struct ssx3_native_sound_context *sound=g->course_restart.sound;
   int consumed=0,e=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(e){ssx3_runtime_cancel_cleanup(c,e);return ssx3_runtime_cancel_pending(c,out,e);}
   if(!sound->process||!sound->process->module_borrowers)e=EINVAL;
   else{--sound->process->module_borrowers;g->course_restart.sound=NULL;consumed=1;}
   int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);ssx3_runtime_cancel_cleanup(c,unlock);
   if(!consumed)return ssx3_runtime_cancel_pending(c,out,e?e:unlock);
  }c->cursor=5;}
 if(c->cursor==5){if(g->course_restart.script_reset_owned){if(!script)return ssx3_runtime_cancel_pending(c,out,ENODATA);struct ssx3_sound_cancel_outcome child={0};int e=ssx3_wscript_course_restart_owned_abort_continue(script,g,&g->course_restart,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);g->course_restart.script_reset_owned=0;}c->cursor=6;}
 memset(&g->course_restart,0,sizeof g->course_restart);return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_gameplay_course_restart_abort_owned_continue(struct ssx3_native_gameplay_state *g,const void *caller,struct ssx3_sound_cancel_outcome *out)
{if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!caller)return EINVAL;if(g->course_restart.owner!=caller){out->completed=1;return 0;}if(g->course_restart.running){*out=g->course_restart.retirement;out->pending=out->completed=0;return EBUSY;}return course_restart_abort_continue(g,out);}
int ssx3_gameplay_course_restart_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{return ssx3_gameplay_course_restart_abort_owned_continue(g,g,out);}
int ssx3_gameplay_course_restart_abort(struct ssx3_native_gameplay_state *g)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_course_restart_abort_continue(g,&out);return out.operation_error?out.operation_error:e;}

static int course_restart_finish_sound(struct ssx3_native_gameplay_state *g)
{
 if(g&&ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(!g||!g->process||!g->process->frontend||!g->players||g->course_restart.stage<29)return EINVAL;if(g->course_restart.error)return g->course_restart.error;int e=0;
 if(g->course_restart.stage==29){struct ssx3_native_game_audio *a=g->process->frontend->audio;
  if(!a||!a->owner||!a->owner->process||!a->owner->inherited.clock.actor)return ENODATA;struct ssx3_native_sound_context *sound=a->owner;
  e=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(e)return e;
  if(sound->process->published!=sound||sound->process->retiring||sound->process->closing)e=EBUSY;
  else if(sound->process->module_borrowers==UINT_MAX)e=EOVERFLOW;else{++sound->process->module_borrowers;g->course_restart.sound=sound;g->course_restart.stage=30;}
  int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(unlock&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=unlock;if(e||unlock)return e?e:unlock;}
 if(g->course_restart.stage==30){int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_native_sound_context_start_gameplay_owned_continue(g->course_restart.sound,g->players,&g->course_restart,&retained,&child);g->course_restart.sound_owned=retained;
  if(child.operation_error&&!g->course_restart.retirement.operation_error)g->course_restart.retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){g->course_restart.pending=child.pending&&!g->course_restart.retirement.operation_error&&!g->course_restart.retirement.cleanup_error;return e?e:EBUSY;}
  g->course_restart.stage=31;if(e||child.operation_error||child.cleanup_error){g->course_restart.error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;return g->course_restart.error;}}
 if(g->course_restart.stage==31){if(g->process->game_mode.selection.category!=4){int found=0;
  e=ssx3_sound_player_queue_contains(g->course_restart.sound,0,0,&found);if(e)return e;
  if(!found){if(g->course_restart.sound->player_queue_evict.active)return EBUSY;
   e=ssx3_sound_player_queue_add(g->course_restart.sound,0,0,-1,0,0);if(g->course_restart.sound->player_queue_evict.active)g->course_restart.queue_owned=1;if(e){g->course_restart.error=e;return e;}}}
  g->course_restart.stage=32;}
 if(g->course_restart.stage==32){struct ssx3_native_sound_context *sound=g->course_restart.sound;e=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(e)return e;
  if(!sound->process||!sound->process->module_borrowers)e=EINVAL;else{--sound->process->module_borrowers;g->course_restart.sound=NULL;g->course_restart.stage=33;}
  int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(unlock&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=unlock;if(e||unlock)return e?e:unlock;}
 if(g->course_restart.stage!=33)return EINVAL;memset(&g->course_restart,0,sizeof g->course_restart);return 0;
}
