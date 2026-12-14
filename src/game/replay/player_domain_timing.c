#include "replay/player_domain_timing.h"
#include "replay/replay_owner.h"
#include "replay/replay_timed_state.h"
#include "physics/control/input.h"
#include "player/manager/manager.h"
#include "player/manager/frame.h"
#include "player/state/owner.h"
#include "replay/player_causal_input.h"
#include "player/state/lifecycle.h"
#include "grid/actors/actor_process.h"
#include "services/process/game_loop.h"
#include "frontend/startup/owner.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "services/process/process_callbacks.h"
#include "services/process/actor.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/mesh_scene.h"
#include <errno.h>
#include <string.h>
static int source(const struct ssx3_player_manager *m)
{
 if(!m||!m->constructed||!m->gameplay||!m->gameplay->process||!m->gameplay->process->callbacks||!m->gameplay->process->callbacks->actor)return EINVAL;
 return ssx3_native_actor_is_current(m->gameplay->process->callbacks->actor)?0:EPERM;
}
static int frame(const struct ssx3_player_manager *m,const void *owner)
{
 int e=source(m);if(e)return e;
 if(!owner||!m->frame.active||!m->frame.domain||m->frame.domain_owner!=owner||m->frame.stage!=3||m->frame.paused||m->frame.pose_boundary||m->frame.count>6)return EBUSY;
 if(!m->frame_executing||!m->frame_operation||!ssx3_native_actor_operation_current(m->gameplay->process->callbacks->actor,m->frame_operation))return EBUSY;
 if(m->domain_timing.closing)return ECANCELED;
 if(m->domain_timing.owner&&(m->domain_timing.owner!=owner||m->domain_timing.generation!=m->physics_generation||m->domain_timing.epoch!=m->physics_epoch))return ESTALE;
 for(unsigned i=0;i<m->frame.count;i++)if(!ssx3_player_manager_frame_owns(m,i,m->frame.roster[i]))return EBUSY;
 return 0;
}
static int release_inputs(struct ssx3_player_manager *m)
{return m->domain_timing.inputs?ssx3_player_causal_inputs_release(m->domain_timing.inputs):0;}
static int input_result(struct ssx3_player_manager *m,int e)
{
 struct ssx3_player_causal_status status=ssx3_player_causal_inputs_status(m->domain_timing.inputs);
 int retained=status.operation_error?status.operation_error:status.cleanup_error;
 if(retained)m->domain_timing.input_terminal=1;
 return retained?retained:e;
}
static int prepare_inputs(struct ssx3_player_manager *m,uint64_t cutoff)
{return input_result(m,ssx3_player_causal_inputs_prepare(m,&m->domain_timing.inputs,cutoff));}
int ssx3_player_domain_timing_start(struct ssx3_player_manager *m,const void *owner,int *ready)
{
 if(!ready)return EINVAL;*ready=0;int e=frame(m,owner);if(e)return e;
 struct ssx3_player_domain_timing *o=&m->domain_timing;if(o->error)return o->error;if(o->input_terminal)return input_result(m,0);
 if(o->clock.active){*ready=1;return 0;}
 if(m->state3_pose_frame.stage||m->state3_pose_frame.executing||m->physics_since_legacy)return EBUSY;
 if(!o->owner){o->owner=owner;o->generation=m->physics_generation;o->epoch=m->physics_epoch;}
 if(!o->baseline_row){
  struct ssx3_native_game_loop *loop=m->gameplay->process->frontend?m->gameplay->process->frontend->game_loop:NULL;
  if(!loop||!loop->input)return ENODATA;
  e=ssx3_native_process_input_consumed_end(loop->input,&o->baseline_ns,&o->baseline_row);if(e)return e;
  if(o->owner==&m->gameplay->schedule&&(!m->gameplay->schedule.boundary_known||
     o->baseline_ns!=m->gameplay->schedule.boundary_input_end||o->baseline_row!=m->gameplay->schedule.boundary_input_row))return ESTALE;
 }
 uint64_t now=o->baseline_ns;
 e=prepare_inputs(m,now);if(e){if(!o->inputs&&e!=EAGAIN&&e!=EBUSY)o->error=e;return e;}
 e=input_result(m,ssx3_player_causal_inputs_baseline(m,o->inputs));if(e)return e;
 e=ssx3_native_fixed_clock_start(&o->clock,now,90,1);if(e)return o->error=e;
 *ready=1;return 0;
}
int ssx3_player_domain_timing_prepare(struct ssx3_player_manager *m,const void *owner,uint64_t *cutoff,int *ready)
{
 if(!cutoff||!ready)return EINVAL;*ready=0;*cutoff=0;
 int e=frame(m,owner);if(e)return e;
 struct ssx3_player_domain_timing *o=&m->domain_timing;
 if(o->error)return o->error;if(o->input_terminal)return input_result(m,0);
 if(o->clock.paused)return EBUSY;
 if(m->state3_pose_frame.stage||m->state3_pose_frame.executing)return EBUSY;
 if(o->prepared){e=ssx3_player_domain_timing_validate(m,o->cutoff_ns,o->sequence);if(e)return e;*cutoff=o->cutoff_ns;*ready=1;return 0;}
 int started=0;e=ssx3_player_domain_timing_start(m,owner,&started);if(e)return e;if(!started)return EAGAIN;
 uint64_t now;
 e=ssx3_native_fixed_clock_now(&now);if(e)return o->error=e;
 uint64_t pending;e=ssx3_native_fixed_clock_observe(&o->clock,now,&pending);if(e)return o->error=e;
 if(!pending)return EAGAIN;
 uint64_t deadline;e=ssx3_native_fixed_clock_deadline(&o->clock,&deadline);if(e)return o->error=e;
 if(m->physics_steps==UINT64_MAX||o->clock.completed==UINT64_MAX||o->clock.cancelled>=UINT64_MAX-o->clock.completed)return o->error=EOVERFLOW;
 if(!o->playback)e=prepare_inputs(m,deadline);
 if(e){if(!o->inputs&&e!=EAGAIN&&e!=EBUSY)o->error=e;return e;}
 o->cutoff_ns=deadline;o->sequence=o->clock.completed+o->clock.cancelled+1;o->expected_step=m->physics_steps+1;o->prepared=1;
 *cutoff=deadline;*ready=1;return 0;
}
int ssx3_player_domain_timing_validate(const struct ssx3_player_manager *m,uint64_t cutoff,uint64_t sequence)
{
 int e=source(m);if(e)return e;const struct ssx3_player_domain_timing *o=&m->domain_timing;
 if(o->input_terminal){struct ssx3_player_causal_status status=ssx3_player_causal_inputs_status(o->inputs);
  return status.operation_error?status.operation_error:status.cleanup_error?status.cleanup_error:EIO;}

 if(!o->owner||o->closing||!o->prepared||!o->clock.active||o->clock.paused||!m->frame.active||!m->frame.domain||m->frame.domain_owner!=o->owner||
    o->generation!=m->physics_generation||o->epoch!=m->physics_epoch||!cutoff||cutoff!=o->cutoff_ns||!sequence||sequence!=o->sequence||
    !o->expected_step||(m->physics_steps!=o->expected_step-1&&m->physics_steps!=o->expected_step))return EBUSY;
 uint64_t deadline,pending;e=ssx3_native_fixed_clock_deadline(&o->clock,&deadline);if(e)return e;
 e=ssx3_native_fixed_clock_pending(&o->clock,&pending);if(e)return e;
 if(!pending||deadline!=cutoff||o->clock.completed==UINT64_MAX||o->clock.cancelled>=UINT64_MAX-o->clock.completed||sequence!=o->clock.completed+o->clock.cancelled+1)return EBUSY;
 return o->error;
}
static int packet_roster(const struct ssx3_player_manager *m,uint32_t *roster)
{
 if(m->frame.count>6||m->player_count<0||m->player_count>6)return ERANGE;
 uint32_t order=0,seen=0;
 for(unsigned i=0;i<m->frame.count;i++){
  const struct ssx3_player *p=m->frame.roster[i];
  if(!ssx3_player_manager_frame_owns(m,i,p)||p->selection_index<0||p->selection_index>=m->player_count||
     m->players[p->selection_index]!=p||(seen&(1u<<p->selection_index)))return ESTALE;
  seen|=1u<<p->selection_index;order|=((uint32_t)p->selection_index+1u)<<(3*i);
 }
 *roster=order;return 0;
}
static int recording(const struct ssx3_native_replay *r)
{return r->state==0&&!r->input_gate_601&&!r->input_gate_602&&!r->input_capacity_stop;}
int ssx3_player_domain_channel(const struct ssx3_player_manager *m,const struct ssx3_replay_input_channel *channel,int reading)
{
 if(!m||!channel||!m->gameplay||!m->gameplay->replay)return EINVAL;
 const struct ssx3_native_replay *r=m->gameplay->replay;
 if(!r->constructed||(r->input.channels[0]!=channel&&r->input.channels[1]!=channel))return EINVAL;
 if(!recording(r))return ssx3_native_replay_input_admit90(r,channel);
 const struct ssx3_player_domain_timing *o=&m->domain_timing;
 if(!r->recording_initialized||r->recording_frame_error||r->timed_position||r->timed_request||
    r->seek||r->timeline||r->saved_restore||r->saved_frame||r->file_image||r->file_capture||
    (r->recording_pending&&!r->events)||r->control_exit_pending||r->reset_608==7||
    r->physical_inputs.read_mask||r->physical_inputs.cursor||channel->count||
    (r->physical_inputs.count&&r->physical_generation!=o->generation)||
    !o->owner||o->playback||o->owner!=m->frame.domain_owner||o->generation!=m->physics_generation||
    o->epoch!=m->physics_epoch||!m->frame.active||!m->frame.domain)return ENOTSUP;
 if(!reading)return !r->physical_writer&&!r->physical_inputs.pending_active&&!o->packet_owner?0:EBUSY;
 return r->physical_writer==o&&o->packet_owner==r&&o->packet_recording&&o->world_ready&&
  o->prepared&&r->physical_inputs.pending_active&&r->physical_inputs.pending.step==o->expected_step?0:ESTALE;
}
static int packet_begin(struct ssx3_player_manager *m,uint64_t world_step)
{
 struct ssx3_player_domain_timing *o=&m->domain_timing;struct ssx3_native_replay *r=m->gameplay->replay;
 if(!r||!r->constructed)return ENODATA;
 if(o->packet_owner||r->physical_writer||r->physical_inputs.pending_active||r->physical_inputs.read_mask)return EBUSY;
 uint32_t roster;int e=packet_roster(m,&roster);if(e)return e;
 if(o->playback){
  e=ssx3_replay_timed_inputs_begin(m->gameplay,roster,world_step);if(e)return e;
 }else if(recording(r)){
  if(!r->recording_initialized||r->recording_frame_error||r->file_capture||r->file_image||r->saved_restore||
     r->seek||r->timeline||(r->recording_pending&&!r->events)||r->control_exit_pending||r->reset_608==7||r->saved_frame||
     (r->statistics_request_60e&&!r->highlight_active))return EBUSY;
  if(!roster||o->clock.origin_ns<o->baseline_ns||o->clock.cancelled||o->expected_step!=o->sequence||
     (r->physical_inputs.count&&r->physical_generation!=o->generation))return ESTALE;
  for(unsigned i=0;i<2;i++)if(r->input.channels[i]&&r->input.channels[i]->count)return ENOTSUP;
  struct ssx3_replay_timing_step row={.epoch=o->epoch,.step=o->expected_step,.world_step=world_step,
   .paused_ns=o->clock.origin_ns-o->baseline_ns,.legacy_tick=m->tick,.roster=roster};
  uint64_t offset;e=ssx3_replay_timing_cutoff(&row,&offset);if(e)return e;
  if(o->cutoff_ns<o->baseline_ns||o->cutoff_ns-o->baseline_ns!=offset)return ESTALE;
  e=ssx3_replay_timing_begin(&r->physical_inputs,&row);if(e)return e;
  e=ssx3_native_replay_record_begin(r,o->generation);
  if(e){ssx3_replay_timing_cancel(&r->physical_inputs);return e;}
 }else{
  e=ssx3_native_replay_frame_admit90(r);if(e)return e;
 }
 o->packet_owner=r;o->packet_roster=roster;o->packet_mask=0;o->packet_recording=recording(r);
 r->physical_writer=o;return 0;
}
static int packet_validate(const struct ssx3_player_manager *m)
{
 const struct ssx3_player_domain_timing *o=&m->domain_timing;
 const struct ssx3_native_replay *r=o->packet_owner;const struct ssx3_player_step *step=&m->state3_pose_frame;
 if(!r||m->gameplay->replay!=r||!r->constructed||r->physical_writer!=o||recording(r)!=o->packet_recording||
    !step->executing||!o->prepared||!o->world_ready||step->count!=m->frame.count||
    step->stamp.owner!=o->generation||step->stamp.epoch!=o->epoch||step->stamp.step!=o->expected_step||
    step->stamp.legacy_tick!=m->tick||step->time.rate!=90)return ESTALE;
 uint32_t roster;int e=packet_roster(m,&roster);if(e)return e;
 if(roster!=o->packet_roster)return ESTALE;
 if(o->playback){
  const struct ssx3_replay_timing_stream *stream=&r->physical_inputs;
  if(o->playback!=r->timed_position||o->playback->domain!=o||!o->playback->recorded_cutoff||
     stream->cursor!=o->playback->cursor||stream->cursor>=stream->count||stream->read_mask!=o->packet_mask||
     stream->steps[stream->cursor].roster!=roster||stream->steps[stream->cursor].world_step!=o->world_expected||
     stream->steps[stream->cursor].step!=o->expected_step||stream->steps[stream->cursor].legacy_tick!=m->tick)return ESTALE;
  return 0;
 }
 if(!o->packet_recording)return ssx3_native_replay_frame_admit90(r);
 const struct ssx3_replay_timing_stream *s=&r->physical_inputs;
 if(!s->pending_active||s->written!=o->packet_mask||s->pending.roster!=roster||s->pending.epoch!=o->epoch||
    s->pending.step!=o->expected_step||s->pending.world_step!=o->world_expected||
    s->pending.paused_ns!=o->clock.origin_ns-o->baseline_ns||s->pending.legacy_tick!=m->tick)return ESTALE;
 return 0;
}
int ssx3_player_domain_packet(struct ssx3_player_manager *m,struct ssx3_player *p,struct ssx3_replay_input_record *packet)
{
 if(!p||!packet)return EINVAL;
 int e=source(m);if(e)return e;
 e=packet_validate(m);if(e)return e;
 struct ssx3_player_domain_timing *o=&m->domain_timing;
 unsigned slot=m->state3_input.index;
 if(m->state3_input.stage!=2||slot>=m->frame.count||!ssx3_player_manager_frame_owns(m,slot,p)||
    m->state3_pose_frame.roster[slot]!=p||o->packet_mask!=(1u<<slot)-1u)return ESTALE;
 if(o->playback){
  struct ssx3_player_human *human=NULL;
  e=ssx3_player_causal_human(p,&human);if(e)return e;
  struct ssx3_replay_input_record generated={0};
  if(human)e=ssx3_player_human_input_read_admit(human);
  else e=ssx3_player_read_input(p,&generated);
  if(e)return e;
  e=ssx3_replay_timing_read_input(&o->packet_owner->physical_inputs,slot,(unsigned)p->selection_index,packet);if(e)return e;
  if(!human&&(generated.first!=packet->first||generated.second!=packet->second))return EILSEQ;
 }else if(o->packet_recording){
  e=ssx3_replay_timing_record_input(&o->packet_owner->physical_inputs,slot,packet);if(e)return e;
 }
 o->packet_mask|=1u<<slot;return 0;
}
static void packet_detach(struct ssx3_player_domain_timing *o)
{
 o->packet_owner->physical_writer=NULL;o->packet_owner=NULL;
 o->packet_mask=o->packet_roster=o->packet_recording=0;
}
int ssx3_player_domain_timing_world_prepare(struct ssx3_player_manager *m,struct ssx3_grid_actor_process *world)
{
 int e=source(m);if(e)return e;struct ssx3_player_domain_timing *o=&m->domain_timing;
 e=ssx3_player_domain_timing_validate(m,o->cutoff_ns,o->sequence);if(e)return e;
 if(!world||!m->gameplay->actor_registry||world!=&m->gameplay->actor_registry->actors||world->physics_owner!=o->owner||world->physics_rate!=90||world->physics_running||world->physics_aborting||
    world->physics_error||world->physics_stage||m->state3_pose_frame.stage)return EBUSY;
 if(o->world)return EBUSY;if(world->physics_completed==UINT64_MAX)return EOVERFLOW;
 e=packet_begin(m,world->physics_completed+1);if(e)return o->error=e;
 o->world=world;o->world_expected=world->physics_completed+1;o->world_ready=0;return 0;
}
int ssx3_player_domain_timing_world_complete(struct ssx3_player_manager *m,struct ssx3_grid_actor_process *world)
{
 int e=source(m);if(e)return e;struct ssx3_player_domain_timing *o=&m->domain_timing;
 e=ssx3_player_domain_timing_validate(m,o->cutoff_ns,o->sequence);if(e)return e;
 if(!world||o->world!=world||o->world_ready||world->physics_owner!=o->owner||world->physics_rate!=90||
    world->physics_running||world->physics_aborting||world->physics_error||world->physics_stage||
    world->physics_completed!=o->world_expected||m->state3_pose_frame.stage)return EBUSY;
 o->world_ready=1;return 0;
}
int ssx3_player_domain_timing_complete(struct ssx3_player_manager *m)
{
 int e=source(m);if(e)return e;
 struct ssx3_player_domain_timing *o=&m->domain_timing;
 e=ssx3_player_domain_timing_validate(m,o->cutoff_ns,o->sequence);if(e)return e;
 const struct ssx3_player_step *step=&m->state3_pose_frame;
 if(!step->executing||step->stage!=7||step->index!=step->count||step->time.rate!=90||step->stamp.step!=o->expected_step||
    m->physics_steps!=o->expected_step||step->cutoff_ns!=o->cutoff_ns||step->deadline_sequence!=o->sequence)return EBUSY;
 if(!o->world_ready||!o->world||o->world->physics_owner!=o->owner||o->world->physics_completed!=o->world_expected||
    o->world->physics_running||o->world->physics_error||o->world->physics_stage)return EBUSY;
 e=packet_validate(m);if(e)return o->error=e;
 if(o->packet_mask!=(1u<<step->count)-1u)return o->error=ENODATA;
 struct ssx3_native_fixed_clock next=o->clock;
 e=ssx3_native_fixed_clock_complete(&next,1);if(e)return o->error=e;
 e=input_result(m,release_inputs(m));if(e)return e;
 if(o->playback){
  e=ssx3_replay_timed_inputs_end(m->gameplay,1);if(e)return o->error=e;
 }else if(o->packet_recording){
  e=ssx3_replay_timing_commit(&o->packet_owner->physical_inputs);if(e)return o->error=e;
  o->packet_owner->physical_generation=o->generation;
 }
 packet_detach(o);o->clock=next;
 o->prepared=0;o->cutoff_ns=o->sequence=o->expected_step=0;o->world=NULL;o->world_expected=0;o->world_ready=0;return 0;
}
static int boundary(struct ssx3_player_manager *m,const void *owner)
{
 int e=source(m);if(e)return e;struct ssx3_player_domain_timing *o=&m->domain_timing;
 if(o->error)return o->error;if(o->input_terminal)return input_result(m,0);
 if(!owner||o->owner!=owner||!o->clock.active||o->closing||o->prepared||o->world||m->frame.active||
    m->state3_pose_frame.stage||m->state3_pose_frame.executing||m->frame_executing||m->contact_dispatching)return EBUSY;
 if(o->generation!=m->physics_generation||o->epoch!=m->physics_epoch)return ESTALE;
 return 0;
}
int ssx3_player_domain_timing_pause(struct ssx3_player_manager *m,const void *owner,uint64_t at)
{
 int e=boundary(m,owner);if(e)return e;struct ssx3_player_domain_timing *o=&m->domain_timing;
 struct ssx3_native_fixed_clock next=o->clock;e=ssx3_native_fixed_clock_pause_at(&next,at);if(e)return o->error=e;
 uint64_t pending;e=ssx3_native_fixed_clock_pending(&next,&pending);if(e)return o->error=e;
 if(pending)return o->error=EPROTO;o->clock=next;return 0;
}
int ssx3_player_domain_timing_resume(struct ssx3_player_manager *m,const void *owner,uint64_t at)
{
 int e=boundary(m,owner);if(e)return e;struct ssx3_player_domain_timing *o=&m->domain_timing;
 e=ssx3_native_fixed_clock_resume_at(&o->clock,at);if(e)o->error=e;return e;
}
int ssx3_player_domain_timing_sync(struct ssx3_player_manager *m,const void *owner,uint64_t at)
{
 int e=boundary(m,owner);if(e)return e;struct ssx3_player_domain_timing *o=&m->domain_timing;
 if(o->playback)return o->clock.paused&&o->playback->domain==o&&!o->packet_owner?0:EBUSY;
 if(!o->clock.paused||!o->inputs)return EBUSY;
 return input_result(m,ssx3_player_causal_inputs_sync(m,o->inputs,at));
}
int ssx3_player_domain_timing_cut(struct ssx3_player_manager *m,const void *owner)
{
 int e=boundary(m,owner);if(e)return e;if(!m->domain_timing.clock.paused)return EBUSY;
 struct ssx3_menu_mesh_scene *scenes[6]={0};unsigned count=0;
 for(unsigned i=0;i<6;i++)if(m->players[i]){
  if(m->players[i]->manager_owner!=m)return ESTALE;
  struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(m->players[i]->scene_lifetime);if(!scene)continue;
  unsigned seen=0;for(unsigned j=0;j<count;j++)if(scenes[j]==scene)seen=1;
  if(!seen){if(scene->physics_history.cut==UINT64_MAX)return EOVERFLOW;scenes[count++]=scene;}
 }
 for(unsigned i=0;i<count;i++){e=ssx3_menu_scene_physics_cut(scenes[i]);if(e)return e;}
 return 0;
}
int ssx3_player_domain_timing_abort(struct ssx3_player_manager *m,const void *owner,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m)return EINVAL;
 struct ssx3_player_domain_timing *o=&m->domain_timing;
 if(!o->owner){out->completed=1;return 0;}
 int e=source(m);if(e)return e;if(owner!=o->owner||m->gameplay->schedule.running||
    (owner==&m->gameplay->schedule&&(m->gameplay->schedule.active||m->gameplay->schedule.starting)&&!m->gameplay->schedule.aborting&&!m->gameplay->schedule.releasing))return EBUSY;
 if(m->state3_pose_frame.stage||m->state3_pose_frame.executing||m->contact_dispatching)return EBUSY;
 if(o->playback){
  if(o->packet_owner&&(m->gameplay->replay!=o->packet_owner||o->packet_owner->physical_writer!=o))return ESTALE;
  e=ssx3_replay_timed_inputs_end(m->gameplay,0);if(e)return e;
  o->playback->domain=NULL;o->playback=NULL;
 }
 if(o->packet_owner){
  if(m->gameplay->replay!=o->packet_owner||o->packet_owner->physical_writer!=o)return ESTALE;
  if(o->packet_recording)ssx3_replay_timing_cancel(&o->packet_owner->physical_inputs);
  packet_detach(o);
 }
 o->closing=1;if(o->error&&!o->retirement.operation_error)o->retirement.operation_error=o->error;
 uint64_t cancelled=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_player_causal_inputs_close(&o->inputs,&child,&cancelled);
 if(child.completed){if(cancelled>UINT64_MAX-m->literal_inputs_cancelled){if(!o->retirement.cleanup_error)o->retirement.cleanup_error=EOVERFLOW;}
  else m->literal_inputs_cancelled+=cancelled;}
 if(child.operation_error&&!o->retirement.operation_error)o->retirement.operation_error=child.operation_error;
 if(child.cleanup_error&&!o->retirement.cleanup_error)o->retirement.cleanup_error=child.cleanup_error;
 *out=o->retirement;if(!child.completed){out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}
 if(e&&!child.operation_error&&!child.cleanup_error&&!o->retirement.cleanup_error)o->retirement.cleanup_error=e;
 *out=o->retirement;out->completed=1;memset(o,0,sizeof *o);return out->cleanup_error;
}
