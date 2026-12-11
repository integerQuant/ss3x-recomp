#include "native_player_causal_input.h"
#include "native_player_manager.h"
#include "native_player_lifecycle.h"
#include "native_player_human.h"
#include "native_player_input.h"
#include "native_player_step.h"
#include "native_process_input.h"
#include "native_ui_input.h"
#include "native_sound_cancel_outcome.h"
#include "native_gameplay_owner.h"
#include "native_replay_owner.h"
#include "native_game_process_context.h"
#include "native_process_callbacks.h"
#include "native_actor.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
struct causal_group {
 struct ssx3_native_process_input *source;
 struct ssx3_native_decoded_input *reader;
 struct ssx3_native_decoded_loan loan;
 unsigned used;
};
struct causal_binding {
 const struct ssx3_native_ui_controller *input;
 const struct ssx3_native_action_map *actions;
 struct ssx3_native_process_input *source;
 unsigned port,group;
};
struct ssx3_player_causal_inputs {
 struct causal_group groups[6];struct causal_binding bindings[6];
 struct ssx3_player_manager *manager;const void *domain_owner;uint64_t generation,epoch;
 struct ssx3_player *roster[6];unsigned count;uint32_t tick;
 uint64_t cutoff;unsigned prepared,closing;int operation_error,cleanup_error;
};
static int frame_valid(const struct ssx3_player_manager *m)
{
 if(!m||!m->constructed||!m->gameplay||!m->gameplay->process||!m->gameplay->process->callbacks||
    !m->gameplay->process->callbacks->actor)return EINVAL;
 if(!ssx3_native_actor_is_current(m->gameplay->process->callbacks->actor))return EPERM;
 if(!m->frame.active||!m->frame.domain||!m->frame.domain_owner||m->frame.stage!=3||m->frame.count>6||
    !m->frame_executing||!m->frame_operation||
    !ssx3_native_actor_operation_current(m->gameplay->process->callbacks->actor,m->frame_operation))return EBUSY;
 return 0;
}
static int pass_valid(const struct ssx3_player_manager *m,const struct ssx3_player_causal_inputs *o)
{
 int e=frame_valid(m);if(e)return e;
 if(o->manager!=m||o->generation!=m->physics_generation||o->epoch!=m->physics_epoch||
    o->domain_owner!=m->frame.domain_owner||o->count!=m->frame.count||o->tick!=m->frame.tick)return EBUSY;
 for(unsigned i=0;i<o->count;i++)if(o->roster[i]!=m->frame.roster[i])return EBUSY;
 return 0;
}
static int binding_check(const struct ssx3_native_ui_controller *input)
{
 if(!input||!input->source||input->source_port>=4)return ENOTSUP;
 if(!input->actions||!input->controls||!input->device)return ENODATA;
 if(input->device!=ssx3_native_process_input_controller(input->source,input->source_port)||
    input->controls!=ssx3_native_process_input_controls(input->source,input->source_port))return EINVAL;
 return 0;
}
static int group_close(struct ssx3_player_causal_inputs *o,struct causal_group *g)
{
 if(g->loan.token){int e=ssx3_native_decoded_input_release(g->reader,&g->loan);if(e){if(!o->cleanup_error)o->cleanup_error=e;return e;}}
 if(!g->reader){g->source=NULL;g->used=0;return 0;}
 int prior=ssx3_native_decoded_input_status(g->reader);if(prior&&!o->operation_error)o->operation_error=prior;
 int e=ssx3_native_decoded_input_cancel(&g->reader);
 if(e&&e!=EBUSY&&e!=EAGAIN&&(g->reader||e!=prior)&&!o->cleanup_error)o->cleanup_error=e;
 if(!g->reader){g->source=NULL;g->used=0;return 0;}
 return e?e:EBUSY;
}
int ssx3_player_causal_inputs_release(struct ssx3_player_causal_inputs *o)
{
 if(!o)return EINVAL;int first=0;
 for(unsigned i=0;i<6;i++)if(o->groups[i].loan.token){int e=ssx3_native_decoded_input_release(o->groups[i].reader,&o->groups[i].loan);if(e&&!first)first=e;}
 if(first){if(!o->cleanup_error)o->cleanup_error=first;return first;}
 memset(o->bindings,0,sizeof o->bindings);memset(o->roster,0,sizeof o->roster);o->count=0;o->tick=0;o->prepared=0;o->cutoff=0;return 0;
}
struct ssx3_player_causal_status ssx3_player_causal_inputs_status(const struct ssx3_player_causal_inputs *o)
{return o?(struct ssx3_player_causal_status){o->operation_error,o->cleanup_error}:(struct ssx3_player_causal_status){0};}
int ssx3_player_causal_inputs_prepare(struct ssx3_player_manager *m,struct ssx3_player_causal_inputs **slot,uint64_t cutoff)
{
 if(!slot)return EINVAL;int admission=frame_valid(m);if(admission)return admission;
 if(!*slot){*slot=calloc(1,sizeof **slot);if(!*slot)return ENOMEM;
  (*slot)->manager=m;(*slot)->domain_owner=m->frame.domain_owner;(*slot)->generation=m->physics_generation;(*slot)->epoch=m->physics_epoch;}
 struct ssx3_player_causal_inputs *o=*slot;if(o->manager!=m||o->generation!=m->physics_generation||o->epoch!=m->physics_epoch||o->domain_owner!=m->frame.domain_owner)return ESTALE;if(o->closing)return ECANCELED;
 if(o->operation_error)return o->operation_error;if(o->cleanup_error)return o->cleanup_error;
 if(o->prepared){int valid=pass_valid(m,o);return valid?valid:o->cutoff==cutoff?0:EBUSY;}
 for(unsigned i=0;i<6;i++)o->groups[i].used=0;
 memset(o->bindings,0,sizeof o->bindings);int e=0;
 for(unsigned i=0;i<m->frame.count;i++){
  struct ssx3_player *p=m->frame.roster[i];struct ssx3_player_human *h=NULL;
  e=ssx3_player_causal_human(p,&h);if(e)goto failed;if(!h)continue;
  if(h->replay_input){if(!m->gameplay->replay||h->replay_input_owner!=&m->gameplay->replay->input){e=EINVAL;goto failed;}
   e=ssx3_native_replay_input_admit90(m->gameplay->replay,h->replay_input);if(e)goto failed;}
  const struct ssx3_native_ui_controller *input=p->input;e=binding_check(input);if(e)goto failed;
  if(m->domain_timing.clock.active){unsigned k=0;while(k<6&&o->groups[k].source!=input->source)++k;
   if(k==6||!o->groups[k].reader){e=ESTALE;goto failed;}}
  o->bindings[i]=(struct causal_binding){input,input->actions,input->source,input->source_port,0};
  for(unsigned k=0;k<6;k++)if(o->groups[k].source==input->source)o->groups[k].used=1;
 }
 for(unsigned i=0;i<6;i++)if(o->groups[i].source&&!o->groups[i].used){e=group_close(o,&o->groups[i]);if(e)goto failed;}
 if(o->operation_error){e=o->operation_error;goto failed;}if(o->cleanup_error){e=o->cleanup_error;goto failed;}
 for(unsigned i=0;i<m->frame.count;i++)if(o->bindings[i].input){
  struct causal_binding *b=&o->bindings[i];unsigned k=0;
  while(k<6&&o->groups[k].source!=b->source)++k;
  if(k==6){k=0;while(k<6&&o->groups[k].source)++k;if(k==6){e=ENOSPC;goto failed;}o->groups[k].source=b->source;}
  o->groups[k].used=1;b->group=k;
 }
 for(unsigned i=0;i<6;i++)if(o->groups[i].used&&!o->groups[i].reader){
  uint64_t end=0,row=0;e=ssx3_native_process_input_seed_end(o->groups[i].source,&end,&row);if(e)goto failed;
  if(end!=cutoff){e=ESTALE;goto failed;}
  e=ssx3_native_process_input_decoded_open_seeded(o->groups[i].source,end,row,&o->groups[i].reader);if(e)goto failed;
 }
 for(unsigned i=0;i<6;i++)if(o->groups[i].used){
  e=ssx3_native_process_input_capture_barrier(o->groups[i].source,cutoff);if(e)goto failed;
 }
 for(unsigned i=0;i<6;i++)if(o->groups[i].used){struct causal_group *g=&o->groups[i];
  if(!m->domain_timing.clock.active)e=ssx3_native_decoded_input_held(g->reader,cutoff,&g->loan);
  else {e=ssx3_native_decoded_input_claim(g->reader,cutoff,&g->loan);
   if(e==EAGAIN){e=ssx3_native_decoded_input_held(g->reader,cutoff,&g->loan);if(e==ENODATA)e=EAGAIN;}}
  if(e)goto failed;
 }
 for(unsigned i=0;i<m->frame.count;i++)if(o->bindings[i].input){
  struct causal_binding *b=&o->bindings[i];const struct ssx3_native_decoded_snapshot *snapshot=NULL;
  e=ssx3_native_process_input_decoded_view(b->source,o->groups[b->group].reader,&o->groups[b->group].loan,&snapshot);if(e)goto failed;
  struct ssx3_native_ui_controller view=*b->input;view.controls=&snapshot->channels[b->port];
  struct ssx3_replay_input_record packet;e=ssx3_player_input_encode(&view,m->frame.roster[i]->physics.submode,&packet);if(e)goto failed;
 }
 o->count=m->frame.count;o->tick=m->frame.tick;for(unsigned i=0;i<o->count;i++)o->roster[i]=m->frame.roster[i];
 o->prepared=1;o->cutoff=cutoff;return 0;
failed:
 if(e!=EAGAIN&&e!=EBUSY&&!o->operation_error)o->operation_error=e;
 {int joined=ssx3_player_causal_inputs_release(o);return joined?joined:e;}
}
int ssx3_player_causal_inputs_baseline(struct ssx3_player_manager *m,struct ssx3_player_causal_inputs *o)
{
 if(!o||!o->prepared||o->closing)return EINVAL;int e=pass_valid(m,o);if(e)return e;
 if(m->domain_timing.inputs!=o||m->domain_timing.clock.active||m->frame.pose_count||
    m->state3_pose_frame.stage||m->state3_pose_frame.executing||m->state3_input.stage)return EBUSY;
 if(o->operation_error)return o->operation_error;if(o->cleanup_error)return o->cleanup_error;
 for(unsigned i=0;i<6;i++)if(o->groups[i].used){
  e=ssx3_native_process_input_capture_barrier(o->groups[i].source,o->cutoff);
  if(e){if(e!=EAGAIN&&e!=EBUSY&&!o->operation_error)o->operation_error=e;
   int released=ssx3_player_causal_inputs_release(o);return released?released:e;}
 }
 return ssx3_player_causal_inputs_release(o);
}
int ssx3_player_causal_inputs_sync(struct ssx3_player_manager *m,struct ssx3_player_causal_inputs *o,uint64_t cutoff)
{
 if(!m||!o||!m->constructed||!m->gameplay||!m->gameplay->process||!m->gameplay->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(m->gameplay->process->callbacks))return EPERM;
 if(o->manager!=m||o->domain_owner!=m->domain_timing.owner||o->generation!=m->physics_generation||o->epoch!=m->physics_epoch)return ESTALE;
 if(o->closing||m->domain_timing.closing)return ECANCELED;
 if(o->operation_error)return o->operation_error;if(o->cleanup_error)return o->cleanup_error;
 if(o->prepared)return o->operation_error=EBUSY;
 if(m->frame.active||m->state3_pose_frame.stage||m->state3_pose_frame.executing)return EBUSY;
 for(unsigned i=0;i<6;i++)if(o->groups[i].reader){struct causal_group *g=&o->groups[i];
  if(g->loan.token)return o->operation_error=EBUSY;
  int e=ssx3_native_process_input_decoded_sync(g->source,g->reader,cutoff);
  int retained=ssx3_native_decoded_input_status(g->reader);
  if(!retained)retained=ssx3_native_process_input_consume_status(g->source);
  if(retained&&!o->operation_error)o->operation_error=retained;
  if(e){if(e!=EAGAIN&&e!=EBUSY&&!o->operation_error)o->operation_error=e;return o->operation_error?o->operation_error:e;}
 }
 return 0;
}
int ssx3_player_causal_inputs_commit(struct ssx3_player_manager *m,struct ssx3_player_causal_inputs *o)
{
 if(!o||!o->prepared||o->closing)return EINVAL;int valid=pass_valid(m,o);if(valid)return valid;
 if(m->domain_timing.inputs!=o||!m->state3_pose_frame.executing||m->state3_pose_frame.stage!=1||
    m->state3_input.stage!=2||m->state3_input.index!=m->frame.count||m->state3_pose_frame.time.rate!=90||
    m->state3_pose_frame.cutoff_ns!=o->cutoff)return EBUSY;
 valid=ssx3_player_step_validate(m);if(valid)return valid;if(o->operation_error)return o->operation_error;if(o->cleanup_error)return o->cleanup_error;
 for(unsigned i=0;i<6;i++)if(o->groups[i].loan.token){struct causal_group *g=&o->groups[i];
  int e=g->loan.kind==1?ssx3_native_decoded_input_commit(g->reader,&g->loan):ssx3_native_decoded_input_release(g->reader,&g->loan);
  if(e){o->operation_error=e;return e;}}
 memset(o->bindings,0,sizeof o->bindings);memset(o->roster,0,sizeof o->roster);o->count=0;o->tick=0;o->prepared=0;o->cutoff=0;return 0;
}
int ssx3_player_causal_inputs_close(struct ssx3_player_causal_inputs **slot,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!slot)return EINVAL;
 struct ssx3_player_causal_inputs *o=*slot;if(!o){out->completed=1;return 0;}o->closing=1;int waiting=0;
 for(unsigned i=0;i<6;i++)if(o->groups[i].source||o->groups[i].reader||o->groups[i].loan.token){int e=group_close(o,&o->groups[i]);if(e&&!waiting)waiting=e;}
 out->operation_error=o->operation_error;out->cleanup_error=o->cleanup_error;
 if(waiting){out->pending=!out->operation_error&&!out->cleanup_error&&(waiting==EBUSY||waiting==EAGAIN);return waiting;}
 out->completed=1;free(o);*slot=NULL;return out->cleanup_error;
}
int ssx3_player_causal_input_view(struct ssx3_player_manager *m,struct ssx3_player *p,uint64_t cutoff,struct ssx3_native_ui_controller *out)
{
 if(!m||!p||!out)return EINVAL;struct ssx3_player_causal_inputs *o=m->domain_timing.inputs;
 if(!o||!o->prepared||o->closing||o->cutoff!=cutoff)return EBUSY;
 int valid=pass_valid(m,o);if(valid)return valid;uint64_t actual=0;
 valid=ssx3_player_step_input_cutoff(m,p,&actual);if(valid)return valid;if(actual!=cutoff)return EBUSY;
 unsigned i=0;while(i<m->frame.count&&m->frame.roster[i]!=p)++i;if(i>=m->frame.count)return EBUSY;
 struct causal_binding *b=&o->bindings[i];if(!b->input||p->input!=b->input||b->input->actions!=b->actions||b->input->source!=b->source||b->input->source_port!=b->port)return EBUSY;
 int e=binding_check(b->input);if(e)return e;struct causal_group *g=&o->groups[b->group];
 const struct ssx3_native_decoded_snapshot *snapshot=NULL;e=ssx3_native_process_input_decoded_view(b->source,g->reader,&g->loan,&snapshot);if(e)return e;
 if(snapshot->end_ns>cutoff)return EBUSY;*out=*b->input;out->controls=&snapshot->channels[b->port];return 0;
}
