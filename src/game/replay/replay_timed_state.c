#include <stdio.h>
#include "replay/replay_timed_state.h"
#include "replay/replay_snapshot.h"
#include "replay/replay_file.h"
#include "replay/player_ai_timing.h"
#include "replay/player_impact_replay.h"
#include "gameplay/session/owner.h"
#include "player/manager/manager.h"
#include "player/manager/countdown.h"
#include "replay/replay_owner.h"
#include "replay/replay_restore.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "physics/control/human.h"
#include "player/state/lifecycle.h"
#include "player/manager/frame.h"
#include "player/manager/contacts.h"
#include "frontend/ui/input.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

enum { HEADER=32 };
struct sections {
 uint32_t prefix,focus,ai,impacts;
 const unsigned char *scene,*controls,*contacts;
};
static uint32_t get(const unsigned char *p)
{return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static void put(unsigned char *p,uint32_t value)
{for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(value>>(8*i));}
static int split(const struct ssx3_replay_frame *f,const struct ssx3_replay_timing_step *step,struct sections *v)
{
 if(!f||!step||!v||!f->payload||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1||f->timing!=SSX3_FRAME_SPLIT||
    f->bytes<HEADER||f->bytes>f->capacity||f->bytes>SSX3_REPLAY_MAX_BYTES)return EILSEQ;
 const unsigned char *p=f->payload;
 if(memcmp(p,"SSX3ST01",8)||get(p+8)!=f->bytes||get(p+12)!=(uint32_t)f->tick)return EILSEQ;
 v->prefix=get(p+16);v->focus=get(p+20);v->ai=get(p+24);v->impacts=get(p+28);
 if(!v->prefix||!v->focus||!v->ai||!v->impacts||(uint64_t)HEADER+v->prefix+v->focus+v->ai+v->impacts!=f->bytes)return EILSEQ;
 v->scene=p+HEADER;v->controls=v->scene+v->prefix+v->focus;v->contacts=v->controls+v->ai;
 int e=ssx3_player_ai_timing_validate(v->controls,v->ai,step);if(e)return e;
 return ssx3_player_impact_replay_dictionary(v->contacts,v->impacts,step,f);
}
int ssx3_replay_timed_state_validate(const struct ssx3_replay_frame *f,const struct ssx3_replay_timing_stream *s,unsigned index)
{
 if(!s||!f||!s->steps||s->count>s->capacity||s->checkpoint_count>SSX3_INPUT_CHECKPOINTS||index>=s->checkpoint_count)return EINVAL;
 const struct ssx3_replay_input_checkpoint *cp=s->checkpoints+index;
 if(cp->tick!=(uint32_t)f->tick||!cp->world||!cp->world_size||cp->index>=s->count)return ESTALE;
 struct sections v;return split(f,s->steps+cp->index,&v);
}
int ssx3_replay_timed_state_write(struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *f,
 const struct ssx3_replay_timing_step *step)
{
 if(!g||!f||!step||!g->players||!g->replay||!g->schedule.active||g->schedule.checkpoint_writer||
    !g->schedule.row_active||!g->schedule.suffix_complete||!g->schedule.checkpoint_due||
    f->timing!=SSX3_FRAME_STANDARD||f->bytes||f->next||f->previous||f->program_count||f->collision_count||
    g->schedule.checkpoint_tick!=(uint32_t)f->tick)return EINVAL;
 void *ai=NULL,*impacts=NULL;size_t na=0,ni=0;
 int e=ssx3_replay_frame_rewind_write(f);if(e)return e;
 unsigned char header[HEADER]="SSX3ST01";uint32_t end=0;
 e=ssx3_replay_frame_write(f,header,HEADER);if(e)return e;
 e=ssx3_player_ai_timing_capture(g->players,step,&ai,&na);if(e)goto done;
 e=ssx3_player_impact_replay_capture(g->players,step,f,&impacts,&ni);if(e)goto done;
 size_t definitions=f->collision_count;
 g->schedule.checkpoint_writer=f;
 e=ssx3_replay_snapshot_split(g,f,&end);
 g->schedule.checkpoint_writer=NULL;
 if(e)goto done;
 if(definitions!=f->collision_count||end<=HEADER||end>=f->bytes||na>UINT32_MAX||ni>UINT32_MAX){e=EILSEQ;goto done;}
 put(f->payload+12,(uint32_t)f->tick);put(f->payload+16,end-HEADER);put(f->payload+20,f->bytes-end);
 put(f->payload+24,(uint32_t)na);put(f->payload+28,(uint32_t)ni);
 e=ssx3_replay_frame_write(f,ai,(uint32_t)na);if(e)goto done;
 e=ssx3_replay_frame_write(f,impacts,(uint32_t)ni);if(e)goto done;
 put(f->payload+8,f->bytes);f->timing=SSX3_FRAME_SPLIT;
 struct sections parts;e=split(f,step,&parts);
done:free(ai);free(impacts);return e;
}
static int assemble(struct ssx3_replay_timed_state *o,const struct sections *v,struct ssx3_replay_frame *actors)
{
 struct ssx3_replay_frame *f=&o->frame;
 const struct ssx3_replay_frame *source=o->loan.reference_owner;
 uint64_t total=(uint64_t)v->prefix+actors->bytes+v->focus;
 if(total>SSX3_REPLAY_MAX_BYTES||actors->program_count)return EILSEQ;
 int e=ssx3_replay_frame_allocate(f,(uint32_t)total);if(e)return e;
 for(size_t i=0;i<source->program_count;i++){
  const struct ssx3_wscript_program *program=NULL;uint32_t id;
  e=ssx3_replay_frame_program_get(source,(uint32_t)i+1,&program);if(e)return e;
  e=ssx3_replay_frame_program_id(f,program,&id);if(e||id!=i+1)return e?e:EILSEQ;
 }
 for(size_t i=0;i<actors->collision_count;i++){
  uint32_t id;e=ssx3_replay_frame_collision_id(f,actors->collision_refs[i],&id);if(e||id!=i+1)return e?e:EILSEQ;
 }
 e=ssx3_replay_frame_write(f,v->scene,v->prefix);if(e)return e;
 e=ssx3_replay_frame_write(f,actors->payload,actors->bytes);if(e)return e;
 e=ssx3_replay_frame_write(f,v->scene+v->prefix,v->focus);if(e)return e;
 f->tick=source->tick;f->sequence=source->sequence;f->flags=source->flags;f->timing=SSX3_FRAME_ASSEMBLED;f->timed_source=o;
 memcpy(f->offsets,source->offsets,sizeof f->offsets);ssx3_replay_frame_rewind_read(f);
 o->ai=v->controls;o->ai_size=v->ai;o->impacts=v->contacts;o->impact_size=v->impacts;
 return 0;
}
int ssx3_replay_timed_state_close(struct ssx3_replay_timed_state **owner)
{
 if(!owner)return EINVAL;
 struct ssx3_replay_timed_state *o=*owner;if(!o)return 0;
 if(o->domain||o->frame.reference_borrowers||o->loan.reference_borrowers)return EBUSY;
 int e=ssx3_player_impact_replay_close(&o->transaction);if(e)return e;
 uint64_t cancelled=0;
 for(unsigned i=0;i<6;i++){e=ssx3_native_input_backlog_cancel(o->backlog+i,&cancelled);if(e)return e;}
 e=ssx3_player_causal_replay_readers_close(&o->readers);if(e)return e;
 e=ssx3_replay_frame_close(&o->frame);if(e)return e;
 e=ssx3_replay_frame_close(&o->loan);if(e)return e;
 ssx3_grid_timing_close(&o->grid);ssx3_player_causal_replay_image_close(&o->image);
 free(o);*owner=NULL;return 0;
}
int ssx3_replay_timed_state_open(struct ssx3_replay_timed_state **out,struct ssx3_replay_frame *f,
 const struct ssx3_replay_timing_stream *s,uint64_t anchor,struct ssx3_grid_collision_cache *cache)
{
 if(!out||*out||!s||!f||!s->steps||s->count>s->capacity||s->checkpoint_count>SSX3_INPUT_CHECKPOINTS)return EINVAL;
 unsigned i=0;while(i<s->checkpoint_count&&s->checkpoints[i].tick!=(uint32_t)f->tick)i++;
 if(i==s->checkpoint_count)return ENOENT;
 const struct ssx3_replay_input_checkpoint *cp=s->checkpoints+i;
 if(cp->index>=s->count||!cp->world||!cp->world_size)return EILSEQ;
 struct sections parts;int e=split(f,s->steps+cp->index,&parts);if(e)return e;
 struct ssx3_replay_timed_state *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 struct ssx3_replay_frame actors;ssx3_replay_frame_initialize(&actors);
 struct ssx3_replay_timing_stream staged=*s;
 e=ssx3_replay_frame_bind_native(&o->loan,f,f->payload,f->bytes);if(e)goto done;
 e=ssx3_replay_timing_restore_position(&staged,cp->tick,anchor,&o->clock,&o->image,&o->readers,&o->grid);if(e)goto done;
 if(staged.cursor<staged.count&&staged.steps[staged.cursor].epoch==staged.steps[cp->index].epoch){
  uint64_t deadline;e=ssx3_replay_timing_deadline(&staged,&o->clock,&deadline);if(e)goto done;
 }
 e=ssx3_grid_timing_open_bodies(&o->grid,cache,&actors);if(e)goto done;
 e=assemble(o,&parts,&actors);if(e)goto done;
 o->step=s->steps[cp->index];o->cursor=staged.cursor;o->elapsed_ns=cp->elapsed_ns;o->input_row=cp->input_row;
done:
 ssx3_replay_frame_close(&actors);
 if(e){ssx3_replay_timed_state_close(&o);return e;}
 *out=o;return 0;
}

enum binding_phase { BIND_FILE, BIND_LIVE, BIND_REBUILT };
static int bindings(struct ssx3_player_manager *m,struct ssx3_replay_timed_state *o,enum binding_phase phase)
{
 int rebuilt=phase==BIND_REBUILT;
 struct ssx3_player *selected[6]={0};unsigned count=0;
 if(rebuilt){
  int e=ssx3_player_manager_select_update_roster(m,selected,&count);if(e)return e;
  if(count!=o->image.roster_count)return ESTALE;
 }
 const struct ssx3_native_process_input *sources[6]={0};
 for(unsigned i=0;i<o->image.roster_count;i++){
  const struct ssx3_player_causal_replay_roster *r=o->image.roster+i;
  if(r->selection<0||r->selection>=m->player_count||r->selection>=6)return ESTALE;
  struct ssx3_player *p=m->players[r->selection];
  if(!p||p->manager_owner!=m||p->selection_index!=r->selection||(rebuilt&&selected[i]!=p))return ESTALE;
  struct ssx3_player_human *h=NULL;
  int e=ssx3_player_causal_human(p,&h);if(e)return e;
  if(!h){if(r->group!=UINT32_MAX)return ESTALE;continue;}
  if(h->input_delivery.active||h->input_delivery.retiring||h->input_delivery.token)return EBUSY;
  const struct ssx3_native_ui_controller *input=p->input;
  if(!input||!input->actions||r->group==UINT32_MAX)return ESTALE;
  e=ssx3_player_causal_replay_match(input->actions,r->actions,r->actions_size);if(e)return e;
  if(r->group==SSX3_REPLAY_LITERAL_GROUP){
   struct ssx3_course_input_controller *controller=NULL;struct ssx3_native_game_controls controls;uint64_t revision;
   if(input->source||!o->readers.literal)return ESTALE;
   if(phase==BIND_FILE){
    if(m->mission_count!=1||!m->mission_riders[0]||ssx3_player_mission_player(m->mission_riders[0])!=p)return ESTALE;
    continue;
   }
   e=ssx3_player_causal_literal(p,&controller,&controls,&revision);if(e)return e;
   if(!controller)return ESTALE;
  }else{
   if(!input->source||input->source_port!=r->port||r->group>=o->image.group_count||!o->readers.group[r->group])return ESTALE;
   for(unsigned j=0;j<o->image.group_count;j++)
    if(sources[j]&&((sources[j]==input->source)!=(j==r->group)))return ESTALE;
   sources[r->group]=input->source;
   if(rebuilt){e=ssx3_native_input_backlog_restore(o->backlog+i,input,r);if(e)return e;}
  }
 }
 return 0;
}
int ssx3_replay_timed_state_check_players(struct ssx3_native_gameplay_state *g,struct ssx3_replay_timed_state *o)
{
 if(!g||!g->players||!o||!o->loan.reference_owner||o->frame.timed_source!=o||
    o->image.roster_count>6||o->image.group_count>6)return EINVAL;
 int e=ssx3_player_ai_timing_restore(g->players,&o->step,o->ai,o->ai_size,0);if(e)return e;
 return bindings(g->players,o,BIND_FILE);
}
int ssx3_replay_timed_state_preflight(struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *f)
{
 if(!g||!g->players||!g->actor_registry||!f||!f->timed_source||&f->timed_source->frame!=f||
    !ssx3_replay_restore_scope_current(g)||f->timing!=SSX3_FRAME_ASSEMBLED)return EINVAL;
 struct ssx3_replay_timed_state *o=f->timed_source;
 if(o->rebuilt||o->transaction||g->schedule.active||g->schedule.starting||g->schedule.aborting||
    g->schedule.releasing||g->schedule.checkpoint_writer||g->players->domain_timing.owner)return EBUSY;
 if(!o->loan.reference_owner||!o->clock.active||!o->clock.paused||o->clock.completed!=o->step.step||
    !o->grid.bodies||o->image.roster_count>6||o->image.group_count>6)return ESTALE;
 int e=ssx3_player_ai_timing_restore(g->players,&o->step,o->ai,o->ai_size,0);if(e)return e;
 return bindings(g->players,o,BIND_LIVE);
}
int ssx3_replay_timed_state_rebuilt(struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *f)
{
 int e=ssx3_replay_timed_state_preflight(g,f);if(e)return e;
 struct ssx3_replay_timed_state *o=f->timed_source;
 struct ssx3_player_manager *m=g->players;
 uint32_t left=0;e=ssx3_replay_frame_remaining(f,&left);if(e)return e;
 if(left||m->tick!=o->step.legacy_tick+1u||m->physics_steps||m->physics_since_legacy)return EILSEQ;
 const char *phase="grid";
 e=ssx3_grid_timing_rebuilt(&g->actor_registry->actors,&o->step,&o->grid);if(e)goto failure;
 phase="roster";e=bindings(m,o,BIND_REBUILT);if(e)goto failure;
 phase="impact_prepare";e=ssx3_player_impact_replay_prepare(m,&o->step,&o->loan,o->impacts,o->impact_size,&o->transaction);if(e)goto failure;
 phase="impact_commit";e=ssx3_player_impact_replay_commit(o->transaction);if(e)goto failure;
 phase="ai";e=ssx3_player_ai_timing_restore(m,&o->step,o->ai,o->ai_size,1);
 if(e){int closed=ssx3_player_impact_replay_close(&o->transaction);if(closed)e=closed;goto failure;}
 o->generation=m->physics_generation;o->epoch=m->physics_epoch;o->rebuilt=1;
 return 0;
failure:
 fprintf(stderr,"REPLAY_REBUILD_FAILURE phase=%s error=%d tick=%u step=%llu roster=%x\n",
  phase,e,m->tick,(unsigned long long)o->step.step,o->step.roster);
 return e;
}

int ssx3_replay_timed_attach(struct ssx3_native_gameplay_state *g,uint64_t end,uint64_t row)
{
 if(!g||!g->players||!g->replay||!g->actor_registry||!row)return EINVAL;
 struct ssx3_native_replay *r=g->replay;
 struct ssx3_player_manager *m=g->players;
 struct ssx3_replay_timed_state *o=r->timed_position;
 struct ssx3_player_domain_timing *domain=&m->domain_timing;
 struct ssx3_gameplay_schedule *s=&g->schedule;
 if(!o||o->domain||o->advanced||!o->rebuilt||o->transaction||domain->owner||domain->inputs||domain->clock.active||
    s->active||s->starting||s->stage||s->row_active||s->aborting||s->running||s->releasing||
    m->frame.active||m->physics_since_legacy||m->physics_steps||m->contact_dispatching||
    g->replay_restore_active||g->replay_restore_damaged||r->physical_writer||r->seek||r->timeline||
    r->physical_inputs.read_mask||r->physical_inputs.pending_active||r->timed_request||r->file_capture)return EBUSY;
 if(r->state!=1&&r->state!=2&&r->state!=4)return ENOTSUP;
 if(o->generation!=m->physics_generation||o->epoch!=m->physics_epoch||
    r->physical_inputs.cursor!=o->cursor||o->step.legacy_tick+1u!=m->tick||!o->clock.paused||
    o->clock.completed!=o->step.step||o->clock.pause_ns<o->clock.origin_ns)return ESTALE;
 int e=ssx3_player_manager_timed_phase(m);if(e)return e;
 uint64_t due=0;e=ssx3_replay_timing_deadline(&r->physical_inputs,&o->clock,&due);if(e)return e;
 const struct ssx3_replay_timing_step *next=r->physical_inputs.steps+o->cursor;
 if(next->roster!=o->step.roster||next->legacy_tick!=m->tick)return ENOTSUP;
 struct ssx3_player *selected[6]={0};unsigned count=0;
 e=ssx3_player_manager_select_update_roster(m,selected,&count);if(e)return e;
 if(count!=o->image.roster_count)return ESTALE;
 for(unsigned i=0;i<count;i++)if(!selected[i]||selected[i]->selection_index!=o->image.roster[i].selection||
    selected[i]->manager_owner!=m||selected[i]->load_state!=7||selected[i]->load_reset_pending||selected[i]->load_error)return ESTALE;
 e=bindings(m,o,BIND_LIVE);if(e)return e;
 e=ssx3_player_manager_contact_handoff(m);if(e)return e;
 uint64_t age=o->clock.pause_ns-o->clock.origin_ns;
 if(age>end)return ERANGE;
 struct ssx3_native_fixed_clock clock={0};
 e=ssx3_native_fixed_clock_start(&clock,end-age,90,1);if(e)return e;
 uint64_t earned;e=ssx3_native_fixed_clock_observe(&clock,end,&earned);if(e)return e;
 if(earned!=o->clock.completed)return ESTALE;
 e=ssx3_native_fixed_clock_complete(&clock,earned);if(e)return e;
 e=ssx3_grid_actor_physics_rejoin(&g->actor_registry->actors,s,&o->step,&o->grid);if(e)return e;
 *domain=(struct ssx3_player_domain_timing){.clock=clock,.playback=o,.owner=s,.generation=m->physics_generation,
  .epoch=m->physics_epoch,.baseline_ns=clock.origin_ns,.baseline_row=row};
 m->physics_steps=clock.completed;m->physics_tick_present=1;m->last_physics_tick=o->step.legacy_tick;
 s->physics_hz=90;s->active=1;s->input_row=row;s->input_end=end;s->committed=clock.completed;o->domain=domain;
 return 0;
}
static int finish_loans(struct ssx3_replay_timed_state *o,int commit)
{
 for(unsigned i=0;i<o->image.group_count;i++)if(o->decoded[i].token){
  int e=commit?ssx3_native_decoded_input_commit(o->readers.group[i],o->decoded+i):
   ssx3_native_decoded_input_release(o->readers.group[i],o->decoded+i);
  if(e)return e;
 }
 if(o->literal.token)return ssx3_replay_literal_finish(o->readers.literal,&o->literal,commit);
 return 0;
}
int ssx3_replay_timed_inputs_begin(struct ssx3_native_gameplay_state *g,uint32_t roster,uint64_t world)
{
 if(!g||!g->players||!g->replay)return EINVAL;
 struct ssx3_player_manager *m=g->players;struct ssx3_native_replay *r=g->replay;
 struct ssx3_replay_timed_state *o=m->domain_timing.playback;
 struct ssx3_replay_timing_stream *s=&r->physical_inputs;
 if(!o||o!=r->timed_position||o->domain!=&m->domain_timing||o->recorded_cutoff||o->cursor!=s->cursor||
    s->read_mask||s->pending_active||r->physical_writer||r->seek||r->timeline||r->timed_request)return EBUSY;
 if(r->state!=1&&r->state!=2&&r->state!=4)return ENOTSUP;
 uint64_t cutoff=0;int e=ssx3_replay_timing_deadline(s,&o->clock,&cutoff);if(e)return e;
 const struct ssx3_replay_timing_step *next=s->steps+s->cursor;
 if(next->world_step!=world||next->step!=m->domain_timing.expected_step||next->legacy_tick!=m->tick||
    next->roster!=roster||roster!=o->step.roster||o->image.roster_count!=m->frame.count)return ESTALE;
 e=bindings(m,o,BIND_LIVE);if(e)return e;
 for(unsigned i=0;i<o->image.group_count;i++){
  e=ssx3_native_decoded_input_claim(o->readers.group[i],cutoff,o->decoded+i);
  if(e&&e!=EAGAIN)goto failed;
 }
 for(unsigned i=0;i<o->image.roster_count;i++){
  const struct ssx3_player_causal_replay_roster *v=o->image.roster+i;
  if(v->group!=SSX3_REPLAY_LITERAL_GROUP)continue;
  e=ssx3_replay_literal_claim(o->readers.literal,i,(unsigned)v->selection,m->frame.roster[i]->input->actions,cutoff,&o->literal);
  if(e)goto failed;
 }
 o->recorded_cutoff=cutoff;return 0;
failed:
 {int closed=finish_loans(o,0);return closed?closed:e;}
}
int ssx3_replay_timed_inputs_end(struct ssx3_native_gameplay_state *g,int commit)
{
 if(!g||!g->players||!g->replay)return EINVAL;
 struct ssx3_replay_timed_state *o=g->players->domain_timing.playback;
 struct ssx3_replay_timing_stream *s=&g->replay->physical_inputs;
 if(!o||o!=g->replay->timed_position||o->domain!=&g->players->domain_timing||o->cursor!=s->cursor)return ESTALE;
 if(!commit){
  int e=finish_loans(o,0);if(e)return e;
  ssx3_replay_timing_rollback(s);o->recorded_cutoff=0;return 0;
 }
 struct ssx3_replay_timing_stream staged=*s;struct ssx3_native_fixed_clock clock=o->clock;
 int e=ssx3_replay_timing_finish(&staged,&clock,o->recorded_cutoff);if(e)return e;
 struct ssx3_native_game_controls newer[6];unsigned carry=0;
 for(unsigned i=0;i<o->image.roster_count;i++)if(o->backlog[i].first){
  const struct ssx3_player_causal_replay_roster *v=o->image.roster+i;
  if(v->group>=o->image.group_count||v->port>=4)return ESTALE;
  if(o->decoded[v->group].token){
   const struct ssx3_native_decoded_snapshot *snapshot=NULL;
   e=ssx3_native_decoded_input_view(o->readers.group[v->group],o->decoded+v->group,&snapshot);if(e)return e;
   newer[i]=snapshot->channels[v->port];carry|=1u<<i;
  }
 }
 e=finish_loans(o,1);if(e)return e;
 for(unsigned i=0;i<o->image.roster_count;i++)if(o->backlog[i].first)
  ssx3_native_input_backlog_read(o->backlog+i,(carry&(1u<<i))?newer+i:NULL);
 o->clock=clock;o->step=s->steps[s->cursor];s->cursor=o->cursor=staged.cursor;s->read_mask=0;
 o->advanced=1;o->recorded_cutoff=0;return 0;
}

int ssx3_replay_timed_stop(struct ssx3_native_gameplay_state *g,enum ssx3_replay_boundary kind)
{
 if(!g||!g->replay||!g->replay->timed_position)return EINVAL;
 struct ssx3_native_replay *r=g->replay;
 struct ssx3_replay_timed_state *o=r->timed_position;
 o->boundary=kind;
 if(kind==SSX3_REPLAY_EPOCH||kind==SSX3_REPLAY_ROSTER){
  unsigned index=0;
  int e=ssx3_replay_timing_transition(&r->physical_inputs,r->reset_480,&index);
  if(!e){o->transition=index+1;return 0;}
  if(e!=ENODATA)return e;
 }
 if(kind==SSX3_REPLAY_END&&r->state==2&&r->statistics_gate_60d&&r->timed_return&&
    !r->input_gate_601&&!r->input_gate_602&&r->reset_480==r->reset_3c8&&r->reset_3c4==r->reset_3c8)return 0;
 if(kind!=SSX3_REPLAY_END||!r->statistics_gate_60c||r->state!=1)r->state=3;
 return 0;
}

int ssx3_replay_timed_request_stop(struct ssx3_native_gameplay_state *g,struct ssx3_replay_timed_state **boundary)
{
 if(!g||!g->players||!g->replay)return EINVAL;
 struct ssx3_native_replay *r=g->replay;
 struct ssx3_replay_timed_state *o=r->timed_position;
 struct ssx3_gameplay_schedule *s=&g->schedule;
 if(boundary&&*boundary){
  if(!o||*boundary!=o||!o->stop_requested)return ESTALE;
  if(!o->domain){
   if(!o->retire||o->suffix_pending||s->active||s->releasing||s->aborting||
      g->players->domain_timing.owner||g->players->domain_timing.playback)return ESTALE;
   *boundary=NULL;return 0;
  }
 }else if(boundary&&o&&o->stop_requested)return EBUSY;
 if(!o||o->domain!=&g->players->domain_timing||o->domain->owner!=s||o->domain->playback!=o||
    r->seek||r->timeline||r->timed_request||!s->active||!s->row_active||!o->domain->clock.paused||
    s->aborting||s->releasing||s->error||s->running||s->stage||
    o->cursor!=r->physical_inputs.cursor||o->recorded_cutoff)return ESTALE;
 o->stop_requested=1;if(boundary)*boundary=o;return 0;
}
void ssx3_replay_timed_cancel_stop(struct ssx3_native_gameplay_state *g,struct ssx3_replay_timed_state **boundary)
{
 if(!boundary||!*boundary)return;
 struct ssx3_replay_timed_state *o=*boundary;*boundary=NULL;
 if(g&&g->replay&&g->players&&g->replay->timed_position==o&&o->domain==&g->players->domain_timing&&
    o->domain->playback==o&&o->domain->owner==&g->schedule&&!o->retire)o->stop_requested=0;
}
int ssx3_replay_timed_frame(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->players||!g->replay)return EINVAL;
 struct ssx3_native_replay *r=g->replay;
 struct ssx3_player_manager *m=g->players;
 struct ssx3_replay_timed_state *o=r->timed_position;
 if(!o||o->domain!=&m->domain_timing||m->domain_timing.playback!=o||
    !g->schedule.row_active||!m->domain_timing.clock.paused||o->cursor!=r->physical_inputs.cursor||
    r->physical_writer||r->seek||r->timeline||r->control_exit_pending||r->physical_inputs.read_mask||
    r->physical_inputs.pending_active||r->file_capture||r->saved_restore||r->timed_request||
    r->recording_pending||r->recording_frame_error||o->recorded_cutoff||o->retire)return ESTALE;
 if(o->suffix_pending)return 0;
 if(r->reset_608>8)return ENOTSUP;
 if(r->input_stop_delay>0)--r->input_stop_delay;
 r->frame_flag_600=0;
 if(!m->physics_since_legacy){
  if(!g->schedule.suspended||r->state!=3||o->step.legacy_tick+1u!=m->tick)return ESTALE;
  if(o->stop_requested){o->retire=1;r->reset_608=0;return 0;}
  if(r->reset_608>=1&&r->reset_608<=4){o->retire=1;return 0;}
  if(r->reset_608==5||r->reset_608==6){r->state=r->reset_608==5?4:1;o->resume=1;}
  r->reset_608=0;return 0;
 }
 if((r->state!=1&&r->state!=2&&r->state!=4)||o->step.legacy_tick!=m->tick||
    o->boundary==SSX3_REPLAY_MORE||o->step.step!=m->physics_steps||r->reset_480==r->reset_3c8)return ESTALE;
 if((o->boundary==SSX3_REPLAY_END)!=(r->reset_480+1u==r->reset_3c8))return EILSEQ;
 o->suffix_pending=1;r->frame_flag_600=1;return 0;
}

int ssx3_replay_timed_suffix(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->players||!g->replay)return EINVAL;
 struct ssx3_native_replay *r=g->replay;
 struct ssx3_player_manager *m=g->players;
 struct ssx3_replay_timed_state *o=r->timed_position;
 if(!o||!o->suffix_pending||o->domain!=&m->domain_timing||m->domain_timing.playback!=o||
    o->step.legacy_tick+1u!=m->tick||m->physics_since_legacy||o->cursor!=r->physical_inputs.cursor||
    m->physics_steps!=o->step.step||!g->schedule.row_active)return ESTALE;
 ++r->reset_480;o->suffix_pending=0;
 if(o->stop_requested){o->retire=1;r->state=3;r->reset_608=0;return 0;}
 if(r->reset_608>=1&&r->reset_608<=4){o->retire=1;r->state=3;return 0;}
 if(r->reset_608==6||r->reset_608==7||r->state==4)r->state=3;
 else if(r->reset_608==5)r->state=4;
 r->reset_608=0;
 if(o->boundary!=SSX3_REPLAY_ROW){
  o->retire=1;
  return ssx3_replay_timed_stop(g,o->boundary);
 }
 return 0;
}
