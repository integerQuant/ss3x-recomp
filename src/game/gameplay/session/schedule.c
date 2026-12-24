#include "gameplay/session/schedule.h"
#include "platform/common/frame_profile.h"
#include "replay/replay_timed_state.h"
#include "replay/player_causal_replay.h"
#include "grid/actors/actor_timing.h"
#include <stdlib.h>
#include "player/presentation/presentation.h"
#include "gameplay/session/owner.h"
#include "replay/replay_owner.h"
#include "gameplay/course/course_input.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "gameplay/world/world.h"
#include "rendering/renderer/owner.h"
#include "services/process/game_process_context.h"
#include "player/manager/manager.h"
#include "player/manager/countdown.h"
#include "player/manager/frame.h"
#include "player/manager/contacts.h"
#include "player/physics/step_time.h"
#include "player/physics/step.h"
#include "player/state/owner.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/mesh_scene.h"
#include "grid/actors/actor_process.h"
#include "grid/actors/actor_binding.h"
#include "grid/class4/controller.h"
#include "services/process/process_callbacks.h"
#include "services/process/actor.h"
#include "services/process/game_loop.h"
#include "frontend/startup/owner.h"
#include "replay/player_causal_input.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
static int source(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->process||!g->process->callbacks||!g->players||!g->actor_registry||!g->world)return EINVAL;
 return ssx3_process_callbacks_is_actor(g->process->callbacks)?0:EPERM;
}
static void reset_schedule(struct ssx3_gameplay_schedule *s)
{
 uint32_t limit=s->frame_limit;unsigned uncapped=s->uncapped;
 memset(s,0,sizeof *s);s->physics_hz=60;s->frame_limit=limit;s->uncapped=uncapped;
}
void ssx3_gameplay_camera_history_clear(struct ssx3_gameplay_schedule *s,const char *reason)
{
 if(s->cameras.count&&ssx3_frame_profile_enabled())
  ssx3_frame_profile_log("NATIVE_CAMERA_CLEAR monotonic_ns=%llu cause=%s step=%llu row=%llu history=%u mask=%u physics=%u\n",
   (unsigned long long)ssx3_frame_profile_clock(CLOCK_MONOTONIC),reason,(unsigned long long)s->committed,
   (unsigned long long)s->input_row,s->cameras.count,s->camera_mask,s->physics_hz);
 s->cameras.count=0;
}
void ssx3_gameplay_presentation_reset(struct ssx3_gameplay_schedule *s)
{
 if(!s||!s->presentation_active)return;
 ssx3_player_effect_history_release(&s->effects);
 s->presentation_clock=(struct ssx3_native_fixed_clock){0};
 s->presentation_active=s->aligned=s->camera_mask=s->row_active=0;
 s->presentation_error=0;ssx3_gameplay_camera_history_clear(s,"presentation_reset");s->committed=s->live_step=s->live_camera_ns=0;
 s->presentation_generation=s->presentation_epoch=s->input_end=s->input_row=s->presented_step=0;
}
static void publish_views(struct ssx3_native_gameplay_state *g,const struct ssx3_native_fixed_clock *clock,uint64_t at)
{
 struct ssx3_gameplay_schedule *s=&g->schedule;
 struct ssx3_game_view_snapshot views;
 int e=ssx3_game_view_snapshot_capture(g->views,&views);
 if(!e&&g->world&&g->world->render&&views.count&&s->camera_mask==((1u<<views.count)-1u)&&at>=clock->origin_ns)
  e=ssx3_game_view_history_publish_step(&s->cameras,&views,clock->completed,s->physics_hz,g->world->render->game_camera_basis);
 else ssx3_gameplay_camera_history_clear(s,e?"snapshot_error":"incomplete_view");
 if(!e&&s->cameras.count)e=ssx3_player_effect_history_publish(g);
 s->presentation_error=e;
 if(e)ssx3_gameplay_camera_history_clear(s,"publish_error");
}
void ssx3_gameplay_presentation_update(struct ssx3_native_gameplay_state *g,uint64_t end,uint64_t row,uint64_t deadline)
{
 struct ssx3_gameplay_schedule *s=&g->schedule;
 struct ssx3_player_manager *m=g->players;
 if(!s->presentation_active)return;
 if(!m||!row||!end||!s->camera_mask||m->domain_timing.owner||!m->physics_steps){
  ssx3_gameplay_presentation_reset(s);return;
 }
 if(s->presentation_generation!=m->physics_generation||s->presentation_epoch!=m->physics_epoch||
    s->committed+1!=m->physics_steps||s->input_row+1!=row)
  s->presentation_clock=(struct ssx3_native_fixed_clock){0};
 int restarted=0;
 if(ssx3_native_fixed_clock_present_step(&s->presentation_clock,deadline,end,m->physics_steps,60,&restarted)){
  ssx3_gameplay_presentation_reset(s);return;
 }
 if(restarted){
  ssx3_player_effect_history_release(&s->effects);
  ssx3_gameplay_camera_history_clear(s,"clock_restart");s->live_step=s->live_camera_ns=0;
 }
 s->presentation_generation=m->physics_generation;s->presentation_epoch=m->physics_epoch;
 s->input_end=end;s->input_row=row;s->committed=m->physics_steps;
 publish_views(g,&s->presentation_clock,end);
 s->camera_mask=s->row_active=s->aligned=0;
 if(!s->cameras.count)ssx3_gameplay_presentation_reset(s);
}
static int recording_return(const struct ssx3_native_gameplay_state *g)
{
 const struct ssx3_native_replay *r=g->replay;
 const struct ssx3_player_manager *m=g->players;
 const struct ssx3_replay_timing_stream *stream=&r->physical_inputs;
 if(!r->constructed||!r->recording_initialized||r->state||r->input_gate_601||r->input_gate_602||
    r->input_capacity_stop||r->reset_608||r->physical_writer||r->recording_pending||r->recording_frame_error||
    r->timed_position||r->timed_request||r->timed_return||r->file_image||r->file_capture||r->seek||r->timeline||
    r->saved_frame||r->saved_restore||r->control_exit_pending||r->statistics_request_60e)return ENOTSUP;
 if(stream->cursor||r->reset_3c4!=r->reset_3c8||r->frames.recorded.count!=stream->checkpoint_count||
    m->physics_generation!=r->physical_generation||m->physics_epoch!=r->resume_epoch||m->tick!=r->resume_tick||
    m->physics_steps||m->physics_tick_present||m->physics_since_legacy||m->contact_dispatching||
    g->state_service.pending||g->schedule.committed)return ESTALE;
 int e=ssx3_replay_timing_layout(stream,r->reset_3c8);if(e)return e;
 return stream->steps[stream->count-1].epoch<r->resume_epoch?0:ESTALE;
}
int ssx3_gameplay_schedule_direct_start(const struct ssx3_native_gameplay_state *g)
{
 return g&&g->process&&g->players&&g->replay&&g->replay->state==12&&g->state_service.current_present&&
  g->state_service.current==3&&g->state_service.pending==4&&!g->state_service.entry_incomplete&&
  !g->state_service.phase_present&&!g->state_service.phase_pending&&
  !ssx3_player_manager_timed_race(g->players,g->process->game_mode.selection.category);
}
static int recording_entry(struct ssx3_native_gameplay_state *g,int commit)
{
 struct ssx3_player_manager *m=g->players;
 struct ssx3_gameplay_schedule *s=&g->schedule;
 if(g->module_stop_active||g->module_runtime_unpublished||g->pause_restart_inflight||g->process->camera.frame_flags||
    g->replay_restore_active||g->replay_restore_damaged||g->update_frame.handoff_generation||
    m->physics_since_legacy||m->contact_dispatching||(g->state_service.pending&&!ssx3_gameplay_schedule_direct_start(g))||
    g->state_service.entry_incomplete||s->committed||s->releasing||s->row_active||s->recording_row||
    s->checkpoint_due||s->held_inputs||s->finishing)return ESTALE;
 int phase=ssx3_player_manager_timed_phase(m);if(phase)return phase;
 if(g->state_service.current==3){
  phase=ssx3_player_manager_timed_roster(m,g->process->game_mode.selection.category);if(phase)return phase;
 }
 if(s->starting&&(s->recording_entry!=g->replay||m->tick!=s->entry_tick||
    m->state!=s->entry_phase||m->source_1c!=s->entry_countdown||
    m->physics_generation!=s->boundary_generation||m->physics_epoch!=s->boundary_epoch+1||
    m->physics_steps))return ESTALE;
 struct ssx3_replay_input_channel *channels[2]={0};
 for(unsigned i=0;i<2;i++){
  int e=ssx3_native_replay_human_channel(g->replay,g,i,channels+i);if(e)return e;
 }
 if(channels[0]&&channels[0]==channels[1])return ESTALE;
 if(commit){
  const struct ssx3_player_domain_timing *t=&m->domain_timing;
  if(!s->starting||m->frame.active||t->owner!=s||t->generation!=m->physics_generation||
     t->epoch!=m->physics_epoch||!t->clock.active||t->clock.paused||t->clock.completed||t->clock.cancelled||
     t->clock.numerator!=90||t->clock.denominator!=1||
     t->baseline_ns!=s->boundary_input_end||t->baseline_row!=s->boundary_input_row||
     t->clock.origin_ns!=t->baseline_ns||t->playback||t->prepared||t->packet_owner||
     g->actor_registry->actors.physics_owner!=s||g->actor_registry->actors.physics_rate!=90)return ESTALE;
 }
 return ssx3_native_replay_record_entry(g->replay,m->human_count,commit);
}
static int native_boundary(const struct ssx3_player_manager *m,int returning)
{
 struct ssx3_player *roster[6]={0};unsigned count=0;
 int e=ssx3_player_manager_select_update_roster(m,roster,&count);if(e)return e;
 if(!count||(!returning&&!m->physics_steps))return ENODATA;
 for(unsigned i=0;i<count;i++){
  if(roster[i]->manager_owner!=m||roster[i]->load_state!=7||roster[i]->load_reset_pending||roster[i]->load_error)return ENODATA;
  const struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(roster[i]->scene_lifetime);if(!scene)return ENODATA;
  const struct ssx3_menu_physics_history *history=&scene->physics_history;
  if(returning){
   if(!history->cut||history->current.pose||history->previous.pose||history->older.pose)return ESTALE;
   continue;
  }
  if(!history->current.pose||history->current.cut!=history->cut||history->current.time.owner!=m->physics_generation||
     history->current.time.epoch!=m->physics_epoch||history->current.time.step!=m->physics_steps||
     history->current.time.rate!=60||history->current.time.legacy_tick!=m->tick-1u)return ESTALE;
 }
 return 0;
}
static int failed(struct ssx3_native_gameplay_state *g,int e)
{
 struct ssx3_gameplay_schedule *s=&g->schedule;
 if(e&&!s->error){
  const struct ssx3_player_manager *m=g->players;
  const struct ssx3_grid_actor_process *w=&g->actor_registry->actors;
  s->error=e;s->input_failure=m->domain_timing.input_terminal;
  fprintf(stderr,"NATIVE_SIM_FAILURE error=%d stage=%u tick=%u committed=%llu input=%u timing=%d packet=%d world=%u world_error=%d player=%d pose=%d\n",
   e,(unsigned)s->stage,m->tick,(unsigned long long)s->committed,(unsigned)s->input_failure,m->domain_timing.error,
   !!m->domain_timing.packet_owner,w->physics_stage,w->physics_error,m->frame.error,m->state3_pose_frame.error);
  if(s->stage==1&&g->replay){
   const struct ssx3_native_replay *r=g->replay;
   fprintf(stderr,"NATIVE_SIM_PACKET state=%d prepared=%u writer=%d pending=%u recording=%d events=%d request=%u highlight=%d checkpoints=%zu\n",
    (int)r->state,(unsigned)m->domain_timing.prepared,!!r->physical_writer,(unsigned)r->physical_inputs.pending_active,
    !!r->recording_pending,!!r->events,(unsigned)r->statistics_request_60e,!!r->highlight_active,(size_t)r->physical_inputs.checkpoint_count);
  }
  if(s->stage==2&&w->physics_failed_index!=SIZE_MAX){
   size_t n=0;
   for(unsigned i=0;i<9;i++)for(const struct ssx3_grid_actor *a=w->buckets[i].active.first;a;a=a->next){
    if(n++!=w->physics_failed_index)continue;
    const struct ssx3_grid_class4_controller *c=ssx3_grid_actor_physics_controller(a);
    fprintf(stderr,"WORLD_STEP_ACTOR bucket=%u class=%u id=%u kind=%d bound=%u pending=%u retiring=%u contact=%u controller=%d activation=%u\n",
     i,(unsigned)a->source_class,a->source_id,(int)a->kind,(unsigned)a->bound,a->pending,a->retire_pending,
     (unsigned)a->contact_rate,c?(int)c->kind:-1,c?c->activation_count:0);
    return e;
   }
  }
 }
 return s->error;
}
int ssx3_gameplay_schedule_start90(struct ssx3_native_gameplay_state *g,int *ready)
{
 if(!ready)return EINVAL;*ready=0;int e=source(g);if(e)return e;
 struct ssx3_gameplay_schedule *s=&g->schedule;struct ssx3_player_manager *m=g->players;
 if(s->aborting)return ECANCELED;if(s->error)return s->error;
 if(s->active){*ready=1;return 0;}
 int returning=g->replay&&g->replay->resume_epoch;
 if(s->starting&&s->recording_entry){
  e=recording_entry(g,0);if(e)return failed(g,e);
 }
 if(returning){e=recording_return(g);if(e)return e;}
 if(!s->starting){
  if(g->update_frame.stage||g->simulation_frame.stage||g->scene_frame.stage||g->module_stop_active||g->module_runtime_unpublished||
     g->pause_restart_inflight||g->process->camera.frame_flags||m->frame.active||m->domain_timing.owner)return EBUSY;
  e=ssx3_player_manager_timed_phase(m);if(e)return e;
  if(g->replay_restore_active||g->replay_restore_damaged||g->update_frame.handoff_generation)return EBUSY;
  int playback=g->replay&&g->replay->timed_position;
  int fresh=!playback&&!returning&&g->replay&&g->replay->state==12;
  if(!playback&&!returning){
   e=fresh?recording_entry(g,0):ssx3_native_replay_frame_admit90(g->replay);if(e)return e;
  }
  struct ssx3_native_game_loop *loop=g->process->frontend?g->process->frontend->game_loop:NULL;
  if(!loop||loop->current!=g->module_parent||!s->boundary_known||s->boundary_tick!=atomic_load_explicit(&loop->game_updates,memory_order_relaxed))return EBUSY;
  uint64_t end=0,row=0;
  e=ssx3_native_process_input_consumed_end(loop->input,&end,&row);if(e)return e;
  if(end!=s->boundary_input_end||row!=s->boundary_input_row||m->physics_generation!=s->boundary_generation||m->physics_epoch!=s->boundary_epoch)return ESTALE;
  if(ssx3_native_gameplay_course_input_legacy_pending(g))return EAGAIN;
  if(playback){
   e=ssx3_replay_timed_attach(g,end,row);
   if(!e)*ready=1;
   return e;
  }
  e=native_boundary(m,returning);if(e)return e;
  e=ssx3_player_manager_contact_handoff(m);if(e)return e;

  ssx3_gameplay_presentation_reset(s);
  if(!returning){e=ssx3_player_manager_physics_epoch(m);if(e)return e;}
  if(fresh){
   s->recording_entry=g->replay;s->entry_tick=m->tick;
   s->entry_phase=m->state;s->entry_countdown=m->source_1c;
  }
  s->starting=1;
 }
 if(s->starting==1){
  e=ssx3_player_manager_physics_begin(m,s,ready);
  if(m->frame.active&&m->frame.domain_owner==s)s->starting=2;
  if(e)return e==EBUSY&&!m->frame.error?e:failed(g,e);*ready=0;
 }
 e=ssx3_player_manager_domain_start90(m,s,ready);
 if(e&&((m->domain_timing.error||m->domain_timing.input_terminal)||(e!=EAGAIN&&e!=EBUSY)))return failed(g,e);
 *ready=0;
 if(!m->domain_timing.clock.active)return e?e:EAGAIN;
 if(g->actor_registry->actors.physics_owner!=s){
  e=ssx3_grid_actor_physics_begin(&g->actor_registry->actors,s,90);if(e)return failed(g,e);
 }
 int done=0;e=ssx3_player_manager_physics_end(m,s,&done);if(e)return e;if(!done)return EBUSY;
 if(s->recording_entry){
  e=recording_entry(g,1);if(e)return failed(g,e);
  s->recording_entry=NULL;s->entry_tick=0;s->entry_phase=s->entry_countdown=0;
 }
 if(returning){g->replay->resume_epoch=0;g->replay->resume_tick=0;}
 s->physics_hz=90;s->starting=0;s->active=1;s->input_end=m->domain_timing.baseline_ns;s->input_row=m->domain_timing.baseline_row;s->presented_step=0;*ready=1;return 0;
}
int ssx3_gameplay_schedule_deadline(struct ssx3_native_gameplay_state *g,uint64_t *deadline,int *armed)
{
 if(!deadline||!armed)return EINVAL;*deadline=0;*armed=0;int e=source(g);if(e)return e;
 struct ssx3_gameplay_schedule *s=&g->schedule;if(s->error)return s->error;if(s->aborting)return ECANCELED;
 if(g->update_frame.handoff_generation){
  if(s->active||s->starting||g->players->domain_timing.owner||g->players->physics_generation!=g->update_frame.handoff_generation)return ESTALE;
  *armed=SSX3_DEADLINE_SUSPENDED;return 0;
 }
 if(s->starting||(g->replay&&g->replay->resume_epoch)){
  if(!s->starting){*armed=SSX3_DEADLINE_SUSPENDED;return 0;}
  int ready=0;e=ssx3_gameplay_schedule_start90(g,&ready);
  if((e==EAGAIN||e==EBUSY)&&!s->error&&!g->players->frame.error){*armed=SSX3_DEADLINE_STARTING;return 0;}
  if(e)return e;
  if(!ready)return EPROTO;
 }
 if(!s->active)return 0;
 if(g->players->domain_timing.owner!=s||!g->players->domain_timing.clock.active||g->actor_registry->actors.physics_owner!=s)return ESTALE;
 if(s->row_active||s->suspended){if(!g->players->domain_timing.clock.paused)return ESTALE;*armed=SSX3_DEADLINE_SUSPENDED;return 0;}
 if(g->players->domain_timing.clock.paused||g->process->camera.frame_flags)return ENOTSUP;
 const struct ssx3_player_domain_timing *domain=&g->players->domain_timing;
 e=ssx3_native_fixed_clock_deadline(&domain->clock,deadline);if(e)return e;
 if(!domain->playback){
  const struct ssx3_native_replay *r=g->replay;
  int first=r&&!r->state&&!r->input_gate_601&&!r->input_gate_602&&!r->input_capacity_stop&&!g->players->physics_since_legacy;
  *armed=first?SSX3_DEADLINE_REPLAY_STEP:SSX3_DEADLINE_PHYSICS;return 0;
 }
 const struct ssx3_replay_timed_state *o=domain->playback;
 if(!g->replay||o!=g->replay->timed_position||o->domain!=domain||o->cursor!=g->replay->physical_inputs.cursor||
    o->suffix_pending||o->retire||o->clock.completed!=s->committed)return ESTALE;
 enum ssx3_replay_boundary kind=SSX3_REPLAY_MORE;
 if(!s->stage){
  e=ssx3_replay_timing_boundary(&g->replay->physical_inputs,g->players->tick,&kind);if(e)return e;
 }
 *armed=kind==SSX3_REPLAY_MORE?SSX3_DEADLINE_REPLAY_STEP:SSX3_DEADLINE_REPLAY_ROW;
 return 0;
}
int ssx3_gameplay_schedule_input_begin(struct ssx3_native_gameplay_state *g)
{
 if(!g)return EINVAL;if(!g->schedule.active&&!g->schedule.starting&&!g->schedule.aborting&&!g->update_frame.handoff_generation)return 0;
 int e=source(g);if(e)return e;struct ssx3_gameplay_schedule *s=&g->schedule;
 if(!s->active&&!g->update_frame.handoff_generation)return s->starting||s->aborting?EBUSY:0;if(s->error)return s->error;
 if(s->running||s->stage||s->legacy||g->players->frame.active)return failed(g,EBUSY);
 struct ssx3_native_game_loop *loop=g->process->frontend?g->process->frontend->game_loop:NULL;if(!loop||!loop->input)return failed(g,ENODATA);
 uint64_t end=0,row=0;e=ssx3_native_process_input_consumed_end(loop->input,&end,&row);
 if(e)return !ssx3_native_process_input_consume_status(loop->input)&&(e==EAGAIN||e==EBUSY)?e:failed(g,e);
 if(g->update_frame.handoff_generation){
  if(s->active||s->starting||s->aborting||g->players->physics_generation!=g->update_frame.handoff_generation||
     row<=g->update_frame.handoff_row||end<g->update_frame.handoff_end)return failed(g,ESTALE);
  g->update_frame.handoff_end=end;g->update_frame.handoff_row=row;return 0;
 }
 if(s->row_active)return row==s->input_row&&end==s->input_end?0:failed(g,ESTALE);
 if(row<=s->input_row||end<s->input_end)return failed(g,ESTALE);
 struct ssx3_grid_actor_process *world=&g->actor_registry->actors;
 if(world->physics_owner!=s||world->physics_running||world->physics_stage||world->physics_aborting||world->physics_error)return failed(g,EBUSY);
 struct ssx3_player_domain_timing *domain=&g->players->domain_timing;
 uint64_t at=end;
 if(domain->playback){
  if(domain->playback->domain!=domain||!g->replay||domain->playback!=g->replay->timed_position)return failed(g,ESTALE);
  if(s->suspended)at=domain->clock.pause_ns;
  else{
   enum ssx3_replay_boundary kind;
   e=ssx3_replay_timing_boundary(&g->replay->physical_inputs,g->players->tick,&kind);if(e)return failed(g,e);
   if(kind==SSX3_REPLAY_MORE)return failed(g,EPROTO);
   e=ssx3_replay_timing_row_time(&domain->clock,end,&at);if(e)return failed(g,e);
   domain->playback->boundary=kind;
  }
 }else if(s->suspended){
  if(at<domain->clock.pause_ns)at=domain->clock.pause_ns;
 }else if(domain->clock.completed&&g->replay&&!g->replay->state&&g->players->physics_since_legacy){
  e=ssx3_replay_timing_row_time(&domain->clock,end,&at);if(e)return failed(g,e);
  if(at<end)return failed(g,EPROTO);
 }
 e=ssx3_player_domain_timing_pause(g->players,s,at);if(e)return failed(g,e);
 s->suffix_complete=0;
 s->present_window.until_ns=0;
 s->aligned=0;s->camera_mask=0;s->input_end=end;s->input_row=row;s->row_active=1;return 0;
}
static void release_recording_inputs(struct ssx3_gameplay_schedule *s)
{
 if(s->held_inputs){
  ssx3_player_causal_replay_image_close(s->held_inputs);free(s->held_inputs);s->held_inputs=NULL;
 }
 s->held_end=s->held_row=0;
}
static int hold_recording_inputs(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_gameplay_schedule *s=&g->schedule;
 const struct ssx3_player_domain_timing *t=&g->players->domain_timing;
 if(!t->clock.paused||!s->row_active||t->owner!=s||t->playback||t->prepared||t->packet_owner||
    t->generation!=g->replay->physical_generation||t->epoch!=g->players->physics_epoch)return ESTALE;
 if(s->held_inputs){
  if(s->held_end!=t->clock.pause_ns||s->held_row>s->input_row)return ESTALE;
  return s->suffix_complete?ssx3_player_causal_replay_recheck(g->players,s,s->held_end,s->held_inputs):0;
 }
 if(t->clock.pause_ns<s->input_end||s->suspended)return ESTALE;
 struct ssx3_player_causal_replay_image *image=calloc(1,sizeof *image);if(!image)return ENOMEM;
 int e=ssx3_player_causal_replay_capture(g->players,s,t->clock.pause_ns,image);
 if(e){ssx3_player_causal_replay_image_close(image);free(image);return e;}
 s->held_inputs=image;s->held_end=t->clock.pause_ns;s->held_row=s->input_row;return 0;
}
static int capture_suffix(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_gameplay_schedule *s=&g->schedule;
 struct ssx3_native_replay *r=g->replay;
 struct ssx3_player_manager *m=g->players;
 struct ssx3_player_domain_timing *t=&m->domain_timing;
 struct ssx3_grid_actor_process *world=&g->actor_registry->actors;
 if(!s->suffix_complete||!s->recording_row||!r||!r->constructed||r->state!=0||r->input_gate_601||
    !!r->input_gate_602!=(s->finishing==SSX3_FINISH_ROW)||
    r->input_capacity_stop||!r->recording_initialized||r->recording_frame_error||r->physical_writer||
    r->reset_3c4!=s->checkpoint_tick+1u||r->physical_generation!=t->generation||!r->physical_inputs.count||
    t->owner!=s||t->prepared||t->packet_owner||m->physics_since_legacy||t->clock.cancelled||
    !t->clock.paused||t->clock.pause_ns<t->baseline_ns||t->clock.origin_ns<t->baseline_ns||
    world->physics_owner!=s||world->physics_stage||world->physics_running||world->physics_error)return ESTALE;
 const struct ssx3_replay_timing_step *step=r->physical_inputs.steps+r->physical_inputs.count-1;
 if(step->step!=s->committed||step->epoch!=t->epoch||step->step!=t->clock.completed||step->step!=m->physics_steps||
    step->world_step!=world->physics_completed||step->legacy_tick+1u!=m->tick||
    step->paused_ns!=t->clock.origin_ns-t->baseline_ns||s->input_end<t->baseline_ns)return ESTALE;
 int e=hold_recording_inputs(g);if(e)return e;
 struct ssx3_grid_timing_image grid={0};
 if(!e)e=ssx3_grid_timing_capture(world,s,step,&grid);
 if(!e)e=ssx3_native_replay_record_suffix(g,s->held_end-t->baseline_ns,s->held_row,s->held_inputs,&grid);
 ssx3_grid_timing_close(&grid);
 if(!e){s->checkpoint_due=0;release_recording_inputs(s);}
 return e;
}
int ssx3_gameplay_schedule_input_end(struct ssx3_native_gameplay_state *g,int allow)
{
 if(!g)return EINVAL;if(!g->schedule.active&&!g->schedule.starting&&!g->schedule.aborting)return 0;
 int e=source(g);if(e)return e;struct ssx3_gameplay_schedule *s=&g->schedule;
 if(!s->active)return s->starting||s->aborting?EBUSY:0;if(s->error)return s->error;
 if(!s->row_active||s->stage||s->legacy||g->players->frame.active)return failed(g,EBUSY);
 struct ssx3_replay_timed_state *o=g->players->domain_timing.playback;
 uint64_t resume_at=s->input_end;
 if(resume_at<g->players->domain_timing.clock.pause_ns)resume_at=g->players->domain_timing.clock.pause_ns;
 if(o){
  if(o->stop_requested&&!g->players->physics_since_legacy&&!o->suffix_pending){
   o->retire=1;g->replay->state=3;g->replay->reset_608=0;
  }
  if(o->retire){
   if(o->suffix_pending||g->players->physics_since_legacy)return failed(g,ESTALE);
   struct ssx3_sound_cancel_outcome out={0};e=ssx3_gameplay_schedule_release(g,&out);
   if(out.pending&&!out.operation_error&&!out.cleanup_error)return e?e:EBUSY;
   return e?failed(g,e):out.completed?0:failed(g,EPROTO);
  }
  if(o->resume&&s->suspended&&!g->process->camera.frame_flags&&!g->module_stop_active&&
     g->process->frontend->game_loop&&!g->process->frontend->game_loop->next)allow=1;
  if(allow&&o->suffix_pending)return failed(g,ESTALE);
  if(g->replay->state==3)allow=0;
  resume_at=g->players->domain_timing.clock.pause_ns;
  if(!s->suspended&&!allow)o->suspended_at=s->input_end;
  if(s->suspended&&allow){
   if(s->input_end<o->suspended_at||s->input_end-o->suspended_at>UINT64_MAX-resume_at)return failed(g,EOVERFLOW);
   resume_at+=s->input_end-o->suspended_at;
  }
 }
 if(s->checkpoint_due&&s->suffix_complete){
  e=capture_suffix(g);if(e)return e==EAGAIN||e==EBUSY?e:failed(g,e);
 }
 if(!o&&!allow&&!s->suffix_complete&&g->players->physics_since_legacy&&g->replay&&
    !g->replay->state&&g->replay->physical_inputs.count){
  e=hold_recording_inputs(g);if(e)return e==EAGAIN||e==EBUSY?e:failed(g,e);
 }
 if(s->suffix_complete){
  release_recording_inputs(s);s->recording_row=0;s->recording_steps=0;
  if(!o&&g->replay&&g->replay->state==12){
   if(s->finishing||g->players->physics_since_legacy||g->players->domain_timing.owner!=s||
      g->players->domain_timing.prepared||g->players->domain_timing.packet_owner)return failed(g,ESTALE);
   e=ssx3_native_replay_record_entry(g->replay,g->players->human_count,1);
   if(g->players->trace_race)fprintf(stderr,"RACE_RECORDING tick=%u physics=90 state=%d error=%d\n",g->players->tick,g->replay->state,e);
   if(e)return failed(g,e);
  }
 }
 if(!allow||s->suspended){e=ssx3_player_domain_timing_sync(g->players,s,s->input_end);
  if(e)return !g->players->domain_timing.input_terminal&&(e==EAGAIN||e==EBUSY)?e:failed(g,e);}
 if(!allow&&!s->suspended){e=ssx3_player_domain_timing_cut(g->players,s);if(e)return failed(g,e);}
 if(allow){e=ssx3_player_domain_timing_resume(g->players,s,resume_at);if(e)return failed(g,e);
  if(o){o->resume=0;o->suspended_at=0;o->boundary=SSX3_REPLAY_MORE;}}
 if(allow&&s->camera_mask)publish_views(g,&g->players->domain_timing.clock,resume_at);
 else {s->presentation_error=0;ssx3_gameplay_camera_history_clear(s,allow?"no_camera_update":"suspend");}
 s->camera_mask=0;s->suspended=!allow;s->row_active=0;return 0;
}
static int stop_course_change_recording(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_native_replay *r=g->replay;
 struct ssx3_gameplay_schedule *s=&g->schedule;
 if((g->state_service.pending!=14&&g->state_service.pending!=15)||!r||r->state||r->input_gate_601||r->input_gate_602)return 0;
 if(!r->constructed||!r->recording_initialized||!s->active||!s->row_active||s->running||s->stage||
    s->legacy||s->finishing||s->checkpoint_due||!g->players->domain_timing.clock.paused||
    g->players->domain_timing.prepared||g->players->domain_timing.playback||
    r->physical_writer||r->physical_inputs.pending_active||r->physical_inputs.read_mask||
    r->timed_position||r->timed_request||r->timed_return||r->resume_epoch||r->seek||r->timeline||
    r->statistics_gate_60c||r->saved_frame||r->saved_restore||r->file_capture||r->control_exit_pending)return EBUSY;
 if(r->recording_frame_error)return r->recording_frame_error;
 if(r->recording_pending||r->events){
  if(!r->events||s->suffix_complete)return ESTALE;
  int e=ssx3_native_replay_frame_abort(r);if(e)return e;
 }
 int consumed=0,e=ssx3_native_replay_stop(r,g,&consumed);
 return e?e:consumed?0:EPROTO;
}
static int release_schedule(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out,int before_state)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};int e=source(g);if(e)return e;
 struct ssx3_gameplay_schedule *s=&g->schedule;struct ssx3_player_manager *m=g->players;
 if(!s->active&&!s->releasing){out->completed=1;return 0;}if(s->error)return s->error;
 if(!s->releasing){
  if(!s->row_active||!m->domain_timing.clock.paused||s->running||s->stage||s->legacy||m->frame.active||
     (!before_state&&m->physics_since_legacy)||m->domain_timing.prepared)return ENOTSUP;
  if(!before_state&&(g->state_service.pending==5||s->finishing==SSX3_FINISH_ROW)&&g->replay&&!g->replay->state&&
     !m->domain_timing.playback&&g->replay->physical_inputs.count){
   e=ssx3_native_replay_record_finish(g);if(e)return e;
  }
  if(s->checkpoint_due){
   if(before_state||!s->suffix_complete)return ESTALE;
   e=capture_suffix(g);if(e){out->pending=e==EAGAIN||e==EBUSY;return e;}
  }
  if(!before_state){e=stop_course_change_recording(g);if(e)return e;}
  if(s->finishing&&!g->replay)return ESTALE;
  if(s->finishing&&g->replay->state!=13){
   e=ssx3_native_replay_record_stop(g);if(e)return e;
  }
  e=ssx3_player_manager_domain_end_admit(m,s);if(e){fprintf(stderr,"schedule release failed: owner=player error=%d pending=%d steps=%u\n",e,g->state_service.pending,(unsigned)m->physics_since_legacy);return e==EBUSY?ENOTSUP:e;}
  e=ssx3_player_manager_contact_handoff(m);if(e){fprintf(stderr,"schedule release failed: owner=contact error=%d pending=%d steps=%u\n",e,g->state_service.pending,(unsigned)m->physics_since_legacy);return e==EBUSY?ENOTSUP:e;}
  e=ssx3_grid_actor_physics_end_admit(&g->actor_registry->actors,s);if(e){fprintf(stderr,"schedule release failed: owner=world error=%d pending=%d steps=%u\n",e,g->state_service.pending,(unsigned)m->physics_since_legacy);return e==EBUSY?ENOTSUP:e;}
  if(m->domain_timing.playback){
   if(before_state||m->domain_timing.playback->domain!=&m->domain_timing||m->domain_timing.playback->recorded_cutoff)return ENOTSUP;
   e=0;
  }else e=ssx3_player_causal_inputs_handoff(m->domain_timing.inputs,s->input_end);
  if(e){out->pending=e==EAGAIN;if(!out->pending)fprintf(stderr,"schedule release failed: owner=input error=%d pending=%d\n",e,g->state_service.pending);return e==EBUSY?ENOTSUP:e;}
  int done=0;e=ssx3_grid_actor_physics_end(&g->actor_registry->actors,s,&done);if(e)return e==EBUSY?ENOTSUP:e;if(!done)return EPROTO;
  s->releasing=1;s->release_stage=1;
 }
 if(s->release_stage==1){struct ssx3_sound_cancel_outcome child={0};e=ssx3_player_manager_domain_end90(m,s,&child);
  if(child.operation_error&&!s->retirement.operation_error)s->retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!s->retirement.cleanup_error)s->retirement.cleanup_error=child.cleanup_error;
  *out=s->retirement;if(!child.completed){out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}
  if(e&&!child.operation_error&&!child.cleanup_error&&!s->retirement.cleanup_error)s->retirement.cleanup_error=e;
 }
 release_recording_inputs(s);ssx3_player_effect_history_release(&s->effects);
 *out=s->retirement;out->completed=1;reset_schedule(s);return out->operation_error?out->operation_error:out->cleanup_error;
}
int ssx3_gameplay_schedule_release(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{return release_schedule(g,out,0);}
int ssx3_gameplay_schedule_race_admit(const struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->players||!g->process||!g->actor_registry)return EINVAL;
 const struct ssx3_gameplay_schedule *s=&g->schedule;
 const struct ssx3_player_manager *m=g->players;
 const struct ssx3_player_domain_timing *t=&m->domain_timing;
 if(!g->state_service.current_present||g->state_service.current!=3||g->state_service.pending!=4||
    g->state_service.phase_present||g->state_service.phase_pending||g->state_service.entry_incomplete)return ENOTSUP;
 if(!s->active||!s->row_active||s->stage||s->legacy||s->aborting||s->releasing||s->finishing||s->running||
    m->frame.active||m->contact_dispatching||t->owner!=s||t->generation!=m->physics_generation||
    t->epoch!=m->physics_epoch||t->prepared||t->packet_owner||!t->clock.active||!t->clock.paused||
    t->clock.completed!=s->committed||m->physics_steps!=s->committed||
    g->actor_registry->actors.physics_owner!=s||g->actor_registry->actors.physics_rate!=90)return ESTALE;
 return ssx3_player_manager_timed_race(m,g->process->game_mode.selection.category);
}
int ssx3_gameplay_schedule_before_state(struct ssx3_native_gameplay_state *g,int *pending)
{
 if(!g||!pending)return EINVAL;*pending=0;
 if(!g->schedule.releasing&&(!g->schedule.active||!g->state_service.pending))return 0;
 if(g->update_frame.handoff_generation||g->update_frame.physics_allowed||
    !((g->update_frame.stage==4&&g->stream_frame.stage==5)||(g->update_frame.stage==6&&g->simulation_frame.stage==2)))return ESTALE;
 if(!g->schedule.releasing){
  if(g->state_service.pending==4&&g->state_service.current==3)return ssx3_gameplay_schedule_race_admit(g);
  if(g->state_service.pending==5&&g->replay&&!g->replay->state&&!g->replay->input_gate_601)
   return ssx3_native_replay_finish_admit(g);
  int admit=stop_course_change_recording(g);if(admit)return admit;
  admit=ssx3_native_replay_frame_admit90(g->replay);if(admit)return admit;
 }
 uint64_t end=g->schedule.input_end,row=g->schedule.input_row;struct ssx3_sound_cancel_outcome out={0};int e=release_schedule(g,&out,1);
 if(out.pending&&!out.operation_error&&!out.cleanup_error){*pending=1;return e?e:EBUSY;}
 if(e)return e==EBUSY||e==EAGAIN?ENOTSUP:e;
 if(!out.completed)return EPROTO;
 g->update_frame.handoff_generation=g->players->physics_generation;g->update_frame.handoff_end=end;g->update_frame.handoff_row=row;return 0;
}
static int schedule_step_run(struct ssx3_native_gameplay_state *g,int *completed)
{
 if(!completed)return EINVAL;*completed=0;int e=source(g);if(e)return e;
 struct ssx3_gameplay_schedule *s=&g->schedule;struct ssx3_player_manager *m=g->players;
 struct ssx3_grid_actor_process *world=&g->actor_registry->actors;
 if(!s->active||s->aborting||s->row_active||s->suspended)return EBUSY;if(s->error)return s->error;
 if(g->module_stop_active||g->module_runtime_unpublished||g->pause_restart_inflight||g->process->camera.frame_flags)return ENOTSUP;
 int done=0;
 if(!s->stage){
  if(s->committed==UINT64_MAX)return failed(g,EOVERFLOW);
  if(m->frame.active){if(!s->legacy||!m->frame.domain||m->frame.domain_owner!=s||m->frame.physics_only||!m->frame.prefix_done)return EBUSY;}
  else {e=ssx3_player_manager_physics_begin(m,s,&done);if(e)return e;if(!done)return EBUSY;}
  s->stage=1;
 }
 if(s->stage==1){
  e=ssx3_player_manager_domain_prepare90(m,s,&s->cutoff_ns,&done);
  if(e)return !m->domain_timing.error&&!m->domain_timing.input_terminal&&(e==EAGAIN||e==EBUSY)?e:failed(g,e);if(!done)return EAGAIN;
  s->sequence=m->domain_timing.sequence;s->world_before=world->physics_completed;
  e=ssx3_player_domain_timing_world_prepare(m,world);if(e)return failed(g,e);s->stage=2;
 }
 if(s->stage==2){
  if(m->domain_timing.cutoff_ns!=s->cutoff_ns||m->domain_timing.sequence!=s->sequence||world->physics_completed!=s->world_before)return failed(g,ESTALE);
  struct ssx3_player_step_time time;e=ssx3_player_step_time_init(&time,90);if(e)return failed(g,e);
  e=ssx3_grid_actor_physics_step(world,s,&g->world->parent.grid.world,g->world->parent.grid.world.spatial_owner,
   &g->process->rail,g->world->render,&time,&done);
  if(e)return failed(g,e);if(!done)return failed(g,EIO);
  e=ssx3_player_domain_timing_world_complete(m,world);if(e)return failed(g,e);s->stage=3;
 }
 if(s->stage==3){
  e=s->legacy?ssx3_player_manager_domain_step(m,s,90,&done):ssx3_player_manager_physics_step(m,s,&done);
  if(e)return e==EBUSY&&!m->frame.error&&!m->state3_pose_frame.error?e:failed(g,e);if(!done)return EBUSY;
  if(m->domain_timing.prepared||world->physics_completed!=s->world_before+1)return failed(g,ESTALE);
  s->stage=4;
 }
 if(s->stage==4){
  if(!s->legacy){e=ssx3_player_manager_physics_end(m,s,&done);if(e)return failed(g,e);if(!done)return EBUSY;}
  ++s->committed;s->stage=0;s->cutoff_ns=s->sequence=s->world_before=0;*completed=1;return 0;
 }
 return failed(g,EINVAL);
}
int ssx3_gameplay_schedule_step(struct ssx3_native_gameplay_state *g,int *completed)
{
 if(!completed)return EINVAL;*completed=0;int e=source(g);if(e)return e;
 if(g->schedule.running)return EBUSY;struct ssx3_native_actor_operation operation={0};
 e=ssx3_native_actor_operation_begin(g->process->callbacks->actor,&operation,NULL);if(e)return e;
 g->schedule.running=1;e=schedule_step_run(g,completed);g->schedule.running=0;
 int ended=ssx3_native_actor_operation_end(&operation);return e?e:ended;
}
int ssx3_gameplay_schedule_legacy(struct ssx3_native_gameplay_state *g,int *completed)
{
 if(!completed)return EINVAL;*completed=0;int e=source(g);if(e)return e;
 struct ssx3_gameplay_schedule *s=&g->schedule;
 if(g->update_frame.handoff_generation){
  struct ssx3_player_manager *m=g->players;
  if(s->active||s->aborting||s->starting||s->releasing||m->domain_timing.owner||
     g->update_frame.handoff_generation!=m->physics_generation||g->update_frame.stage!=6||
     g->simulation_frame.stage!=13||g->update_frame.physics_allowed)return ESTALE;
  if(!m->frame.active||!m->frame.prefix_done){
   int ready=0;e=ssx3_player_manager_domain_begin(m,s,&ready);if(e)return e;if(!ready)return EBUSY;
  }
  return ssx3_player_manager_domain_finish(m,s,completed);
 }
 if(!s->active||s->aborting)return EBUSY;if(s->error)return s->error;
 if(!s->legacy){
  if(s->stage||g->players->frame.active)return EBUSY;
  if(g->replay&&!g->replay->state&&g->players->physics_since_legacy&&
     g->replay->physical_inputs.count&&!s->recording_row)return failed(g,ESTALE);
  s->legacy=1;
 }
 if(s->stage){int done=0;e=ssx3_gameplay_schedule_step(g,&done);if(e)return e;if(!done)return EBUSY;}
 if(!g->players->frame.active||!g->players->frame.prefix_done){int ready=0;e=ssx3_player_manager_domain_begin(g->players,s,&ready);if(e)return e;if(!ready)return EBUSY;}
 e=ssx3_player_manager_domain_finish(g->players,s,completed);
 if(e&&g->players->frame.error)return failed(g,e);
 if(*completed){
  s->legacy=0;
  if(!e&&g->players->domain_timing.playback){e=ssx3_replay_timed_suffix(g);if(e)return failed(g,e);}
  if(!e&&s->recording_row){e=ssx3_native_replay_record_advance(g);if(e)return failed(g,e);}
  s->suffix_complete=!e;
 }
 return e;
}
int ssx3_gameplay_schedule_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};int e=source(g);if(e)return e;
 struct ssx3_gameplay_schedule *s=&g->schedule;if(s->running){out->pending=1;return EBUSY;}if(!s->active&&!s->starting&&!s->aborting){out->completed=1;return 0;}
 s->aborting=1;if(s->error&&!s->input_failure&&!s->retirement.operation_error)s->retirement.operation_error=s->error;
 struct ssx3_sound_cancel_outcome child={0};
 if(!s->retire_stage){e=ssx3_player_manager_frame_abort_continue(g->players,&child);
  if(child.operation_error&&!s->retirement.operation_error)s->retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!s->retirement.cleanup_error)s->retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){*out=s->retirement;out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}
  if(e&&!child.operation_error&&!child.cleanup_error&&!s->retirement.cleanup_error)s->retirement.cleanup_error=e;
  s->retire_stage=1;
 }
 if(s->retire_stage==1&&g->actor_registry->actors.physics_owner==s){child=(struct ssx3_sound_cancel_outcome){0};e=ssx3_grid_actor_physics_abort_continue(&g->actor_registry->actors,s,&child);
  if(child.operation_error&&!s->retirement.operation_error)s->retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!s->retirement.cleanup_error)s->retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){*out=s->retirement;out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}
  if(e&&!child.operation_error&&!child.cleanup_error&&!s->retirement.cleanup_error)s->retirement.cleanup_error=e;
 }
 release_recording_inputs(s);ssx3_player_effect_history_release(&s->effects);
 *out=s->retirement;out->completed=1;reset_schedule(s);return out->cleanup_error;
}
