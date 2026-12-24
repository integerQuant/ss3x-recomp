#include "services/errors/diagnostics.h"
#include "platform/common/time.h"
#include "gameplay/session/simulation_frame.h"
#include "gameplay/states/state_transition.h"
#include "gameplay/session/owner.h"
#include "replay/replay_restore.h"
#include "gameplay/world/world.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "gameplay/course/course_input.h"
#include "gameplay/course/course.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/game/game_music.h"
#include "audio/movie/owner.h"
#include "audio/process/sound_process.h"
#include "audio/gameplay/sound_startgate.h"
#include "audio/music/voice.h"
#include "player/manager/frame.h"
#include "player/manager/manager.h"
#include "replay/replay_owner.h"
#include "replay/replay_timeline.h"
#include "scripts/runtime/script_course.h"
#include "scripts/runtime/script_runtime.h"
#include "scripts/world/process.h"
#include "services/game/game_services.h"
#include "grid/actors/actor_process.h"
#include "grid/objects/basic_owner.h"
#include "platform/common/frame_profile.h"
#include "rendering/scene/grid_crowd2d.h"
#include "rendering/scene/grid_crowd3d.h"
#include "rendering/scene/grid_effect_groups.h"
#include "grid/resources/property.h"
#include "gameplay/views/layout.h"
#include "gameplay/views/view.h"
#include "gameplay/views/controller.h"
#include "services/process/process_callbacks.h"
#include <stdio.h>
#include <errno.h>
#include <limits.h>
#include <stdatomic.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

int ssx3_gameplay_cancellation_busy(const struct ssx3_native_gameplay_state *g)
{
 if(!g)return 0;const struct ssx3_gameplay_cancellations *c=&g->cancellations;
 return c->simulation.active||c->two.active||c->three.active||c->three_update.active||c->five.active||c->restart.active||
  c->thirteen.active||c->fourteen.active||c->fifteen.active||c->sixteen.active||c->one.active||c->entry.active||
  c->pause_transition.active||c->transport.active||c->phase.active;
}
static int simulation_state_five_pending(struct ssx3_native_gameplay_state *g)
{
 if(g->state_seven.select_stage==6&&g->state_seven.script_pending&&!g->state_seven.script_error&&!g->state_seven.script_cleanup_error)return 1;
 if(g->state_five.error||g->state_five.cleanup_error)return 0;
 if(g->state_five.script_cancel_owned&&g->state_five.script_cancel_pending)return 1;
 if(g->state_five.script_play_pending)return 1;
 if(g->state_five.view_stage==2&&g->views&&g->state_five.exit_index<g->views->camera_count){
  struct ssx3_game_view_chase_controller *v=g->views->controllers[g->state_five.exit_index];
  if(v&&v->algorithms&&v->algorithms->retiring)return 1;}
 if(g->state_twelve.select_stage==4&&g->state_twelve.entry_stage&&g->state_twelve.sound&&
    g->state_twelve.sound->chartune.music_owned&&g->state_twelve.sound->chartune.music_pending&&!g->state_twelve.sound->chartune.error&&!g->state_twelve.sound->chartune.cleanup.cleanup_error)return 1;
 return 0;
}
static int simulation_startgate_pending(struct ssx3_native_gameplay_state *g)
{
 return g->state_three_update.stage==4&&!g->state_three_update.error&&!g->state_three_update.cleanup_error&&
  g->state_three_update.startgate_owned&&g->state_three_update.startgate_pending;
}
static int simulation_script_acquire(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_native_game_process_context *p=g->process;int e=pthread_mutex_lock(&p->script_lock);if(e)return e;
 struct ssx3_native_script_runtime *r=p->script_runtime;
 if(p->script_retiring)e=EBUSY;else if(!r||r!=g->script_channels)e=ENODATA;
 else if(r->phase_borrowers==UINT_MAX)e=EOVERFLOW;
 else {++r->phase_borrowers;g->simulation_frame.script=r;}
 int unlock=pthread_mutex_unlock(&p->script_lock);return e?e:unlock;
}
static int simulation_script_release_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 *out=(struct ssx3_sound_cancel_outcome){0};
 struct ssx3_native_script_runtime *r=g->simulation_frame.script;if(!r){out->completed=1;return 0;}
 struct ssx3_native_game_process_context *p=g->process;int e=pthread_mutex_lock(&p->script_lock);if(e){out->cleanup_error=e;return e;}
 if(p->script_runtime!=r||!r->phase_borrowers)e=EINVAL;else {--r->phase_borrowers;g->simulation_frame.script=NULL;out->completed=1;}
 int unlock=pthread_mutex_unlock(&p->script_lock);out->cleanup_error=e?e:unlock;return e?e:unlock;
}
static int simulation_script_release(struct ssx3_native_gameplay_state *g)
{struct ssx3_sound_cancel_outcome out={0};return simulation_script_release_continue(g,&out);}
static int simulation_sound_acquire(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_native_game_audio *audio=g->process->frontend->audio;
 struct ssx3_native_sound_context *sound=audio?audio->owner:NULL;
 if(!sound||!sound->process||!sound->inherited.clock.actor)return ENODATA;
 int e=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(e)return e;
 if(sound->process->published!=sound||sound->process->retiring||sound->process->closing||sound->source_stopped)e=EBUSY;
 else if(sound->process->module_borrowers==UINT_MAX)e=EOVERFLOW;
 else {++sound->process->module_borrowers;g->simulation_frame.sound=sound;}
 int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);return e?e:unlock;
}
static int simulation_sound_release_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 *out=(struct ssx3_sound_cancel_outcome){0};
 struct ssx3_native_sound_context *sound=g->simulation_frame.sound;if(!sound){out->completed=1;return 0;}
 int e=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(e){out->cleanup_error=e;return e;}
 if(!sound->process||!sound->process->module_borrowers)e=EINVAL;
 else {--sound->process->module_borrowers;g->simulation_frame.sound=NULL;out->completed=1;}
 int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);out->cleanup_error=e?e:unlock;return e?e:unlock;
}
static int simulation_sound_release(struct ssx3_native_gameplay_state *g)
{struct ssx3_sound_cancel_outcome out={0};return simulation_sound_release_continue(g,&out);}
static const char *simulation_owner(unsigned stage)
{
 switch(stage){
 case 0:return "admission";case 1:return "input_gate";case 2:return "state_scheduler";
 case 3:return "state_bucket_merge";case 4:return "Replay";case 25:return "Script_gate";case 27:return "Script";
 case 5:return "simulation_gate";case 6:return "input_consume";case 7:return "course_input";
 case 8:return "effects_1";case 9:case 11:return "effects_5";case 10:return "effects_6";
 case 12:return "spatial_effects";case 13:return "PlayerManager";case 14:return "effects_2";
 case 15:case 20:return "effects_3";case 16:return "WScript";case 17:return "Crowd2D";
 case 18:return "Crowd3D";case 19:return "effect_groups";case 21:return "effects_4";
 case 22:return "cameras";case 23:return "world_audio_and_loans";case 24:return "frame_counter";
 case 26:return "camera_gate";default:return "invalid_stage";
 }
}
static int simulation_error(struct ssx3_native_gameplay_state *g,int e)
{
 if(!g->simulation_frame.error){
  g->simulation_frame.error=e?e:EIO;
  if(g->state_service.current_present&&g->state_service.current==14){
   const struct ssx3_script_transition_operation *op=&g->state_fourteen.transition;
   fprintf(stderr,"TRANSPORT_FAILURE error=%d argument=%d target=%d phase=%u entry=%u update=%u select=%u ready=%d stack=%d queue=%u transition=%u pending=%u operation_error=%d cleanup_error=%d preload_owned=%d preload_started=%d\n",
    g->simulation_frame.error,g->state_fourteen.argument,g->state_fourteen.target,g->state_fourteen.phase,
    g->state_fourteen.stage,g->state_fourteen.update_stage,g->state_fourteen.select_stage,g->state_fourteen.ready,
    g->state_fourteen.stack_owned,g->state_fourteen.queue.stage,op->stage,op->pending,op->error,op->cleanup_error,
    g->state_fourteen.preload_owned,g->state_fourteen.preload_started);
   if(g->course){
    const struct ssx3_course_requests *r=&g->course->requests;
    fprintf(stderr,"TRANSPORT_COURSE loading=%u caller=%d active_pass=%d budget_pending=%d release_pending=%d completion_stage=%d select_phase=%d selected_course=%d index=%d\n",
     (unsigned)g->course->loading_phase,r->transition_caller_active,r->active_pass,r->budget_pending,
     r->release_pending,r->completion_stage,r->select_phase,r->select_course,r->select_index);
   }
  }
  fprintf(stderr,"native gameplay simulation failed: owner=%s error=%d stage=%u view=%u state=%d pending=%d replay=%d flags=%u player_stage=%u player_index=%u\n",
   simulation_owner(g->simulation_frame.stage),g->simulation_frame.error,g->simulation_frame.stage,g->simulation_frame.view,
   g->state_service.current,g->state_service.pending,g->replay?g->replay->state:-1,g->process->camera.frame_flags,
   g->players?g->players->frame.stage:0,g->players?g->players->frame.index:0);
 }
 return g->simulation_frame.error;
}
static int simulation_script(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 int e=ssx3_game_services_player_state_borrow_marshaled(g->process->frontend->services,&characters,&data);if(e)return e;
 struct ssx3_native_game_audio *audio=g->process->frontend->audio;
 struct ssx3_script_selection_services services={.players=g->players,.characters=characters,.service_data=data,
  .render=g->world->render,.sound=audio?audio->owner:NULL};
 return ssx3_script_course_frame(g->script_channels,&services);
}
static int simulation_effect(struct ssx3_native_gameplay_state *g,unsigned bucket)
{
 struct ssx3_grid_world *world=&g->world->parent.grid.world;float delta=0.0f;
 int e=ssx3_native_game_process_step(g->process,&delta);if(e)return e;
 struct ssx3_game_effect_frame_context c={.world=world,.scene=world->spatial_owner,
  .rail=&g->process->rail,.render=g->world->render,.process=g->process,.delta=delta};
 if(bucket!=1||!g->simulation_frame.prior_three||g->state_service.current!=4||!ssx3_frame_profile_enabled())
  return ssx3_game_effect_bucket_update(&g->process->effect_buckets,(int32_t)bucket,&c);
 const struct ssx3_grid_actor_process *actors=&g->actor_registry->actors;
 unsigned basic=0,stepped=0;
 for(const struct ssx3_grid_actor *a=actors->buckets[1].active.first;a;a=a->next){
  if(a->kind!=SSX3_GRID_ACTOR_BASIC||!a->basic)continue;
  ++basic;stepped+=a->basic->physics_step_seen!=0;
 }
 e=ssx3_game_effect_bucket_update(&g->process->effect_buckets,1,&c);
 ssx3_frame_profile_log("NATIVE_START_GATE_EFFECTS tick=%u world=%llu basic=%u stepped=%u error=%d\n",
  g->players->tick,(unsigned long long)actors->physics_completed,basic,stepped,e);
 return e;
}
struct simulation_timing_call {uint64_t stages[32];uint64_t start;};
struct simulation_timing_scope {struct simulation_timing_call *call;uint64_t start;unsigned stage;};
static _Thread_local struct simulation_timing_call *simulation_timing_active;
static _Thread_local int simulation_timing_enabled=-1;
static _Thread_local uint64_t simulation_timing_last_report;
static uint64_t simulation_timing_now(void)
{
 struct timespec now;int clock_error=ssx3_host_monotonic(&now);if(clock_error)return 0;
 return (uint64_t)now.tv_sec*UINT64_C(1000000000)+(uint64_t)now.tv_nsec;
}
#if defined(__GNUC__) || defined(__clang__)
static struct simulation_timing_scope simulation_timing_begin(unsigned stage)
{
 struct simulation_timing_scope value={simulation_timing_active,0,stage};
 if(value.call)value.start=simulation_timing_now();return value;
}
static void simulation_timing_end(struct simulation_timing_scope *scope)
{
 if(!scope->call||!scope->start||scope->stage>=32)return;
 uint64_t now=simulation_timing_now();if(now<scope->start)return;
 uint64_t delta=now-scope->start,*sum=&scope->call->stages[scope->stage];
 *sum=UINT64_MAX-*sum<delta?UINT64_MAX:*sum+delta;
}
#define SIMULATION_TIMING(stage) struct simulation_timing_scope timing_scope __attribute__((cleanup(simulation_timing_end)))=simulation_timing_begin(stage)
#else
#define SIMULATION_TIMING(stage)
#endif
static int ssx3_gameplay_simulation_frame_run(struct ssx3_native_gameplay_state *,int *);
int ssx3_gameplay_simulation_frame(struct ssx3_native_gameplay_state *g,int *completed)
{
 if(!completed)return EINVAL;*completed=0;
 struct ssx3_native_actor_operation operation={0};
 int e=ssx3_replay_restore_frame_enter(g,&operation,SSX3_REPLAY_SOURCE_SIMULATION);if(e)return e;
 if(simulation_timing_enabled<0){const char *value=getenv("SSX3_PROFILE_FRAMES");simulation_timing_enabled=value&&!strcmp(value,"1");}
 if(!simulation_timing_enabled){e=ssx3_gameplay_simulation_frame_run(g,completed);int ended=ssx3_replay_restore_frame_leave(g,&operation);return e?e:ended;}
 struct simulation_timing_call timing={0};struct simulation_timing_call *prior=simulation_timing_active;
 uint32_t before=0;unsigned before_known=g->field_a8_ready;
 if(before_known)memcpy(&before,&g->field_a8,4);
 timing.start=simulation_timing_now();simulation_timing_active=&timing;
 e=ssx3_gameplay_simulation_frame_run(g,completed);
 uint32_t after=0;unsigned after_known=g->field_a8_ready,stage=g->simulation_frame.stage;
 if(after_known)memcpy(&after,&g->field_a8,4);
 int ended=ssx3_replay_restore_frame_leave(g,&operation);
 simulation_timing_active=prior;
 if(timing.start){
  uint64_t now=simulation_timing_now(),duration=now>=timing.start?now-timing.start:0;
  int result=e?e:ended;
  unsigned periodic=now&&(!simulation_timing_last_report||(now>=simulation_timing_last_report&&now-simulation_timing_last_report>=UINT64_C(1000000000)));
  if(periodic)simulation_timing_last_report=now;
  if(duration>=UINT64_C(16000000)||periodic||(result&&result!=EBUSY&&result!=EAGAIN)){
   char text[2048];int used=snprintf(text,sizeof text,"NATIVE_SIMULATION_TIMING frame_before=%u frame_after=%u frame_known=%u/%u monotonic_ns=%llu duration_ns=%llu result=%d completed=%d stage=%u stages_ns=",before,after,before_known,after_known,(unsigned long long)now,(unsigned long long)duration,result,*completed,stage);
   for(unsigned i=0;i<32&&used>0&&(size_t)used<sizeof text;i++)if(timing.stages[i]){int n=snprintf(text+(size_t)used,sizeof text-(size_t)used,"%u:%llu,",i,(unsigned long long)timing.stages[i]);if(n<0)break;used+=n;}
   if(used>0){size_t length=(size_t)used<sizeof text-1?(size_t)used:sizeof text-2;text[length++]='\n';(void)fwrite(text,1,length,stderr);}
  }
 }
 return e?e:ended;
}
static int ssx3_gameplay_simulation_frame_run(struct ssx3_native_gameplay_state *g,int *completed)
{
 if(!g||!completed||!g->constructed||!g->process||!g->process->callbacks)return EINVAL;*completed=0;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(!g->process->frontend||!g->process->frontend->services||!g->world||!g->world->render||!g->players||
    !g->replay||!g->views||!g->actor_registry||!g->script_channels||!g->course_input)return ENODATA;
 if(g->process->gameplay!=g||g->views->game!=g||g->views->world!=g->world||g->actor_registry->world!=g->world||
    g->actor_registry->manager!=g->players||!g->actor_registry->script_loan)return EINVAL;
 if(g->module_stop_active||g->module_runtime_unpublished||g->pause_restart_inflight)return EBUSY;
 int restore_admission=ssx3_replay_restore_admit_frame(g);if(restore_admission)return restore_admission;
 if(ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(g->simulation_frame.error)return g->simulation_frame.error;
 if(!g->field_a8_ready)return ENODATA;
 struct ssx3_wscript_process *script=g->actor_registry->script_loan;
 int e=0,ready=0,done=0;uint32_t flags;
 if(!g->simulation_frame.stage){g->simulation_frame.prior_three=g->state_service.current_present&&g->state_service.current==3;g->simulation_frame.stage=1;
  e=simulation_script_acquire(g);if(e)return simulation_error(g,e);
  e=simulation_sound_acquire(g);if(e)return simulation_error(g,e);}
 if(g->simulation_frame.stage==1){SIMULATION_TIMING(1);e=ssx3_gameplay_input_gate_ready(g,&ready);if(e)return simulation_error(g,e);
  g->simulation_frame.stage=ready?2:5;}
 if(g->simulation_frame.stage==2&&g->state_service.current==4&&
    (g->state_service.pending==14||g->state_service.pending==15)&&
    g->schedule.active&&!g->schedule.releasing&&g->players->physics_since_legacy&&
    g->replay&&!g->replay->state&&!g->replay->input_gate_601&&!g->replay->input_gate_602&&
    !(g->process->camera.frame_flags&1u))g->simulation_frame.stage=3;
 if(g->simulation_frame.stage==2){SIMULATION_TIMING(2);
  int pending=0;e=ssx3_gameplay_schedule_before_state(g,&pending);if(e)return pending?e:simulation_error(g,e);
  e=ssx3_gameplay_state_scheduler_frame(g);
  if(e){
   if((e==EBUSY||e==EAGAIN)&&(ssx3_gameplay_state_sixteen_pending(g)||simulation_startgate_pending(g)||simulation_state_five_pending(g)||(g->state_three_update.stage==8&&!g->state_three_update.error&&!g->state_three_update.cleanup_error&&g->state_three_update.music_owned&&g->state_three_update.music_pending)||
   (g->state_service.state_one_source_owner&&g->state_service.state_one_update_pending&&!g->state_service.state_one_update_error)||
   (g->state_service.state_one_stage&&g->state_service.state_one_entry_pending)||
   (g->course_phase.rebuild_pending&&!g->course_phase.retirement_operation_error&&!g->course_phase.retirement_error)||
   (((g->course_phase.state10_entry_stage==7&&g->course_phase.state10_wscript_pending)||g->course_phase.state10_script_play_pending||
     (g->course_phase.state10_entry_stage==17&&g->course_phase.state10_speech_pending))&&!g->course_phase.state10_entry_error)||
   ((g->state_fourteen.select_stage==1||g->state_fifteen.select_stage==1)&&g->state_service.current==2&&g->state_two.active&&
    g->state_two.exit_owner==g&&g->state_two.exit_pending)||
   (g->state_two.active&&!g->state_two.error&&
    ((g->state_two.stage==1&&(g->state_two.script_cancel_owned&2u)&&g->state_two.script_cancel_pending)||
     (g->state_two.stage==100&&g->players->phase_rebuild_owner==&g->state_two&&g->state_two.reset_pending)||
     ((g->state_two.stage==3||g->state_two.stage==5||g->state_two.stage==101)&&g->state_two.reset_owned&&g->state_two.reset_pending)))||
   (!g->state_fourteen.error&&g->state_fourteen.script&&
    ((g->state_fourteen.stage==6&&g->state_fourteen.queue.pending&&!g->state_fourteen.queue.error&&!g->state_fourteen.queue.cleanup_error)||
     (g->state_fourteen.update_stage==4&&g->state_fourteen.transition.pending&&!g->state_fourteen.transition.error&&!g->state_fourteen.transition.cleanup_error)||
     (g->state_fourteen.stage==9&&g->state_fourteen.script->course.channels[1].start_pending)))||
   (!g->state_thirteen.error&&g->state_thirteen.active&&g->state_thirteen.update_stage&&g->state_thirteen.update_pending)||
   (!g->state_thirteen.error&&g->state_thirteen.pending)||
   (!g->state_thirteen.error&&g->state_thirteen.stage==26&&g->state_thirteen.transition.pending&&!g->state_thirteen.transition.error&&!g->state_thirteen.transition.cleanup_error)||
   (((!g->state_fourteen.error&&g->state_fourteen.stage==4)||(!g->state_fifteen.error&&g->state_fifteen.entry_stage==4)||
      (!g->state_thirteen.error&&g->state_thirteen.stage==7))&&!g->course_restart.error&&g->course_restart.pending)))return e;
   static unsigned reports;if(reports++<16)fprintf(stderr,"STATE2_SCHEDULER_FAILURE error=%d current=%d pending=%d pending_arg=%d entry=%u phase=%u/%d course=%d/%u timed=%u mode=%d category=%d session=%d event=%d replay=%d flags=%u two_active=%u two_stage=%u one_stage=%u\n",e,g->state_service.current,g->state_service.pending,g->state_service.pending_argument,g->state_service.entry_incomplete,g->state_service.phase_present,g->state_service.phase_pending,g->course_phase.state,g->course_phase.update_stage,g->schedule.active,g->state_service.state_one_mode,g->process->game_mode.selection.category,g->process->game_mode.selection.session,g->process->game_mode.selection.event,g->replay->state,g->process->camera.frame_flags,g->state_two.active,g->state_two.stage,g->state_service.state_one_update_stage);
   ssx3_diagnostic("scheduler error=%d state=%d pending=%d phase=%d update=%u restart=%d",e,
    g->state_service.current,g->state_service.pending,g->course_phase.state,g->course_phase.update_stage,g->course_restart.error);
   if(g->state_service.current==13||g->state_thirteen.stage){
    ssx3_diagnostic("heat entry=%u phase=%u update=%u ticks=%u pending=%u error=%d child=%d/%d",
     g->state_thirteen.stage,g->state_thirteen.phase,g->state_thirteen.update_stage,g->state_thirteen.ticks,
     g->state_thirteen.update_pending,g->state_thirteen.error,g->state_thirteen.retirement.operation_error,g->state_thirteen.retirement.cleanup_error);
    const struct ssx3_player_manager *m=g->players;
    if(m)ssx3_diagnostic("roster players=%d retire=%u/%u/%d rebuild=%u/%d construct=%u/%u/%d reset=%u/%u/%d",
     m->player_count,m->phase_retire_kind,m->phase_retire_index,m->phase_retire_error,m->phase_rebuild_stage,m->phase_rebuild_error,
     m->phase_construct.kind,m->phase_construct.stage,m->phase_construct.failure,m->course_reset_stage,m->course_reset_index,m->course_reset_error);
   }
   if(g->state_service.current==14||g->state_fourteen.stage)
    ssx3_diagnostic("transport entry=%u phase=%u update=%u target=%d transfer=%u/%d/%d pending=%u",
     g->state_fourteen.stage,g->state_fourteen.phase,g->state_fourteen.update_stage,g->state_fourteen.target,
     g->state_fourteen.transition.stage,g->state_fourteen.transition.error,g->state_fourteen.transition.cleanup_error,g->state_fourteen.transition.pending);
   return simulation_error(g,e);
  }
  g->simulation_frame.stage=3;}
 if(g->simulation_frame.stage==3){SIMULATION_TIMING(3);if(g->simulation_frame.prior_three){e=ssx3_game_effect_bucket_merge(&g->process->effect_buckets,1);if(e)return simulation_error(g,e);}g->simulation_frame.stage=4;}
 if(g->simulation_frame.stage==4){SIMULATION_TIMING(4);if(!(g->process->camera.frame_flags&1u)){e=ssx3_native_replay_frame(g->replay,g);if(e){if((e==EBUSY||e==EAGAIN)&&g->replay->timeline&&(!g->replay->timeline->error||g->replay->timeline->recovering_loop))return e;return simulation_error(g,e);}}g->simulation_frame.stage=25;}
 if(g->simulation_frame.stage==25){SIMULATION_TIMING(25);g->simulation_frame.stage=(!ssx3_native_replay_skip_simulation(g->replay)&&!(g->process->camera.frame_flags&8u))?27:5;}
 if(g->simulation_frame.stage==27){SIMULATION_TIMING(27);e=simulation_script(g);if(e){struct ssx3_script_course *c=&g->script_channels->course;
   if((e==EBUSY||e==EAGAIN)&&c->phase_end_waiting&&!c->frame_error&&!c->phase_end_abort_error&&!c->phase_end_operation_error&&!c->phase_end_cleanup_error)return e;
   return simulation_error(g,c->frame_error?c->frame_error:c->phase_end_operation_error?c->phase_end_operation_error:
    c->phase_end_cleanup_error?c->phase_end_cleanup_error:c->phase_end_abort_error?c->phase_end_abort_error:e);}g->simulation_frame.stage=5;}
 if(g->simulation_frame.stage==5){SIMULATION_TIMING(5);flags=g->process->camera.frame_flags;if((flags&1u)||ssx3_native_replay_skip_simulation(g->replay))g->simulation_frame.stage=11;else g->simulation_frame.stage=6;}
 if(g->simulation_frame.stage==6){SIMULATION_TIMING(6);e=ssx3_gameplay_input_gate_consume(g,&ready);if(e)return simulation_error(g,e);
  if(!ready)g->simulation_frame.stage=11;else g->simulation_frame.stage=7;}
 if(g->simulation_frame.stage==7){SIMULATION_TIMING(7);int blocked=0;e=ssx3_native_gameplay_course_input_frame(g,&blocked);if(e)return simulation_error(g,e);
  g->simulation_frame.stage=blocked?11:8;}
 if(g->simulation_frame.stage==8){SIMULATION_TIMING(8);if(!(g->process->camera.frame_flags&2u)){e=simulation_effect(g,1);if(e)return simulation_error(g,e);}g->simulation_frame.stage=9;}
 if(g->simulation_frame.stage==9){SIMULATION_TIMING(9);e=simulation_effect(g,5);if(e)return simulation_error(g,e);g->simulation_frame.stage=10;}
 if(g->simulation_frame.stage==10){SIMULATION_TIMING(10);e=simulation_effect(g,6);if(e)return simulation_error(g,e);g->simulation_frame.stage=12;}
 if(g->simulation_frame.stage==11){SIMULATION_TIMING(11);e=simulation_effect(g,5);if(e)return simulation_error(g,e);g->simulation_frame.stage=20;}
 if(g->simulation_frame.stage==12){SIMULATION_TIMING(12);if(!(g->process->camera.frame_flags&2u)){e=ssx3_game_effect_bucket_spatial(&g->process->effect_buckets,1);if(e)return simulation_error(g,e);}g->simulation_frame.stage=13;}
 if(g->simulation_frame.stage==13){SIMULATION_TIMING(13);e=(g->schedule.active||g->update_frame.handoff_generation)?ssx3_gameplay_schedule_legacy(g,&done):ssx3_player_manager_frame(g->players,&done);
  if(e){if((e==EBUSY||e==EAGAIN)&&g->players->frame.active&&!g->players->frame.error)return e;return simulation_error(g,e);}
  if(!done)return EBUSY;g->update_frame.physics_allowed=1;g->simulation_frame.stage=14;}
 if(g->simulation_frame.stage==14){SIMULATION_TIMING(14);if(!(g->process->camera.frame_flags&16u)){e=simulation_effect(g,2);if(e)return simulation_error(g,e);}g->simulation_frame.stage=15;}
 if(g->simulation_frame.stage==15){SIMULATION_TIMING(15);if(!(g->process->camera.frame_flags&4u)){e=simulation_effect(g,3);if(e)return simulation_error(g,e);}g->simulation_frame.stage=16;}
 if(g->simulation_frame.stage==16){SIMULATION_TIMING(16);e=ssx3_wscript_process_frame(script,&g->world->parent.grid.world);
  if(e){if((e==EBUSY||e==EAGAIN)&&!script->frame_transition_error&&!script->mission_frame.error&&
    (script->frame_transition_stage||ssx3_native_gameplay_course_input_operation_pending(g)||script->vm_continuation||(script->frame_transition==4&&script->challenge_failure.stage&&!script->challenge_failure.error)))return e;
   ssx3_diagnostic("mission error=%d id=%d transition=%d/%u subject=%d stage=%u replay=%d",e,script->mission_selector,
    script->frame_transition,(unsigned)script->frame_transition_stage,script->frame_transition_subject,(unsigned)script->mission_frame.stage,g->replay->state);
   return simulation_error(g,e);}g->simulation_frame.stage=17;}
 if(g->simulation_frame.stage==17){SIMULATION_TIMING(17);if(!g->crowd2d)return simulation_error(g,ENODATA);e=ssx3_grid_crowd2d_frame(g->crowd2d);if(e)return simulation_error(g,e);g->simulation_frame.stage=18;}
 if(g->simulation_frame.stage==18){SIMULATION_TIMING(18);if(!g->crowd3d)return simulation_error(g,ENODATA);e=ssx3_grid_crowd3d_frame(g->crowd3d);if(e)return simulation_error(g,e);g->simulation_frame.stage=19;}
 if(g->simulation_frame.stage==19){SIMULATION_TIMING(19);if(!g->effect_groups)return simulation_error(g,ENODATA);e=ssx3_grid_effect_groups_frame(g->effect_groups,g->process);if(e)return simulation_error(g,e);
  e=ssx3_game_effect_bucket_merge(&g->process->effect_buckets,1);if(e)return simulation_error(g,e);g->simulation_frame.stage=21;}
 if(g->simulation_frame.stage==20){SIMULATION_TIMING(20);if(!(g->process->camera.frame_flags&4u)){e=simulation_effect(g,3);if(e)return simulation_error(g,e);}g->simulation_frame.stage=21;}
 if(g->simulation_frame.stage==21){SIMULATION_TIMING(21);e=simulation_effect(g,4);if(e)return simulation_error(g,e);g->simulation_frame.view=0;g->simulation_frame.stage=26;}
 if(g->simulation_frame.stage==26){SIMULATION_TIMING(26);int32_t state=g->replay->state;
  g->simulation_frame.stage=state==3?24:22;}
 if(g->simulation_frame.stage==22){SIMULATION_TIMING(22);while(g->simulation_frame.view<g->views->active_count){
   if(g->views->active_count>2||g->views->active_count>g->views->camera_count)return simulation_error(g,ERANGE);
   struct ssx3_game_view *v=g->views->owned_views[g->simulation_frame.view];if(!v)return simulation_error(g,ENODATA);
   e=ssx3_game_view_update(v);if(e){if((e==EBUSY||e==EAGAIN)&&v->controller&&v->controller->frame_replay_op.stage&&!v->controller->frame_replay_op.error)return e;return simulation_error(g,e);}++g->simulation_frame.view;}
  g->simulation_frame.stage=24;}
 if(g->simulation_frame.stage==24){SIMULATION_TIMING(24);uint32_t bits=(uint32_t)g->field_a8+1u;memcpy(&g->field_a8,&bits,4);g->simulation_frame.view=0;g->simulation_frame.stage=23;}
 if(g->simulation_frame.stage==23){SIMULATION_TIMING(23);struct ssx3_native_game_audio *audio=g->process->frontend->audio;
  struct ssx3_world_audio_process *world_audio=audio&&audio->owner&&audio->owner->process?audio->owner->process->world_audio:NULL;
  if(!g->property_caches||!world_audio)return simulation_error(g,ENODATA);
  while(g->simulation_frame.view<g->views->active_count){unsigned i=g->simulation_frame.view;
   if(i>=2||!g->views->owned_views[i])return simulation_error(g,ENODATA);
   e=ssx3_grid_property_query(g->property_caches,i,g->world->parent.grid.world.spatial_owner,g->views->owned_views[i]->camera.position,world_audio);
   if(e)return simulation_error(g,e);++g->simulation_frame.view;}
  e=simulation_sound_release(g);if(e)return simulation_error(g,e);
  e=simulation_script_release(g);if(e)return simulation_error(g,e);
  memset(&g->simulation_frame,0,sizeof g->simulation_frame);*completed=1;return 0;}
 return simulation_error(g,EINVAL);
}
int ssx3_gameplay_simulation_frame_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!g||!g->process||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct ssx3_runtime_cancel *c=&g->cancellations.simulation;
 ssx3_runtime_cancel_begin(c,g->simulation_frame.error);
 if(g->schedule.active||g->schedule.starting||g->schedule.aborting){struct ssx3_sound_cancel_outcome child={0};
  int joined=ssx3_gameplay_schedule_abort_continue(g,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,joined,&child);
 }

 struct ssx3_wscript_process *script=g->actor_registry?g->actor_registry->script_loan:NULL;
 if(c->cursor==0&&!g->simulation_frame.stage&&!g->simulation_frame.error&&!g->simulation_frame.sound&&!g->simulation_frame.script)c->cursor=100;
 if(c->cursor==100){if(g->players&&(g->players->domain_timing.owner||
    (g->update_frame.handoff_generation&&g->update_frame.handoff_generation==g->players->physics_generation))){struct ssx3_sound_cancel_outcome child={0};
   int e=ssx3_player_manager_frame_abort_continue(g->players,&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}
  if(g->replay&&(g->replay->recording_pending||g->replay->recording_frame_error)){
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_replay_frame_abort_continue(g->replay,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}
  return ssx3_runtime_cancel_complete(c,out);}
 if(c->cursor==0){if(g->players){
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_manager_frame_abort_continue(g->players,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}c->cursor=1;}
 if(c->cursor==1){if(script&&(script->mission_frame.active||script->frame_transition||script->frame_transition_stage||script->frame_transition_error||script->challenge_failure.stage||script->cancel_sound.stage||script->vm_continuation||script->frame_cancel.active)){
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_wscript_process_frame_abort_continue(script,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}c->cursor=2;}
 if(c->cursor==2){
  if(g->views){if(g->views->camera_count>2)return ssx3_runtime_cancel_pending(c,out,ERANGE);
   while(c->index<g->views->camera_count){struct ssx3_game_view_chase_controller *view=g->views->controllers[c->index];
    if(view&&view->frame_replay_op.stage){struct ssx3_sound_cancel_outcome child={0};
     int e=ssx3_game_view_controller_replay_abort_continue(&view->frame_replay_op,&child);ssx3_runtime_cancel_join(c,&child);
     if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}
    if(view){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_game_view_controller_selection_abort_continue(view,&child);ssx3_runtime_cancel_join(c,&child);
     if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}++c->index;}}
  c->index=0;c->cursor=3;
 }
 if(c->cursor==3){if(g->replay&&g->replay->timeline){struct ssx3_sound_cancel_outcome child={0};
   int e=ssx3_native_replay_timeline_abort_continue(g->replay,&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}c->cursor=4;}
 if(c->cursor==4){if(g->replay&&(g->replay->recording_pending||g->replay->recording_frame_error)){
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_replay_frame_abort_continue(g->replay,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}c->cursor=5;}
 if(c->cursor==5){if(g->state_service.state_one_source_owner||g->state_service.state_one_update_error||g->state_service.state_one_update_retirement.operation_error||g->state_service.state_one_update_retirement.cleanup_error||g->cancellations.one.active){
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_state_one_abort_continue(g,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}c->cursor=6;}
 if(c->cursor==6){if(g->cancellations.two.active||(g->state_two.active&&(g->state_two.exit_only||
    ((g->state_fourteen.select_stage==1||g->state_fifteen.select_stage==1)&&g->state_service.current==2)))){
   struct ssx3_sound_cancel_outcome child={0};int e=g->module_stop_active?
    ssx3_gameplay_state_retire_two_continue(g,&child):ssx3_gameplay_state_abort_two_continue(g,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}c->cursor=7;}
 if(c->cursor==7){if(g->state_fourteen.active||g->state_fourteen.stage||g->state_fourteen.select_stage||g->state_fourteen.menu||g->state_fourteen.stack_owned||g->cancellations.fourteen.active){
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_state_abort_fourteen_continue(g,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}c->cursor=8;}
 if(c->cursor==8){if(g->state_fifteen.active||g->state_fifteen.select_stage||g->state_fifteen.entry_stage||g->state_fifteen.mode_start_owned||g->cancellations.fifteen.active){
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_state_abort_fifteen_continue(g,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}c->cursor=9;}
 if(c->cursor==9){if(g->state_service.state_one_stage||g->state_thirteen.stage||g->state_thirteen.active||g->state_thirteen.mode_start_owned||g->course_restart.stage||g->cancellations.pause_transition.active){
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_state_abort_pause_transition_continue(g,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}c->cursor=10;}
 if(c->cursor==10){if(g->course&&g->course->return_stage){
   if(script&&(script->vm_depth||script->vm_continuation||script->current_object||script->current_contact||script->current_impact))return ssx3_runtime_cancel_pending(c,out,EBUSY);
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_gameplay_return_from_challenge_abort_continue(g,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}c->cursor=11;}
 if(c->cursor==11){if(g->script_channels&&(g->script_channels->course.frame_cancel.active||g->script_channels->course.frame_error||g->script_channels->course.phase_end_pending||g->script_channels->course.phase_end_abort_error)){
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_script_course_frame_abort_continue(g->script_channels,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}c->cursor=12;}
 if(c->cursor==12){struct ssx3_sound_cancel_outcome release_out={0};int e=simulation_sound_release_continue(g,&release_out);ssx3_runtime_cancel_join(c,&release_out);
  if(!release_out.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&release_out);c->cursor=13;}
 if(c->cursor==13){struct ssx3_sound_cancel_outcome release_out={0};int e=simulation_script_release_continue(g,&release_out);ssx3_runtime_cancel_join(c,&release_out);
  if(!release_out.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&release_out);c->cursor=14;}
 if(c->cursor!=14)return ssx3_runtime_cancel_pending(c,out,EINVAL);
 memset(&g->simulation_frame,0,sizeof g->simulation_frame);return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_gameplay_simulation_frame_abort(struct ssx3_native_gameplay_state *g,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_gameplay_simulation_frame_abort_continue(g,&out);*completed=(int)out.completed;return out.operation_error?out.operation_error:e;
}
