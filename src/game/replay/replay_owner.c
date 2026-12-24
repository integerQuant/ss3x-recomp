#include "replay/replay_owner.h"
#include "replay/replay_file.h"
#include "replay/replay_snapshot.h"
#include "replay/replay_timed_state.h"
#include "replay/replay_timed_seek.h"
#include "replay/replay_saved.h"
#include "replay/replay_timeline.h"
#include "gameplay/session/owner.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "physics/control/human.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

int ssx3_native_replay_construct(struct ssx3_native_replay *owner)
{
 if(!owner)return EINVAL;
 if(owner->constructed)return EBUSY;
 owner->timed_position=NULL;owner->timed_request=NULL;owner->timed_return=NULL;
 owner->physical_inputs=(struct ssx3_replay_timing_stream){0};
 owner->physical_writer=NULL;owner->physical_generation=owner->resume_epoch=0;owner->resume_tick=0;
 ssx3_replay_frames_construct(&owner->frames);
 ssx3_replay_input_history_construct(&owner->input);
 owner->recording_load_attempted=owner->recording_initialized=0;owner->recording_load_error=0;
 owner->events=NULL;owner->recording_pending=owner->recording_recycle_cursor=NULL;owner->recording_frame_error=0;owner->recording_keyframe_interval=0;
 owner->state=15;owner->input_gate_601=owner->input_gate_602=owner->input_capacity_stop=0;
 owner->input_stop_delay=0;owner->player_borrowers=0;owner->control_exit_pending=0;
 owner->reset_1c=owner->reset_24=owner->reset_3a8=owner->reset_3c4=owner->reset_3c8=owner->reset_480=owner->reset_608=owner->reset_610=owner->reset_614=owner->reset_618=0;
 owner->reset_20=owner->reset_60f=owner->frame_flag_600=0;memset(owner->reset_61c_660,0,sizeof owner->reset_61c_660);
 owner->checkpoint_mask[0]=owner->checkpoint_mask[1]=0;
 memset(owner->statistics,0,sizeof owner->statistics);
 owner->statistics[0].index=owner->statistics[1].index=-1;
 owner->statistics_gate_60c=owner->statistics_gate_60d=owner->statistics_request_60e=0;
 owner->statistics_limit=0;owner->highlight_score=owner->highlight_cost=0;owner->highlight_active=NULL;
 owner->file_capture=NULL;owner->file_image=NULL;owner->file_publish_error=0;owner->file_publish_wait=0;owner->saved_frame=NULL;owner->saved_restore=NULL;owner->seek=NULL;owner->selected_frame=NULL;owner->timeline=NULL;owner->timeline_observer=NULL;owner->timeline_observer_context=NULL;owner->constructed=1;return 0;
}
static int replay_release_frame(struct ssx3_native_replay *r,struct ssx3_replay_frame *f)
{
 if(f->reference_borrowers||f->reference_owner||r->physical_writer||r->physical_inputs.pending_active||r->physical_inputs.read_mask)return EBUSY;
 uint32_t tick=(uint32_t)f->tick;
 int e=ssx3_replay_frame_reset_metadata(f);if(e)return e;
 ssx3_replay_timing_forget(&r->physical_inputs,tick);
 if(r->timed_request==f)r->timed_request=NULL;
 if(r->highlight_active==f)r->highlight_active=NULL;if(r->selected_frame==f)r->selected_frame=NULL;
 ssx3_replay_frame_list_remove(&r->frames.recorded,f);
 ssx3_replay_frame_list_append(&r->frames.available,f);return 0;
}
static int retained_transition(const struct ssx3_native_replay *r,const struct ssx3_replay_frame *f)
{
 if(f->timing!=SSX3_FRAME_SPLIT)return 0;
 if(r->highlight_active==f||r->statistics[0].frame==f||r->statistics[1].frame==f)return 1;
 const struct ssx3_replay_timing_stream *s=&r->physical_inputs;
 if(s->checkpoint_count>SSX3_INPUT_CHECKPOINTS)return 1;
 for(unsigned i=0;i<s->checkpoint_count;i++){
  if(s->checkpoints[i].tick!=(uint32_t)f->tick)continue;
  int required=0;
  return !i||ssx3_replay_timing_anchor(s,s->checkpoints[i].index,&required)||required;
 }
 return 1;
}
static int replay_prune_frames(struct ssx3_native_replay *r)
{
 for(struct ssx3_replay_frame *f=r->frames.recorded.first;f;){struct ssx3_replay_frame *next=f->next;
  if(!f->flags&&!retained_transition(r,f)){int e=replay_release_frame(r,f);if(e)return e;}f=next;}
 return 0;
}
static int recycle_candidate(struct ssx3_native_replay *r,struct ssx3_replay_frame **out)
{
 struct ssx3_replay_frame *cursor=r->recording_recycle_cursor;
 if(cursor){struct ssx3_replay_frame *p=r->frames.recorded.first;while(p&&p!=cursor)p=p->next;if(!p)return ENOTSUP;}
 for(unsigned pass=0;pass<2;pass++){
  if(!cursor)cursor=r->frames.recorded.first;
  while(cursor&&cursor->next&&cursor->next->next){struct ssx3_replay_frame *candidate=cursor->next;
   if(!(candidate->flags&0xffff0000u)&&!retained_transition(r,candidate)){*out=candidate;return 0;}
   cursor=candidate;
  }
  cursor=r->frames.recorded.first;
 }
 return ENOSPC;
}
static int replay_recycle_frame(struct ssx3_native_replay *r)
{
 struct ssx3_replay_frame *candidate=NULL;int e=recycle_candidate(r,&candidate);if(e)return e;
 r->recording_recycle_cursor=candidate->next;return replay_release_frame(r,candidate);
}
struct ssx3_replay_event_stage {
 struct ssx3_replay_frame frame,*highlight;
 struct ssx3_replay_statistic statistics[2];
 uint32_t masks[2];
 struct {struct ssx3_replay_frame *frame;uint32_t flags;int32_t weights[2];} saved[SSX3_INPUT_CHECKPOINTS];
 unsigned saved_count;
 uint64_t epoch,generation;
 size_t start;
 uint32_t legacy_tick,roster;
 uint8_t request,after_suffix;
};
static struct ssx3_replay_frame *event_frame(struct ssx3_native_replay *r)
{return r->events?&r->events->frame:r->frames.recorded.last;}
static struct ssx3_replay_frame *event_next(struct ssx3_native_replay *r,struct ssx3_replay_frame *f)
{return f==r->frames.recorded.last&&r->events?&r->events->frame:f->next;}
static int open_events(struct ssx3_native_replay *r,const struct ssx3_replay_timing_step *next,
 uint64_t generation,size_t start,uint32_t tick,int required)
{
 struct ssx3_replay_event_stage *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 ssx3_replay_frame_initialize(&o->frame);
 int e=ssx3_replay_frame_allocate(&o->frame,SSX3_REPLAY_TIMED_FRAME_CAPACITY);
 if(e){free(o);return e;}
 o->frame.tick=(int32_t)tick;
 o->frame.flags=required||!o->frame.tick||(r->recording_keyframe_interval&&o->frame.tick%r->recording_keyframe_interval==0);
 o->start=start;o->generation=generation;o->epoch=next->epoch;o->legacy_tick=next->legacy_tick;o->roster=next->roster;
 o->highlight=r->highlight_active;o->request=r->statistics_request_60e;
 memcpy(o->masks,r->checkpoint_mask,sizeof o->masks);
 memcpy(o->statistics,r->statistics,sizeof o->statistics);
 for(struct ssx3_replay_frame *f=r->frames.recorded.first;f;f=f->next){
  if(o->saved_count==SSX3_INPUT_CHECKPOINTS){ssx3_replay_frame_close(&o->frame);free(o);return EILSEQ;}
  unsigned i=o->saved_count++;
  o->saved[i].frame=f;o->saved[i].flags=f->flags;
  o->saved[i].weights[0]=f->offsets[0];o->saved[i].weights[1]=f->offsets[1];
 }
 if(o->saved_count!=r->frames.recorded.count){ssx3_replay_frame_close(&o->frame);free(o);return EILSEQ;}
 r->events=o;r->recording_pending=&o->frame;return 0;
}
int ssx3_native_replay_record_begin(struct ssx3_native_replay *r,uint64_t generation)
{
 if(!r||!r->constructed||!r->recording_initialized||!generation)return EINVAL;
 struct ssx3_replay_timing_stream *s=&r->physical_inputs;
 if(!s->pending_active||s->written||s->cursor||s->read_mask||!s->steps||s->count>=s->capacity||
    r->physical_writer||r->recording_frame_error||r->frames.frame_count!=SSX3_INPUT_CHECKPOINTS||
    r->frames.recorded.count!=s->checkpoint_count||r->reset_3c4!=r->reset_3c8)return ESTALE;
 if(r->reset_3c4>=INT32_MAX)return ERANGE;
 const struct ssx3_replay_timing_step *next=&s->pending;
 struct ssx3_replay_event_stage *o=r->events;
 if(o)return r->recording_pending==&o->frame&&o->epoch==next->epoch&&o->roster==next->roster&&
    o->legacy_tick==next->legacy_tick&&o->generation==generation&&o->frame.tick==(int32_t)r->reset_3c4?0:ESTALE;
 if(r->recording_pending)return EBUSY;
 const struct ssx3_replay_timing_step *prior=s->count?s->steps+s->count-1:NULL;
 int required=!prior||prior->epoch!=next->epoch||prior->roster!=next->roster;
 if(prior&&prior->epoch==next->epoch&&prior->legacy_tick==next->legacy_tick&&required)return EILSEQ;
 if(!required&&r->reset_3c4%60)return 0;
 return open_events(r,next,generation,s->count,r->reset_3c4,required);
}
int ssx3_native_replay_record_finish(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->replay||!g->players)return EINVAL;
 if(g->schedule.finishing==SSX3_FINISH_ROW){
  if(!g->replay->input_gate_602||!g->state_service.current_present||g->state_service.current!=5||
     !g->state_five.active||g->state_service.entry_incomplete)return ESTALE;
 }else if(g->state_service.pending!=5)return EINVAL;
 struct ssx3_native_replay *r=g->replay;
 struct ssx3_gameplay_schedule *schedule=&g->schedule;
 struct ssx3_replay_timing_stream *s=&r->physical_inputs;
 if(!r->constructed||!r->recording_initialized||r->state||!schedule->active||!schedule->row_active||
    !schedule->suffix_complete||!schedule->recording_row||r->physical_writer||s->pending_active||s->read_mask||s->cursor||
    !s->steps||!s->count||s->count>s->capacity||s->checkpoint_count>SSX3_INPUT_CHECKPOINTS||
    r->physical_generation!=g->players->physics_generation||!r->reset_3c8||r->reset_3c8>INT32_MAX||
    r->reset_3c4!=r->reset_3c8)return ESTALE;
 uint32_t tick=r->reset_3c8-1;
 if(!r->events){
  if(r->recording_pending||schedule->checkpoint_due)return ESTALE;
  if(s->checkpoint_count&&s->checkpoints[s->checkpoint_count-1].index==s->count-1)
   return s->checkpoints[s->checkpoint_count-1].tick==tick?0:ESTALE;
  const struct ssx3_replay_timing_step *last=s->steps+s->count-1;
  size_t start=s->count-1;
  while(start&&s->steps[start-1].epoch==last->epoch&&s->steps[start-1].legacy_tick==last->legacy_tick)--start;
  int e=open_events(r,last,r->physical_generation,start,tick,1);if(e)return e;
  r->events->after_suffix=1;schedule->checkpoint_tick=tick;schedule->checkpoint_due=1;
 }
 if(r->recording_pending!=&r->events->frame||!schedule->checkpoint_due||schedule->checkpoint_tick!=tick)return ESTALE;
 r->events->frame.flags|=1u;
 return 0;
}
static int cancel_events(struct ssx3_native_replay *r)
{
 struct ssx3_replay_event_stage *o=r->events;
 if(r->physical_writer||r->physical_inputs.pending_active)return EBUSY;
 if(r->recording_pending!=&o->frame||r->physical_inputs.count<o->start)return ESTALE;
 uint32_t tick=(uint32_t)o->frame.tick;
 int e=ssx3_replay_frame_close(&o->frame);if(e)return e;
 if(!o->after_suffix){
  r->reset_3c4=r->reset_3c8=tick;r->physical_inputs.count=o->start;
  if(!o->start)r->physical_generation=0;
 }
 r->highlight_active=o->highlight;r->statistics_request_60e=o->request;
 memcpy(r->checkpoint_mask,o->masks,sizeof o->masks);
 memcpy(r->statistics,o->statistics,sizeof o->statistics);
 for(unsigned i=0;i<o->saved_count;i++){
  struct ssx3_replay_frame *f=o->saved[i].frame;
  f->flags=o->saved[i].flags;f->offsets[0]=o->saved[i].weights[0];f->offsets[1]=o->saved[i].weights[1];
 }
 r->events=NULL;r->recording_pending=NULL;free(o);return 0;
}
int ssx3_native_replay_record_suffix(struct ssx3_native_gameplay_state *g,uint64_t elapsed,uint64_t row,
 const struct ssx3_player_causal_replay_image *image,const struct ssx3_grid_timing_image *grid)
{
 if(!g||!g->replay||!grid||!grid->bodies||!image)return EINVAL;
 struct ssx3_native_replay *r=g->replay;
 if(!r->constructed||!r->recording_initialized||r->frames.frame_count!=SSX3_INPUT_CHECKPOINTS||
    r->physical_writer||!r->events||r->recording_pending!=&r->events->frame||r->file_capture||r->saved_frame||r->seek||r->timeline||r->recording_frame_error)return EBUSY;
 int e=ssx3_replay_frames_can_close(&r->frames);if(e)return e;
 struct ssx3_replay_timing_stream *s=&r->physical_inputs;
 if(!s->count||!s->steps||s->count>s->capacity||s->checkpoint_count>SSX3_INPUT_CHECKPOINTS||
    r->frames.recorded.count!=s->checkpoint_count||r->frames.available.count+s->checkpoint_count!=SSX3_INPUT_CHECKPOINTS)return ESTALE;
 if(s->pending_active||s->read_mask||s->cursor)return EBUSY;
 struct ssx3_replay_timing_stream staged=*s;staged.checkpoint_count=0;
 struct ssx3_replay_frame *candidate=NULL;unsigned i=0,pruning=0;
 for(struct ssx3_replay_frame *f=r->frames.recorded.first;f;f=f->next){
  e=ssx3_replay_timed_state_validate(f,s,i++);if(e)return e;
  if(!f->flags&&!retained_transition(r,f))pruning=1;
 }
 if(i!=s->checkpoint_count)return ESTALE;
 if(!pruning&&!r->frames.available.first){e=recycle_candidate(r,&candidate);if(e)return e;}
 i=0;
 for(struct ssx3_replay_frame *f=r->frames.recorded.first;f;f=f->next,i++)
  if((f->flags||retained_transition(r,f))&&f!=candidate)staged.checkpoints[staged.checkpoint_count++]=s->checkpoints[i];
 int32_t tick;memcpy(&tick,&g->schedule.checkpoint_tick,sizeof tick);
 int required=0;e=ssx3_replay_timing_anchor(s,s->count-1,&required);if(e)return e;
 if(tick<0||(!required&&tick%60&&g->state_service.pending!=5&&g->schedule.finishing!=SSX3_FINISH_ROW))return ERANGE;
 struct ssx3_replay_event_stage *o=r->events;
 struct ssx3_replay_frame *next=&o->frame;
 const struct ssx3_replay_timing_step *last=s->steps+s->count-1;
 if(next->tick!=tick||o->start>=s->count||o->generation!=r->physical_generation||
    o->epoch!=last->epoch||o->legacy_tick!=last->legacy_tick||o->roster!=last->roster)return ESTALE;
 e=ssx3_replay_frame_rewind_write(next);if(e)return e;
 next->timing=SSX3_FRAME_STANDARD;
 e=ssx3_replay_timed_state_write(g,next,last);
 if(!e)e=ssx3_replay_timing_capture_world(&staged,(uint32_t)tick,elapsed,row,image,grid);
 if(e)return e;
 e=ssx3_replay_timing_layout(&staged,r->reset_3c8);
 if(!e){
  if(candidate){r->recording_recycle_cursor=candidate->next;e=replay_release_frame(r,candidate);}
  else e=replay_prune_frames(r);
 }
 if(e){ssx3_replay_timing_forget(&staged,(uint32_t)tick);return e;}
 struct ssx3_replay_frame *slot=ssx3_replay_frame_list_pop(&r->frames.available);
 ssx3_replay_frame_close(slot);*slot=*next;
 for(unsigned j=0;j<2;j++)if(r->statistics[j].frame==next)r->statistics[j].frame=slot;
 if(r->highlight_active==next)r->highlight_active=slot;
 r->events=NULL;r->recording_pending=NULL;free(o);
 s->checkpoints[s->checkpoint_count++]=staged.checkpoints[staged.checkpoint_count-1];
 ssx3_replay_frame_list_append(&r->frames.recorded,slot);return 0;
}
int ssx3_native_replay_frame_abort_continue(struct ssx3_native_replay *r,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!r||!r->constructed)return EINVAL;
 out->operation_error=r->recording_frame_error;
 if(r->timed_return&&!r->saved_frame){int e=ssx3_replay_timed_return_close(r);if(e)return e;}
 if(r->events){int e=cancel_events(r);if(e)return e;}
 if(r->recording_pending){int error=ssx3_replay_frame_reset_metadata(r->recording_pending);if(error)return error;
  ssx3_replay_frame_list_append(&r->frames.available,r->recording_pending);r->recording_pending=NULL;}
 r->recording_frame_error=0;out->completed=1;return 0;
}
int ssx3_native_replay_frame_abort(struct ssx3_native_replay *r)
{
 struct ssx3_sound_cancel_outcome out={0};int error=ssx3_native_replay_frame_abort_continue(r,&out);
 return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):error;
}
int ssx3_native_replay_human_channel(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g,unsigned index,struct ssx3_replay_input_channel **out)
{
 if(!r||!g||g->replay!=r||!g->players||!out||index>=2||g->players->human_count<0||g->players->human_count>2)return EINVAL;
 *out=NULL;if(index>=(unsigned)g->players->human_count)return 0;
 struct ssx3_player_human *h=g->players->owned_humans[index];if(!h||&h->player!=g->players->humans[index]||h->replay_input_owner!=&r->input||!h->replay_input)return ENODATA;
 if(h->replay_input!=r->input.channels[0]&&h->replay_input!=r->input.channels[1])return EINVAL;*out=h->replay_input;return 0;
}
int ssx3_native_replay_record_entry(struct ssx3_native_replay *r,int32_t humans,int commit)
{
 if(!r||!r->constructed||(commit!=0&&commit!=1))return EINVAL;
 if(r->recording_load_error)return r->recording_load_error;
 if(r->recording_frame_error)return r->recording_frame_error;
 if(r->state!=12||!r->recording_initialized||humans<1||humans>2||
    r->input_gate_601||r->input_gate_602||r->input_capacity_stop||r->input_stop_delay||
    r->reset_608||r->statistics_request_60e||r->control_exit_pending)return ENOTSUP;
 const struct ssx3_replay_timing_stream *s=&r->physical_inputs;
 if(r->physical_writer||s->pending_active||s->read_mask||r->recording_pending||r->events||r->file_capture||
    r->file_image||r->file_publish_wait||r->timeline||r->seek||r->saved_restore||r->saved_frame||
    r->timed_position||r->timed_request||r->timed_return||r->resume_epoch)return EBUSY;
 const struct ssx3_replay_frames *frames=&r->frames;
 if(r->physical_generation||s->count||s->cursor||s->checkpoint_count||r->reset_3c4||r->reset_3c8||
    r->selected_frame||r->highlight_active||r->recording_recycle_cursor||r->recording_mode!=(humans==1?3:0)||
    frames->frame_count!=SSX3_INPUT_CHECKPOINTS||frames->available.count!=SSX3_INPUT_CHECKPOINTS||
    frames->recorded.count||frames->recorded.first||frames->recorded.last)return ESTALE;
 int e=ssx3_replay_frames_can_close(frames);if(e)return e;
 const struct ssx3_replay_frame *f=frames->available.first,*previous=NULL;
 for(unsigned i=0;i<SSX3_INPUT_CHECKPOINTS;i++){
  if(f!=frames->frame+i||f->previous!=previous||!f->payload||f->capacity!=frames->frame_capacity||
     f->bytes||f->borrowed_bytes||f->timed_source||f->timing!=SSX3_FRAME_STANDARD)return ESTALE;
  previous=f;f=f->next;
 }
 if(f||previous!=frames->available.last)return ESTALE;
 int32_t channels=0;
 for(unsigned i=0;i<2;i++){
  if(r->statistics[i].frame||r->checkpoint_mask[i])return ESTALE;
  const struct ssx3_replay_input_channel *c=r->input.channels[i];if(!c)continue;
  if(!c->records||c->count||c->cursor||c->remaining)return ESTALE;
  ++channels;
 }
 if(channels<humans)return ENODATA;
 if(commit)r->state=0;
 return 0;
}
int ssx3_native_replay_frame_admit90(const struct ssx3_native_replay *r)
{
 if(!r||!r->constructed)return EINVAL;
 if(r->recording_frame_error)return r->recording_frame_error;
 if(r->timed_position||r->timed_request||r->recording_pending||r->seek||r->timeline||r->control_exit_pending||r->saved_restore||r->file_capture)return ENOTSUP;
 if(r->state==14||r->state==15)return 0;
 if(r->reset_608==7)return ENOTSUP;
 if(r->state==11||r->state==12){
  if(!r->recording_initialized||r->input_gate_601||r->input_gate_602||r->input_capacity_stop||
     r->physical_inputs.count||r->physical_inputs.pending_active||r->physical_inputs.read_mask||
     r->physical_generation||r->events||r->saved_frame||r->reset_3c4||r->reset_3c8||
     r->resume_epoch||r->timed_return||r->file_image||r->statistics_request_60e)return ENOTSUP;
  return 0;
 }
 if(r->state==10||r->state==13)return 0;
 if(r->state==0&&r->input_gate_602&&r->input_gate_601&&!r->saved_frame)return 0;
 return ENOTSUP;
}
static int recorded_group(const struct ssx3_native_gameplay_state *g,uint32_t tick,size_t count)
{
 const struct ssx3_native_replay *r=g->replay;
 const struct ssx3_player_manager *m=g->players;
 const struct ssx3_replay_timing_stream *s=&r->physical_inputs;
 if(!m||!g->actor_registry||!g->schedule.active||!g->schedule.row_active||g->schedule.aborting||
    g->schedule.releasing||g->schedule.running||g->schedule.stage||!count||
    m->domain_timing.owner!=&g->schedule||!m->domain_timing.clock.paused||m->domain_timing.playback||
    m->domain_timing.generation!=r->physical_generation||m->domain_timing.prepared||
    r->timed_position||r->timed_request||r->physical_writer||(r->recording_pending&&!r->events)||r->file_capture||
    r->file_image||r->seek||r->timeline||r->saved_frame||r->saved_restore||r->reset_608||
    (r->statistics_request_60e&&!r->highlight_active)||r->control_exit_pending||!r->recording_initialized||
    s->read_mask||s->pending_active||s->cursor||!s->steps||!s->count||s->count>s->capacity||
    r->frames.recorded.count!=s->checkpoint_count)return ENOTSUP;
 const struct ssx3_replay_timing_step *last=s->steps+s->count-1;
 if(last->step!=g->schedule.committed||m->physics_epoch!=m->domain_timing.epoch||
    m->physics_generation!=r->physical_generation||r->reset_3c4!=r->reset_3c8||r->reset_3c4>=INT32_MAX)return ESTALE;
 return ssx3_replay_timing_group(s,m->physics_epoch,tick,m->physics_steps,
  g->actor_registry->actors.physics_completed,count);
}
static int recorded_row(const struct ssx3_native_gameplay_state *g)
{
 return g->players?recorded_group(g,g->players->tick,g->players->physics_since_legacy):ENODATA;
}
int ssx3_native_replay_finish_admit(const struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->replay||!g->players||!g->actor_registry)return EINVAL;
 const struct ssx3_native_replay *r=g->replay;
 const struct ssx3_gameplay_schedule *s=&g->schedule;
 const struct ssx3_player_manager *m=g->players;
 if(!r->constructed||!r->recording_initialized||r->state||r->input_gate_601||r->input_gate_602||r->input_capacity_stop||
    r->recording_frame_error||r->resume_epoch||s->finishing||!s->active||!s->row_active||s->suffix_complete||
    s->legacy||m->frame.active||g->actor_registry->actors.physics_owner!=s)return ENOTSUP;
 if(m->physics_since_legacy)return recorded_row(g);
 if(s->recording_row||s->checkpoint_due||s->held_inputs||s->running||s->stage||s->aborting||s->releasing||
    m->domain_timing.owner!=s||m->domain_timing.playback||!m->domain_timing.clock.paused||m->domain_timing.prepared||
    r->physical_writer||r->events||r->recording_pending||r->file_capture||r->file_image||r->saved_frame||r->seek||
    r->timeline||r->timed_position||r->timed_request||r->physical_generation!=m->physics_generation||
    r->reset_3c4!=r->reset_3c8||r->physical_inputs.cursor||r->frames.recorded.count!=r->physical_inputs.checkpoint_count)return ESTALE;
 return ssx3_replay_timing_layout(&r->physical_inputs,r->reset_3c8);
}
int ssx3_native_replay_record_stop(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->players||!g->replay)return EINVAL;
 struct ssx3_native_replay *r=g->replay;
 if(!r->constructed||r->state||!r->input_gate_602||r->input_gate_601||r->saved_frame||r->physical_writer||
    r->recording_pending||r->events||r->file_capture||r->seek||r->timeline||r->recording_frame_error)return EBUSY;
 struct ssx3_replay_timing_stream *stream=&r->physical_inputs;
 int e=ssx3_replay_timing_layout(stream,r->reset_3c8);if(e)return e;
 unsigned index=stream->checkpoint_count-1;
 struct ssx3_replay_frame *last=r->frames.recorded.last;
 if(!last||stream->cursor||(g->schedule.finishing!=SSX3_FINISH_EMPTY&&stream->checkpoints[index].index!=stream->count-1)||
    r->reset_3c4!=r->reset_3c8||r->frames.recorded.count!=stream->checkpoint_count)return ESTALE;
 e=ssx3_replay_timed_state_validate(last,stream,index);if(e)return e;
 if(g->players->human_count==1)r->highlight_active=NULL;
 ssx3_native_replay_release_statistics(r);last->flags|=1u;
 e=replay_prune_frames(r);if(e)return r->recording_frame_error=e;
 r->state=13;return 0;
}
int ssx3_native_replay_record_advance(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->replay||!g->players)return EINVAL;
 struct ssx3_native_replay *r=g->replay;
 struct ssx3_gameplay_schedule *o=&g->schedule;
 struct ssx3_replay_timing_stream *s=&r->physical_inputs;
 if(!o->active||!o->row_active||!o->recording_row||o->suffix_complete||!o->recording_steps||
    o->recording_steps!=s->count||s->count>s->capacity||!s->steps||s->pending_active||s->cursor||
    s->steps[s->count-1].legacy_tick+1u!=g->players->tick||g->players->physics_since_legacy||
    r->state||r->physical_writer||r->reset_3c4!=o->checkpoint_tick||r->reset_3c8!=o->checkpoint_tick||
    !!r->input_gate_602!=(o->finishing==SSX3_FINISH_ROW))return ESTALE;
 ++r->reset_3c4;++r->reset_3c8;return 0;
}
int ssx3_native_replay_frame(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g)
{
 if(!r||!r->constructed)return EINVAL;
 if(g&&g->replay!=r)return EINVAL;
 if(r->state==14||r->state==15)return 0;
 if(g&&(g->update_frame.handoff_generation||(g->actor_registry&&g->actor_registry->actors.physics_rate)||(g->players&&g->players->domain_timing.owner))){
  if(r->timed_position&&g->players&&g->schedule.active&&!g->update_frame.handoff_generation&&g->players->domain_timing.playback==r->timed_position&&
     r->timed_position->domain==&g->players->domain_timing){
   return ssx3_replay_timed_frame(g);
  }else if(!r->state&&!r->input_gate_601&&!r->input_capacity_stop&&
     (!r->input_gate_602||g->schedule.finishing==SSX3_FINISH_ROW)){
   int admission=recorded_row(g);if(admission)return admission;
   if(g->schedule.recording_row)return g->schedule.recording_steps==r->physical_inputs.count&&
    g->schedule.checkpoint_tick==r->reset_3c4?0:ESTALE;
  }else if(g->schedule.finishing==SSX3_FINISH_EMPTY&&r->input_gate_602&&!r->state){
   return ssx3_native_replay_record_stop(g);
  }else {int admission=ssx3_native_replay_frame_admit90(r);if(admission)return admission;}
 }
 if(r->timed_position&&!r->timeline){
  if(r->timed_position->domain)return ESTALE;
  if(r->timed_position->stop_requested)return 0;
  if(r->state==0||r->state==11||r->state==12)return ENOTSUP;
  if(!r->timed_position->transition&&(r->state==1||r->state==2||r->state==4)&&r->reset_480!=r->reset_3c8&&
     !(r->reset_608>=1&&r->reset_608<=4))return 0;
 }
 if(r->recording_frame_error)return r->recording_frame_error;
 if(r->recording_pending&&(!r->events||!g||!g->schedule.active||r->state))return EBUSY;
 if((r->seek&&!r->timeline)||r->control_exit_pending)return EBUSY;
 if(!r->timeline){
  if(r->input_stop_delay>0)--r->input_stop_delay;r->frame_flag_600=0;
  if(r->reset_608==7)r->state=3;
  if(r->state!=3&&r->state!=4)r->reset_20=0;
  if(r->state==11){r->state=12;return 0;}
  if(r->state==12&&g&&g->schedule.active)return 0;
  if(r->state==4||r->state==5||r->state==6||r->state==7){r->state=3;return 0;}
  if(r->state==10||r->state==13)return 0;
 }
 if(r->timeline||r->state==1||r->state==2||r->state==3||r->state==8||r->state==9){
  int e=ssx3_native_replay_timeline_frame(r,g);if(e)return e;if(r->timeline)return EBUSY;
  if(r->state!=0)return 0;
 }
 if(r->timed_position)return ENOTSUP;
 if(r->state!=0&&r->state!=12)return EINVAL;if(!g||!g->players)return ENODATA;
 if(r->resume_epoch)return !r->state&&!g->schedule.active?0:ESTALE;
 if(r->physical_inputs.count&&!g->schedule.active){
  if(!r->state&&r->input_gate_602&&!r->input_gate_601&&!r->saved_frame&&!r->physical_writer&&!r->events){
   return ssx3_native_replay_record_stop(g);
  }
  if(!r->state&&r->statistics_request_60e&&r->highlight_active&&!r->input_gate_601&&!r->input_gate_602&&
     r->highlight_active->timing==SSX3_FRAME_SPLIT&&!r->saved_frame&&!r->physical_writer&&!r->events)
   return ssx3_native_replay_timeline_begin(r,g,r->highlight_active,1,0,2);
  return ENOTSUP;
 }
 r->state=0;if(r->saved_frame)return EBUSY;
 if(r->input_gate_602&&g->schedule.finishing!=SSX3_FINISH_ROW){if(r->input_gate_601)return 0;
  if(g->players->human_count==1)r->highlight_active=NULL;ssx3_native_replay_release_statistics(r);
  int e=replay_prune_frames(r);if(e)return r->recording_frame_error=e;
  if(!r->frames.available.first){e=replay_recycle_frame(r);if(e)return r->recording_frame_error=e;}
  struct ssx3_replay_frame *f=ssx3_replay_frame_list_pop(&r->frames.available);r->recording_pending=f;
  e=ssx3_replay_frame_reset_metadata(f);if(e)return r->recording_frame_error=e;f->flags=1;
  e=ssx3_replay_snapshot_write(g,f);if(e)return r->recording_frame_error=e;
  memcpy(&f->tick,&r->reset_3c4,4);ssx3_replay_frame_list_append(&r->frames.recorded,f);r->recording_pending=NULL;r->state=13;return 0;
 }
 if(r->statistics_request_60e&&!g->schedule.active)return ssx3_native_replay_timeline_begin(r,g,r->highlight_active,1,0,2);
 if(!r->input_capacity_stop){int32_t tick;memcpy(&tick,&r->reset_3c4,4);
  int required=0;
  if(g->schedule.active){
   int e=ssx3_replay_timing_anchor(&r->physical_inputs,r->physical_inputs.count-1,&required);
   if(e)return r->recording_frame_error=e;
   if(!!r->events!=(required||tick%60==0))return r->recording_frame_error=ESTALE;
   if(!g->schedule.row_active||g->schedule.checkpoint_due)return EBUSY;
   g->schedule.checkpoint_due=required||tick%60==0;g->schedule.checkpoint_tick=(uint32_t)tick;
   g->schedule.recording_steps=r->physical_inputs.count;g->schedule.recording_row=1;return 0;
  }
  if(tick%60==0){int e=replay_prune_frames(r);if(e)return r->recording_frame_error=e;
   if(!r->frames.available.first){e=replay_recycle_frame(r);if(e)return r->recording_frame_error=e;}
   struct ssx3_replay_frame *f=ssx3_replay_frame_list_pop(&r->frames.available);r->recording_pending=f;
   e=ssx3_replay_frame_reset_metadata(f);if(e)return r->recording_frame_error=e;
   if(tick==INT32_MIN&&r->recording_keyframe_interval==-1)return r->recording_frame_error=ERANGE;
   f->flags=(tick==0||(r->recording_keyframe_interval&&tick%r->recording_keyframe_interval==0))?1u:0u;
   e=ssx3_replay_snapshot_write(g,f);if(e)return r->recording_frame_error=e;
   f->tick=tick;ssx3_replay_frame_list_append(&r->frames.recorded,f);r->recording_pending=NULL;
  }
  ++r->reset_3c8;
 }
 ++r->reset_3c4;return 0;
}

static int release_playback_frames(struct ssx3_native_replay *r)
{
 int e=ssx3_replay_frames_can_close_after_loan(&r->frames,r->timed_position?&r->timed_position->loan:NULL);if(e)return e;
 e=ssx3_replay_timed_state_close(&r->timed_position);if(e)return e;r->timed_request=NULL;
 e=ssx3_replay_timed_return_close(r);if(e)return e;
 return ssx3_replay_frames_can_close(&r->frames);
}
static int reset_live_recording(struct ssx3_native_gameplay_state *g,int challenge)
{
 if(!g||!g->players||!g->replay)return EINVAL;
 struct ssx3_native_replay *r=g->replay;
 struct ssx3_gameplay_schedule *s=&g->schedule;
 const struct ssx3_replay_event_stage *o=r->events;
 if(!o&&s->checkpoint_due)return ESTALE;
 if(o){
  if(!r->constructed||r->state||r->input_gate_601||r->input_gate_602||r->input_capacity_stop||
     r->timed_return||r->resume_epoch||r->statistics_gate_60c||s->legacy||s->finishing||o->after_suffix)return EBUSY;
  if(!challenge&&(g->state_service.current!=11||g->state_service.previous!=4||
     g->state_service.course_entry_stage!=4||s->suffix_complete))return EBUSY;
  if(r->recording_frame_error)return r->recording_frame_error;
  unsigned finished=!!s->suffix_complete;
  if(!!s->checkpoint_due!=finished||!!s->recording_row!=finished)return EBUSY;
  if(o->start>=r->physical_inputs.count)return ESTALE;
  size_t count=r->physical_inputs.count-o->start;
  if(finished){
   if(g->players->physics_since_legacy||s->recording_steps!=r->physical_inputs.count||
      s->checkpoint_tick!=(uint32_t)o->frame.tick)return ESTALE;
  }else if(count!=g->players->physics_since_legacy)return ESTALE;
  uint32_t tick=g->players->tick-finished;
  int e=recorded_group(g,tick,count);if(e)return e;
  if(o->generation!=r->physical_generation||o->epoch!=g->players->physics_epoch||
     o->legacy_tick!=tick||(uint32_t)o->frame.tick+finished!=r->reset_3c4)return ESTALE;
  e=cancel_events(r);if(e)return e;
  s->checkpoint_due=0;
 }
 return ssx3_native_replay_reset_recording(r,g->players->human_count);
}
int ssx3_native_replay_reset_course_recording(struct ssx3_native_gameplay_state *g)
{return reset_live_recording(g,0);}
int ssx3_native_replay_reset_challenge_recording(struct ssx3_native_gameplay_state *g)
{return reset_live_recording(g,1);}
int ssx3_native_replay_reset_recording(struct ssx3_native_replay *r,int32_t human_count)
{
 if(!r||!r->constructed)return EINVAL;
 if(r->physical_writer||r->physical_inputs.pending_active||r->physical_inputs.read_mask)return EBUSY;
 if(r->state==14||r->state==15)return 0;
 if(r->file_capture||r->timeline||r->saved_restore||r->seek||r->control_exit_pending||r->recording_pending||r->recording_frame_error)return EBUSY;
 if(r->recording_load_error)return r->recording_load_error;
 if(!r->recording_initialized||r->frames.frame_count!=10)return ENODATA;
 if(human_count<0||human_count>2)return ERANGE;
 for(unsigned i=0;i<10;i++)if(!r->frames.frame[i].payload||
    (r->frames.frame[i].capacity!=0x14000u&&r->frames.frame[i].capacity!=SSX3_REPLAY_TIMED_FRAME_CAPACITY))return ENODATA;
 int error=release_playback_frames(r);if(error)return error;
 r->file_publish_error=0;r->file_publish_wait=0;
 ssx3_replay_timing_close(&r->physical_inputs);r->physical_generation=r->resume_epoch=0;r->resume_tick=0;
 r->checkpoint_mask[0]=r->checkpoint_mask[1]=0;
 r->recording_previous_state=15;r->state=10;
 r->input_gate_602=r->input_capacity_stop=0;r->input_stop_delay=0;
 r->reset_60f=0;r->reset_610=0;r->reset_24=0;r->input_gate_601=0;
 r->reset_480=r->reset_3c4=r->reset_3c8=0;r->selected_frame=NULL;
 r->reset_3a8=r->reset_1c=0;r->saved_frame=NULL;r->recording_recycle_cursor=NULL;r->highlight_active=NULL;
 r->reset_20=0;r->reset_608=0;r->control_exit_pending=0;
 r->statistics_gate_60c=r->statistics_gate_60d=r->statistics_request_60e=0;
 for(unsigned i=0;i<18;i++)if(i!=14)r->reset_61c_660[i]=0;
 for(unsigned i=0;i<2;i++){
  if(r->input.channels[i])ssx3_replay_input_channel_reset(r->input.channels[i]);
  memset(&r->statistics[i],0,sizeof r->statistics[i]);r->statistics[i].index=(int32_t)i;
 }
 error=ssx3_replay_frames_rebuild_available(&r->frames);if(error)return error;
 for(unsigned i=0;i<10;i++)r->frames.frame[i].capacity=0x14000u;
 error=ssx3_native_replay_file_image_close(r);if(error)return error;
 r->reset_614=r->reset_618=0;
 r->statistics_limit=human_count==1?3:1;r->recording_mode=human_count==1?3:0;return 0;
}
int ssx3_native_replay_initialize_recording(struct ssx3_native_replay *r,int32_t human_count)
{
 if(!r||!r->constructed)return EINVAL;
 if(r->recording_load_attempted)return r->recording_load_error?r->recording_load_error:EBUSY;
 if(human_count<0||human_count>2)return ERANGE;
 r->recording_load_attempted=1;r->recording_keyframe_interval=0;
 int e=ssx3_replay_frames_allocate(&r->frames);if(e){r->recording_load_error=e;return e;}
 r->recording_initialized=1;r->state=10;
 e=ssx3_native_replay_reset_recording(r,human_count);if(e)r->recording_load_error=e;return e;
}
/* EEA70: only state10 transitions to11; 14/15 and other states return. */
int ssx3_native_replay_start_recording(struct ssx3_native_replay *r)
{if(!r||!r->constructed)return EINVAL;if(r->state==10)r->state=11;return 0;}
int ssx3_native_replay_reset_statistics(struct ssx3_native_replay *r)
{
 if(!r||!r->constructed)return EINVAL;
 if(r->statistics[0].frame||r->statistics[1].frame)return EBUSY;
 memset(r->statistics,0,sizeof r->statistics);
 for(int i=0;i<2;i++)r->statistics[i].index=i;
 return 0;
}
/* EEF60: Replay+3B0 is the last node of the actual recorded list. */
int ssx3_native_replay_checkpoint(struct ssx3_native_replay *r,const struct ssx3_player_manager *m,
 int32_t selection,int32_t checkpoint)
{
 if(!r||!r->constructed)return EINVAL;
 if(r->statistics_gate_60c||r->statistics_gate_60d||r->input_capacity_stop||r->input_gate_602||r->state!=0)return 0;
 if(!m||!m->constructed)return EINVAL;
 if(m->human_count<0||m->human_count>2)return ERANGE;
 int slot=-1;
 for(int i=0;i<m->human_count;i++){
  if(!m->humans[i])return ENODATA;
  if(m->humans[i]->selection_index==selection){slot=i;break;}
 }
 if(slot<0||checkpoint<0||checkpoint>=r->recording_mode)return 0;
 uint32_t bit=UINT32_C(1)<<((unsigned)checkpoint&31u);
 if(r->checkpoint_mask[slot]&bit)return 0;
 struct ssx3_replay_frame *frame=event_frame(r);
 if(!frame)return ENODATA;
 frame->flags|=UINT32_C(1)<<(24+(unsigned)slot);
 r->checkpoint_mask[slot]|=bit;return 0;
}
int ssx3_native_replay_record_statistics(struct ssx3_native_replay *r,const struct ssx3_player_manager *m,
 int32_t selection,const struct ssx3_game_result *value)
{
 if(!r||!r->constructed)return EINVAL;
 if(r->statistics_gate_60c||r->statistics_gate_60d||r->input_capacity_stop||r->input_gate_602||r->state!=0)return 0;
 if(!m||!m->constructed||!value)return EINVAL;
 if(m->human_count<0||m->human_count>2)return ERANGE;
 int slot=-1;
 for(int i=0;i<m->human_count;i++){
  if(!m->humans[i])return ENODATA;
  if(m->humans[i]->selection_index==selection){slot=i;break;}
 }
 if(slot<0||r->statistics[slot].frame)return 0;
 int32_t index=r->statistics[slot].index;
 if(index<0||index>=2)return ENODATA; /*Recording initialization has not run. */
 struct ssx3_replay_frame *frame=event_frame(r);
 if(!frame)return ENODATA;
 /*ED140/EC550: byte1E holds the snapshot bits; offsets20.. retain zero
  * for this actual initial snapshot, not the current payload cursor. */
 frame->flags|=UINT32_C(1)<<(16+(unsigned)index);frame->offsets[index]=0;
 r->statistics[slot].frame=frame;r->statistics[slot].value=*value;
 /*EF830 is an authenticated RET4. It creates no further notification. */
 return 0;
}
int ssx3_native_replay_cancel_statistics(struct ssx3_native_replay *r,const struct ssx3_player_manager *m,int32_t selection)
{
 if(!r||!r->constructed)return EINVAL;
 if(r->statistics_gate_60c||r->statistics_gate_60d||r->state!=0)return 0;
 if(!m||!m->constructed)return EINVAL;
 if(m->human_count<0||m->human_count>2)return ERANGE;
 int slot=-1;
 for(int i=0;i<m->human_count;i++){
  if(!m->humans[i])return ENODATA;
  if(m->humans[i]->selection_index==selection){slot=i;break;}
 }
 if(slot<0)return 0;
 struct ssx3_replay_frame *frame=r->statistics[slot].frame;
 if(frame){int32_t index=r->statistics[slot].index;if(index<0||index>=2)return ENODATA;
  frame->flags&=~(UINT32_C(1)<<(16+(unsigned)index));r->statistics[slot].frame=NULL;
 }
 if(r->highlight_active&&m->human_count==1)r->highlight_active=NULL;
 return 0;
}
static int32_t signed_difference(uint32_t a,uint32_t b)
{uint32_t bits=a-b;int32_t result;memcpy(&result,&bits,4);return result;}
/*ECC50: this is a weight in the real frame, not a serialized byte offset.
 * The same two Source frame words are initialized to0 by ED140. */
static int statistics_weight(struct ssx3_native_replay *r,unsigned slot,const struct ssx3_game_result *value,
 uint8_t successful,float grab_seconds)
{
 int32_t weight=0;int valid=0;
 if(successful){
  weight=signed_difference((uint32_t)value->total_score,(uint32_t)r->statistics[slot].value.total_score);
  if(!weight)return 0;
  if(weight>=1000)valid=1;
  else{
   enum ssx3_numeric_order order=ssx3_native_original_compare_f32(value->source_138,grab_seconds);
   if(order==SSX3_NUM_GREATER||order==SSX3_NUM_EQUAL){
    uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(value->source_138,1000.0f));
    memcpy(&weight,&bits,4);valid=1;
   }
  }
 }
 if(!valid){
  weight=signed_difference(value->wipeout_cost,r->statistics[slot].value.wipeout_cost);
  if(!weight)return 0;
  weight=signed_difference(0,(uint32_t)weight);
 }
 r->statistics[slot].frame->offsets[r->statistics[slot].index]=weight;return 1;
}
int ssx3_native_replay_finish_statistics(struct ssx3_native_replay *r,const struct ssx3_player_manager *m,
 int32_t selection,const struct ssx3_game_result *value,uint8_t successful,const float *grab_seconds)
{
 if(!r||!r->constructed)return EINVAL;
 if(r->statistics_gate_60c||r->statistics_gate_60d||r->state!=0)return 0;
 if(!m||!m->constructed||!value||!grab_seconds)return EINVAL;
 if(m->human_count<0||m->human_count>2)return ERANGE;
 int slot=-1;
 for(int i=0;i<m->human_count;i++){
  if(!m->humans[i])return ENODATA;
  if(m->humans[i]->selection_index==selection){slot=i;break;}
 }
 if(slot<0)return 0;
 struct ssx3_replay_frame *snapshot=r->statistics[slot].frame;
 if(snapshot){
  int32_t index=r->statistics[slot].index;if(index<0||index>=2)return ERANGE;
  if(statistics_weight(r,(unsigned)slot,value,successful,*grab_seconds)){
   uint32_t mask=UINT32_C(1)<<(16+(unsigned)slot);int32_t count=0;
   for(struct ssx3_replay_frame *f=r->frames.recorded.first?r->frames.recorded.first:event_frame(r);f;f=event_next(r,f))
    if((f->flags&mask)&&(successful?f->offsets[slot]>0:f->offsets[slot]<0))++count;
   if(count>=(successful?r->statistics_limit:1)){
    struct ssx3_replay_frame *least=snapshot;
    for(struct ssx3_replay_frame *f=r->frames.recorded.first?r->frames.recorded.first:event_frame(r);f;f=event_next(r,f)){
     if(!(f->flags&mask)||(f->flags>>24))continue;
     int32_t weight=f->offsets[slot];
     if(successful?(weight>0&&least->offsets[slot]>=weight):(weight<0&&least->offsets[slot]<=weight))least=f;
    }
    least->flags&=~mask;
   }
  }else snapshot->flags&=~(UINT32_C(1)<<(16+(unsigned)index));
  r->statistics[slot].frame=NULL;
 }
 /*EEE70: only the one-Human real highlight may request60E. */
 if(r->highlight_active&&m->human_count==1){
  int32_t delta=successful?signed_difference((uint32_t)value->total_score,(uint32_t)r->highlight_score):
   signed_difference(value->wipeout_cost,(uint32_t)r->highlight_cost);
  if(delta>=1000){if(!r->statistics_gate_60d)r->statistics_request_60e=1;}
  else r->highlight_active=NULL;
 }
 return 0;
}
void ssx3_native_replay_release_statistics(struct ssx3_native_replay *r)
{
 if(!r)return;
 for(unsigned i=0;i<2;i++)if(r->statistics[i].frame){
  r->statistics[i].frame->flags&=~(UINT32_C(1)<<(16+(unsigned)r->statistics[i].index));
  r->statistics[i].frame=NULL;
 }
}
int ssx3_native_replay_input_admit90(const struct ssx3_native_replay *owner,const struct ssx3_replay_input_channel *channel)
{
 if(!owner||!owner->constructed||!channel)return EINVAL;
 if(owner->input.channels[0]!=channel&&owner->input.channels[1]!=channel)return EINVAL;
 if(!channel->records)return 0;
 switch(owner->state){
 case 0:return !owner->input_gate_602&&!owner->input_gate_601&&!owner->input_capacity_stop?ENOTSUP:0;
 case 1:case 2:case 4:return ENOTSUP;
 default:return 0;
 }
}
int ssx3_native_replay_input_typed(struct ssx3_native_replay *owner,struct ssx3_replay_input_channel *channel,
 struct ssx3_replay_input_record *packet,struct ssx3_native_replay_input_outcome *out)
{
 if(!owner||!owner->constructed||!channel||!packet||!out)return EINVAL;
 *out=(struct ssx3_native_replay_input_outcome){.source_selected=1};int *result=&out->result;
 *result=0;if(!channel->records)return 0;
 *result=1;
 switch(owner->state){
 case 0:
  if(!owner->input_gate_602&&!owner->input_gate_601&&!owner->input_capacity_stop){
   if(owner->physical_writer||owner->physical_inputs.count)return ENOTSUP;
   int e=ssx3_replay_input_record(channel,owner,packet);if(e)return e;*result=0;
  }
  return 0;
 case 1:case 2:case 4:out->source_selected=0;
  if(owner->timed_position||owner->timed_request||owner->physical_inputs.count)return ENOTSUP;
  return ssx3_replay_input_read(channel,packet,result);
 case 10:case 11:case 12:case 14:*result=0;return 0;
 default:return 0;
 }
}
int ssx3_native_replay_input(struct ssx3_native_replay *owner,struct ssx3_replay_input_channel *channel,
 struct ssx3_replay_input_record *packet,int *result)
{
 if(!owner||!owner->constructed||!channel||!packet||!result)return EINVAL;
 struct ssx3_native_replay_input_outcome out;int e=ssx3_native_replay_input_typed(owner,channel,packet,&out);*result=out.result;return e;
}
int ssx3_native_replay_acquire_player(struct ssx3_native_replay *owner)
{
 if(!owner||!owner->constructed)return EINVAL;
 if(owner->player_borrowers==UINT_MAX)return EOVERFLOW;
 ++owner->player_borrowers;return 0;
}
int ssx3_native_replay_release_player(struct ssx3_native_replay *owner)
{
 if(!owner||!owner->constructed||!owner->player_borrowers)return EINVAL;
 --owner->player_borrowers;return 0;
}
int ssx3_native_replay_close(struct ssx3_native_replay *owner)
{
 if(!owner)return EINVAL;
 if(!owner->constructed)return 0;
 if(owner->physical_writer||owner->physical_inputs.pending_active||owner->physical_inputs.read_mask)return EBUSY;
 if(owner->file_capture||owner->saved_restore||owner->seek||owner->timeline||owner->control_exit_pending||owner->timeline_observer||owner->player_borrowers||owner->recording_pending||owner->recording_frame_error)return EBUSY;
 int error=release_playback_frames(owner);if(error)return error;
 error=ssx3_replay_input_history_close(&owner->input);if(error)return error;
 ssx3_native_replay_release_statistics(owner);
 error=ssx3_replay_frames_close(&owner->frames);if(error)return error;
 error=ssx3_native_replay_file_image_close(owner);if(error)return error;
 ssx3_replay_timing_close(&owner->physical_inputs);owner->physical_generation=owner->resume_epoch=0;owner->resume_tick=0;
 owner->saved_frame=NULL;owner->selected_frame=NULL;owner->highlight_active=NULL;owner->constructed=0;return 0;
}

int ssx3_native_replay_stop_continue(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g,const void *caller,struct ssx3_native_replay_stop_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_replay_stop_outcome){0};
 if(!r||!r->constructed||!g||!g->constructed||!caller||g->replay!=r)return EINVAL;
 out->retained=ssx3_native_replay_timeline_stop_retained(r,g,caller);
 if(r->timed_position&&r->timed_position->domain)return EBUSY;
 if(r->timeline&&r->timeline->kind==4&&r->timeline->stop_owner!=caller)return EBUSY;
 if(r->seek&&!r->timeline)return EBUSY;
 if(r->timeline&&(r->state==14||r->state==15))return EBUSY;
 if((r->statistics_gate_60c||r->timeline)&&r->state!=14&&r->state!=15){
  int done=0,pending=0,e=ssx3_native_replay_timeline_stop_continue(r,g,caller,&done,&pending);
  out->retained=ssx3_native_replay_timeline_stop_retained(r,g,caller);out->pending=pending!=0;
  if(e)return e;if(!done)return pending?0:EBUSY;
 }
 r->state=13;out->consumed=1;return 0;
}
int ssx3_native_replay_stop_abort_continue(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g,const void *caller,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!r||!r->constructed||!g||!g->constructed||g->replay!=r||!caller)return EINVAL;
 if(!ssx3_native_replay_timeline_stop_retained(r,g,caller)){out->completed=1;return 0;}
 if(!r->timeline->scope_loan||g->replay_restore_scope!=r->timeline->scope_loan||!ssx3_replay_restore_scope_current(g))return EBUSY;
 return ssx3_native_replay_timeline_abort_continue(r,out);
}
int ssx3_native_replay_stop(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;struct ssx3_native_replay_stop_outcome out={0};
 int e=ssx3_native_replay_stop_continue(r,g,r,&out);*consumed=out.consumed;return e?e:out.pending?EBUSY:0;
}

int ssx3_native_replay_save_frame(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g)
{
 if(!r||!r->constructed||!g||!g->constructed||g->replay!=r)return EINVAL;
 if(g->update_frame.handoff_generation||(g->actor_registry&&g->actor_registry->actors.physics_rate)||(g->players&&g->players->domain_timing.owner))return EBUSY;
 if(r->saved_frame)return 0;
 if(r->saved_restore||r->seek||r->recording_pending||r->recording_frame_error||(g->replay_restore_active&&!ssx3_replay_restore_scope_current(g))||g->replay_restore_damaged)return EBUSY;
 if(!r->recording_initialized)return ENODATA;
 if(r->physical_inputs.count)return ssx3_replay_timed_return_capture(g);
 int e;if(!r->frames.available.first){e=replay_recycle_frame(r);if(e)return e;}
 struct ssx3_replay_frame *f=ssx3_replay_frame_list_pop(&r->frames.available);r->recording_pending=f;
 e=ssx3_replay_frame_reset_metadata(f);if(e)return r->recording_frame_error=e;
 f->flags=1;e=ssx3_replay_snapshot_write(g,f);if(e)return r->recording_frame_error=e;
 memcpy(&f->tick,&r->reset_3c4,4);
 ssx3_replay_frame_list_append(&r->frames.recorded,f);r->recording_pending=NULL;r->saved_frame=f;return 0;
}
int ssx3_native_replay_restoring_saved(const struct ssx3_native_replay *r,const struct ssx3_replay_frame *f)
{
 if(!r||!r->constructed||!r->saved_restore||!r->saved_frame||!f)return 0;
 while(f->reference_owner)f=f->reference_owner;
 return r->saved_restore->owner==r&&r->saved_restore->frame==r->saved_frame&&f==r->saved_frame;
}
static int saved_cancel(void *context,struct ssx3_sound_cancel_outcome *out)
{return ssx3_native_replay_restore_saved_abort_continue(context,out);}
static int saved_finish(struct ssx3_native_replay_saved_restore *o)
{
 if(o->owns_scope){int e=ssx3_replay_restore_scope_end(&o->scope);if(e)return e;}
 o->owner->saved_restore=NULL;memset(o,0,sizeof *o);return 0;
}
static int saved_release(struct ssx3_native_replay_saved_restore *o,int *done)
{
 if(o->stage==2){
  if(o->owner->saved_frame!=o->frame)return EINVAL;
  if(o->frame_loan){if(!o->frame->reference_borrowers)return EINVAL;if(o->frame->reference_borrowers!=1)return EBUSY;
   --o->frame->reference_borrowers;o->frame_loan=0;}
  struct ssx3_native_replay *r=o->owner;
  if(r->timed_return){
   int e=ssx3_replay_timed_state_close(&r->timed_position);if(e)return e;
   e=ssx3_replay_timed_return_close(r);if(e)return e;
   r->physical_inputs.cursor=0;r->timed_request=NULL;r->selected_frame=NULL;
  }else {int e=replay_release_frame(r,o->frame);if(e)return e;r->saved_frame=NULL;}
  o->frame=NULL;o->stage=3;
 }
 int e=saved_finish(o);if(e)return e;*done=1;return 0;
}
int ssx3_native_replay_restore_saved(struct ssx3_native_replay_saved_restore *o,struct ssx3_native_replay *r,
 struct ssx3_native_gameplay_state *g,struct ssx3_renderer *renderer,struct ssx3_native_sound_context *sound,int *done)
{
 if(!o||!r||!r->constructed||!g||!g->constructed||g->replay!=r||!renderer||!sound||!done)return EINVAL;
 *done=0;
 if(o->stage&&!ssx3_replay_restore_scope_current(g))return EBUSY;
 if(o->stage&&(o->owner!=r||o->game!=g||(o->stage<3&&o->frame!=r->saved_frame)))return EBUSY;
 if(o->cancelling)return EBUSY;if(o->error)return o->error;
 if(!o->stage){
  if(r->saved_restore)return EBUSY;
  if(!r->saved_frame){*done=1;return 0;}
  if(g->replay_restore_active&&!ssx3_replay_restore_scope_current(g))return EBUSY;
  struct ssx3_replay_frame *f=r->timed_return?r->saved_frame:r->frames.recorded.first;
  while(f&&f!=r->saved_frame)f=f->next;
  if(!f)return ENODATA;if(f->reference_borrowers==UINT_MAX)return EOVERFLOW;
  if(g->replay_restore_scope){if(!ssx3_replay_restore_scope_current(g))return EBUSY;o->scope_loan=g->replay_restore_scope;}
  else {int e=ssx3_replay_restore_scope_begin(&o->scope,g,o);if(e)return e;o->owns_scope=1;o->scope_loan=&o->scope;
   e=ssx3_replay_restore_scope_set_cancel(&o->scope,saved_cancel,o);if(e){ssx3_replay_restore_scope_end(&o->scope);memset(o,0,sizeof *o);return e;}}
  o->owner=r;o->game=g;o->frame=f;o->stage=1;o->frame_loan=1;++f->reference_borrowers;r->saved_restore=o;
 }
 if(o->stage==1){int ready=0;
  int e=r->timed_return?ssx3_replay_timed_return_continue(&o->timed,g,renderer,sound,&ready):
   ssx3_replay_restore_continue_scoped(&o->restore,g,o->frame,renderer,sound,o->scope_loan,&ready);
  if(e){if(o->restore.error||(o->timed&&ssx3_replay_timed_seek_error(o->timed))||(e!=EBUSY&&e!=EAGAIN))o->error=e;return e;}
  if(!ready)return EBUSY;if(o->on_restored)o->on_restored(o->observer_context,g,o->frame,2);o->stage=2;
 }
 int e=saved_release(o,done);if(e&&!o->error)o->error=e;return e;
}
int ssx3_native_replay_restore_saved_pending(const struct ssx3_native_replay_saved_restore *o)
{return o&&o->owner&&o->game&&o->owner->saved_restore==o&&o->scope_loan==o->game->replay_restore_scope&&
 ssx3_replay_restore_scope_current(o->game)&&!o->error&&!o->cancelling&&!o->cancel_running&&
 (o->stage==1&&(o->timed?ssx3_replay_timed_seek_pending(o->timed):ssx3_replay_restore_pending(&o->restore)));}
int ssx3_native_replay_restore_saved_abort_continue(struct ssx3_native_replay_saved_restore *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o||!o->stage)return EINVAL;
 if(!ssx3_replay_restore_scope_current(o->game))return EBUSY;if(o->cancel_running)return EBUSY;
 o->cancel_running=1;if(!o->cancelling){o->cancelling=1;o->cancel.operation_error=o->error;}
 int error=0,done=0;
 if(o->stage>=2){*out=o->cancel;error=saved_release(o,&done);if(!done){o->cancel_running=0;return error?error:EBUSY;}out->completed=1;return out->cleanup_error;}
 if(o->timed){struct ssx3_sound_cancel_outcome child={0};error=ssx3_replay_timed_seek_abort_continue(&o->timed,&child);
  if(child.operation_error&&!o->cancel.operation_error)o->cancel.operation_error=child.operation_error;
  if(child.cleanup_error&&!o->cancel.cleanup_error)o->cancel.cleanup_error=child.cleanup_error;if(!child.completed)goto pending;}
 if(o->restore.stage){struct ssx3_sound_cancel_outcome child={0};error=ssx3_replay_restore_abort_continue(&o->restore,&child);
  if(child.operation_error&&!o->cancel.operation_error)o->cancel.operation_error=child.operation_error;
  if(child.cleanup_error&&!o->cancel.cleanup_error)o->cancel.cleanup_error=child.cleanup_error;if(!child.completed)goto pending;}
 if(o->frame_loan){if(!o->frame->reference_borrowers){error=EINVAL;goto pending;}--o->frame->reference_borrowers;o->frame_loan=0;}
 *out=o->cancel;error=saved_finish(o);if(error){o->cancel_running=0;return error;}out->completed=1;return out->cleanup_error;
pending:o->cancel_running=0;*out=o->cancel;return error?error:EBUSY;
}
int ssx3_native_replay_restore_saved_abort(struct ssx3_native_replay_saved_restore *o,int *done)
{
 if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};int error=ssx3_native_replay_restore_saved_abort_continue(o,&out);
 *done=out.completed;return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):error;
}
