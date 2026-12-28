#include "replay/player_causal_replay.h"
#include "platform/common/frame_profile.h"
#include "replay/replay_file.h"
#include "replay/player_causal_input.h"
#include "player/manager/manager.h"
#include "player/manager/frame.h"
#include "player/state/lifecycle.h"
#include "physics/control/human.h"
#include "physics/control/input.h"
#include "player/physics/step.h"
#include "input/process_input.h"
#include "frontend/ui/input.h"
#include "audio/process/sound_cancel_outcome.h"
#include "gameplay/session/owner.h"
#include "replay/replay_owner.h"
#include "services/process/game_process_context.h"
#include "services/process/process_callbacks.h"
#include "services/process/actor.h"
#include "gameplay/course/course_input.h"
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
 struct ssx3_course_input_controller *literal;
 struct ssx3_native_game_controls controls;
 uint64_t revision;
 struct ssx3_native_pad_cursor cursor;
 struct ssx3_native_pad_window pad;
};
struct causal_route {
 uint64_t generation;
 const struct ssx3_native_ui_controller *binding;
 const struct ssx3_native_action_map *actions;
 unsigned port,group;
 struct ssx3_native_input_backlog pending;
 struct ssx3_native_pad_cursor cursor;
};
struct ssx3_player_causal_inputs {
 struct causal_route routes[6];
 struct causal_group groups[6];struct causal_binding bindings[6];
 struct ssx3_player_manager *manager;const void *domain_owner;uint64_t generation,epoch;
 struct ssx3_player *roster[6];unsigned count;uint32_t tick;
 uint64_t cutoff;unsigned prepared,closing;int operation_error,cleanup_error;
 struct ssx3_course_input_controller *literals[6];
 uint64_t cancelled_literals;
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
 for(unsigned i=0;i<6;i++)if(o->bindings[i].literal&&o->bindings[i].revision){
  int e=ssx3_native_gameplay_course_input_literal_release(o->bindings[i].literal,o,o->bindings[i].revision);
  if(e){if(!first)first=e;}else o->bindings[i].revision=0;
 }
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
   e=ssx3_player_domain_channel(m,h->replay_input,0);if(e)goto failed;}
  const struct ssx3_native_ui_controller *input=p->input;
  if(input&&!input->source){
   struct causal_binding *b=&o->bindings[i];b->input=input;b->actions=input->actions;
   e=ssx3_player_causal_literal(p,&b->literal,&b->controls,&b->revision);if(e)goto failed;
   b->revision=0;
   if(o->literals[i]&&o->literals[i]!=b->literal){e=ESTALE;goto failed;}
   e=ssx3_native_gameplay_course_input_literal_begin(m->gameplay,b->literal,input,o,cutoff,&b->controls,&b->revision);if(e)goto failed;
   o->literals[i]=b->literal;
   continue;
  }
  e=binding_check(input);if(e)goto failed;
  if(!h->input_delivery.generation||h->input_delivery.retiring){e=ECANCELED;goto failed;}
  struct causal_route *route=&o->routes[i];
  if(m->domain_timing.clock.active&&(route->generation!=h->input_delivery.generation||route->binding!=input||
     route->actions!=input->actions||route->port!=input->source_port)){e=ESTALE;goto failed;}
  if(!m->domain_timing.clock.active)*route=(struct causal_route){.generation=h->input_delivery.generation,
   .binding=input,.actions=input->actions,.port=input->source_port};
  if(m->domain_timing.clock.active){unsigned k=0;while(k<6&&o->groups[k].source!=input->source)++k;
   if(k==6||!o->groups[k].reader){e=ESTALE;goto failed;}}
  o->bindings[i]=(struct causal_binding){input,input->actions,input->source,input->source_port,0};
  for(unsigned k=0;k<6;k++)if(o->groups[k].source==input->source)o->groups[k].used=1;
 }
 for(unsigned i=0;i<6;i++)if(o->routes[i].generation&&!o->bindings[i].source){
  if(m->domain_timing.clock.active){e=ESTALE;goto failed;}
  o->routes[i]=(struct causal_route){0};
 }
 for(unsigned i=0;i<6;i++)if(o->groups[i].source&&!o->groups[i].used){e=group_close(o,&o->groups[i]);if(e)goto failed;}
 if(o->operation_error){e=o->operation_error;goto failed;}if(o->cleanup_error){e=o->cleanup_error;goto failed;}
 for(unsigned i=0;i<m->frame.count;i++)if(o->bindings[i].input&&!o->bindings[i].literal){
  struct causal_binding *b=&o->bindings[i];unsigned k=0;
  while(k<6&&o->groups[k].source!=b->source)++k;
  if(k==6){k=0;while(k<6&&o->groups[k].source)++k;if(k==6){e=ENOSPC;goto failed;}o->groups[k].source=b->source;}
  if(m->domain_timing.clock.active&&o->routes[i].group!=k){e=ESTALE;goto failed;}
  o->groups[k].used=1;b->group=k;o->routes[i].group=k;
 }
 for(unsigned i=0;i<6;i++)if(o->groups[i].used&&!o->groups[i].reader){
  uint64_t end=0,row=0;e=ssx3_native_process_input_consumed_end(o->groups[i].source,&end,&row);if(e)goto failed;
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
  struct ssx3_native_ui_controller view=*b->input;
  if(b->literal)view.controls=&b->controls;
  else {e=ssx3_native_process_input_decoded_view(b->source,o->groups[b->group].reader,&o->groups[b->group].loan,&snapshot);if(e)goto failed;view.controls=&snapshot->channels[b->port];}
  if(!b->literal){
   struct ssx3_player_human *human=NULL;e=ssx3_player_causal_human(m->frame.roster[i],&human);if(e)goto failed;
   if(!human){e=ESTALE;goto failed;}
   if(human->input_delivery.backlog.first){e=ssx3_native_input_backlog_view(&human->input_delivery.backlog,&view);if(e)goto failed;}
   else if(m->domain_timing.clock.active&&!m->domain_timing.playback){
    b->controls=*view.controls;
    if(ssx3_native_process_input_pad(b->source,b->port,cutoff,&o->routes[i].cursor,&b->cursor,&b->controls,&b->pad))
     view.controls=&b->controls;
   }
  }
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
 for(unsigned i=0;i<o->count;i++)o->routes[i].cursor.cutoff_ns=o->cutoff;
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
 for(unsigned i=0;i<6;i++)o->routes[i].cursor=(struct ssx3_native_pad_cursor){.cutoff_ns=cutoff};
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
 for(unsigned i=0;i<o->count;i++){
  o->routes[i].cursor=o->bindings[i].cursor;
  o->routes[i].cursor.cutoff_ns=o->cutoff;
 }
 return ssx3_player_causal_inputs_release(o);
}
int ssx3_player_causal_inputs_handoff(struct ssx3_player_causal_inputs *o,uint64_t cutoff)
{
 if(!o||!o->manager||!o->manager->gameplay)return EINVAL;
 if(o->operation_error)return o->operation_error;if(o->cleanup_error)return o->cleanup_error;
 struct ssx3_player_manager *m=o->manager;
 if(o->prepared||o->closing||m->frame.active||m->domain_timing.inputs!=o)return EBUSY;
 if(o->generation!=m->physics_generation||o->epoch!=m->physics_epoch||o->domain_owner!=&m->gameplay->schedule)return ESTALE;
 struct ssx3_player *roster[6]={0};unsigned count=0;
 int e=ssx3_player_manager_select_update_roster(m,roster,&count);if(e)return e;
 struct ssx3_native_input_delivery *targets[6]={0};uint64_t rows[6]={0};
 for(unsigned i=0;i<6;i++){
  struct causal_route *r=&o->routes[i];
  if(r->generation){
   if(i>=count||roster[i]->manager_owner!=m||roster[i]->input!=r->binding)return ESTALE;
   struct ssx3_player_human *h=NULL;e=ssx3_player_causal_human(roster[i],&h);if(e)return e;
   if(!h||h->input_delivery.generation!=r->generation||h->input_delivery.retiring||r->group>=6||
      r->binding->source!=o->groups[r->group].source||r->binding->actions!=r->actions||r->binding->source_port!=r->port)return ESTALE;
   e=binding_check(r->binding);if(e)return e;
   targets[i]=&h->input_delivery;
   for(unsigned j=0;j<i;j++)if(targets[j]==targets[i])return EEXIST;
   if(targets[i]->active||targets[i]->token)return EBUSY;
   if(targets[i]->backlog.first){struct ssx3_native_ui_controller view=*r->binding;
    e=ssx3_native_input_backlog_view(&targets[i]->backlog,&view);if(e)return e;}
  }
  if(o->groups[i].loan.token)return EBUSY;
  if(o->groups[i].reader){
   uint64_t end=0;e=ssx3_native_process_input_capture_barrier(o->groups[i].source,cutoff);if(e)return e;
   e=ssx3_native_process_input_consumed_end(o->groups[i].source,&end,&rows[i]);
   if(e==EBUSY&&!ssx3_native_process_input_consume_status(o->groups[i].source))return EAGAIN;
   if(e)return e;
   if(end!=cutoff||!rows[i])return ESTALE;
  }
  if(o->literals[i]){e=ssx3_native_gameplay_course_input_literal_transfer(m->gameplay,&o->literals[i],o,0);if(e)return e;}
 }
 for(unsigned i=0;i<6;i++)if(o->groups[i].reader){
  struct causal_group *g=&o->groups[i];
  for(;;){
   e=ssx3_native_decoded_input_claim(g->reader,cutoff,&g->loan);
   if(e==EAGAIN)break;if(e)return o->operation_error=e;
   const struct ssx3_native_decoded_snapshot *snapshot=NULL;
   e=ssx3_native_process_input_decoded_view(g->source,g->reader,&g->loan,&snapshot);if(e)return o->operation_error=e;
   if(snapshot->sequence>=rows[i]){
    e=ssx3_native_decoded_input_release(g->reader,&g->loan);if(e)return o->cleanup_error=e;
    break;
   }
   struct ssx3_native_input_backlog batch[6]={0};unsigned recipients=0;
   for(unsigned j=0;j<6;j++)if(targets[j]&&o->routes[j].group==i){
    struct causal_route *r=&o->routes[j];struct ssx3_native_ui_controller view=*r->binding;
    view.controls=&snapshot->channels[r->port];
    struct ssx3_replay_input_record packet;e=ssx3_player_input_encode(&view,roster[j]->physics.submode,&packet);if(e)break;
    e=ssx3_native_input_backlog_push(&batch[j],&view);if(e)break;
    ++recipients;
   }
   if(!e)e=recipients?ssx3_native_decoded_input_commit(g->reader,&g->loan):ESTALE;
   for(unsigned j=0;j<6;j++){
    if(e)ssx3_native_input_backlog_read(&batch[j],NULL);
    else ssx3_native_input_backlog_move(&o->routes[j].pending,&batch[j]);
   }
   if(e)return o->operation_error=e;
  }
 }
 for(unsigned i=0;i<6;i++)if(targets[i])ssx3_native_input_backlog_move(&targets[i]->backlog,&o->routes[i].pending);
 return 0;
}
int ssx3_player_causal_inputs_close(struct ssx3_player_causal_inputs **slot,struct ssx3_sound_cancel_outcome *out,uint64_t *cancelled)
{
 if(!cancelled)return EINVAL;*cancelled=0;
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!slot)return EINVAL;
 struct ssx3_player_causal_inputs *o=*slot;if(!o){out->completed=1;return 0;}o->closing=1;int waiting=0;
 {int e=ssx3_player_causal_inputs_release(o);if(e){out->operation_error=o->operation_error;out->cleanup_error=o->cleanup_error;return e;}}
 for(unsigned i=0;i<6;i++)if(o->groups[i].source||o->groups[i].reader||o->groups[i].loan.token){int e=group_close(o,&o->groups[i]);if(e&&!waiting)waiting=e;}
 for(unsigned i=0;i<6;i++)if(o->literals[i]){
  struct ssx3_native_gameplay_state *g=o->manager->gameplay;uint64_t count=0;
  int e=g&&o->domain_owner==&g->schedule&&g->schedule.releasing&&!g->schedule.aborting?
   ssx3_native_gameplay_course_input_literal_transfer(g,&o->literals[i],o,1):
   ssx3_native_gameplay_course_input_literal_cancel(&o->literals[i],o,&count);
  o->cancelled_literals+=count;
  if(e){if(!o->cleanup_error)o->cleanup_error=e;if(!waiting)waiting=e;}
 }
 out->operation_error=o->operation_error;out->cleanup_error=o->cleanup_error;
 if(waiting){out->pending=!out->operation_error&&!out->cleanup_error&&(waiting==EBUSY||waiting==EAGAIN);return waiting;}
 for(unsigned i=0;i<6;i++)if(o->routes[i].pending.first){
  int e=ssx3_native_input_backlog_cancel(&o->routes[i].pending,&o->manager->deferred_controls_cancelled);
  if(e){if(!o->cleanup_error)o->cleanup_error=e;out->cleanup_error=o->cleanup_error;return e;}
 }
 *cancelled=o->cancelled_literals;out->completed=1;free(o);*slot=NULL;return out->cleanup_error;
}
int ssx3_player_causal_input_view(struct ssx3_player_manager *m,struct ssx3_player *p,uint64_t cutoff,struct ssx3_native_ui_controller *out)
{
 if(!m||!p||!out)return EINVAL;struct ssx3_player_causal_inputs *o=m->domain_timing.inputs;
 if(!o||!o->prepared||o->closing||o->cutoff!=cutoff)return EBUSY;
 int valid=pass_valid(m,o);if(valid)return valid;uint64_t actual=0;
 valid=ssx3_player_step_input_cutoff(m,p,&actual);if(valid)return valid;if(actual!=cutoff)return EBUSY;
 unsigned i=0;while(i<m->frame.count&&m->frame.roster[i]!=p)++i;if(i>=m->frame.count)return EBUSY;
 struct causal_binding *b=&o->bindings[i];if(!b->input||p->input!=b->input||b->input->actions!=b->actions||b->input->source!=b->source||b->input->source_port!=b->port)return EBUSY;
 if(b->literal){struct ssx3_course_input_controller *controller=NULL;struct ssx3_native_game_controls controls;uint64_t revision=0;
  int e=ssx3_player_causal_literal(p,&controller,&controls,&revision);if(e)return e;
  if(controller!=b->literal||revision<b->revision)return ESTALE;*out=*b->input;out->controls=&b->controls;return 0;
 }
 int e=binding_check(b->input);if(e)return e;struct causal_group *g=&o->groups[b->group];
 const struct ssx3_native_decoded_snapshot *snapshot=NULL;e=ssx3_native_process_input_decoded_view(b->source,g->reader,&g->loan,&snapshot);if(e)return e;
 if(snapshot->end_ns>cutoff)return EBUSY;
 *out=*b->input;out->controls=b->cursor.token?&b->controls:&snapshot->channels[b->port];return 0;
}
int ssx3_player_causal_input_read(struct ssx3_player_manager *m,struct ssx3_player *p)
{
 if(!p)return EINVAL;
 if(!m||!m->state3_pose_frame.executing||m->state3_pose_frame.time.rate!=90)return ssx3_player_literal_read_legacy(p);
 struct ssx3_player_causal_inputs *o=m->domain_timing.inputs;if(!o||!o->prepared)return EBUSY;
 int e=pass_valid(m,o);if(e)return e;unsigned i=m->state3_input.index;
 if(i>=o->count||o->roster[i]!=p)return EBUSY;struct causal_binding *b=&o->bindings[i];
 if(!b->literal){
  struct ssx3_player_human *h=NULL;e=ssx3_player_causal_human(p,&h);if(e)return e;
  if(!h||o->routes[i].generation!=h->input_delivery.generation)return ESTALE;
  if(ssx3_frame_profile_enabled()){
   const struct ssx3_native_decoded_loan *loan=&o->groups[b->group].loan;
   const struct ssx3_native_decoded_snapshot *row=loan->snapshot;
   const struct ssx3_native_physics_stamp *stamp=&m->state3_pose_frame.stamp;
   if(row)ssx3_frame_profile_log("NATIVE_STEP_INPUT monotonic_ns=%llu owner=%llu epoch=%llu step=%llu tick=%u index=%u mode=%d row=%llu begin_ns=%llu end_ns=%llu cutoff_ns=%llu held=%u backlog=%u poll_ns=%llu polls=%u taps=%u\n",
    (unsigned long long)ssx3_frame_profile_clock(CLOCK_MONOTONIC),(unsigned long long)stamp->owner,
    (unsigned long long)stamp->epoch,(unsigned long long)stamp->step,stamp->legacy_tick,i,p->physics.mode,
    (unsigned long long)row->sequence,(unsigned long long)row->begin_ns,(unsigned long long)row->end_ns,
    (unsigned long long)o->cutoff,(unsigned)(loan->kind==2),(unsigned)(h->input_delivery.backlog.first!=NULL),
    (unsigned long long)b->pad.last.end_ns,b->pad.polls,b->pad.taps);
  }
  if(h->input_delivery.backlog.first){
   struct causal_group *g=&o->groups[b->group];const struct ssx3_native_decoded_snapshot *snapshot=NULL;
   e=ssx3_native_process_input_decoded_view(b->source,g->reader,&g->loan,&snapshot);if(e)return e;
   ssx3_native_input_backlog_read(&h->input_delivery.backlog,g->loan.kind==1?&snapshot->channels[b->port]:NULL);
  }
  return 0;
 }
 e=ssx3_native_gameplay_course_input_literal_read(b->literal,o,b->revision);
 if(!e)for(unsigned j=0;j<24;j++)b->controls.controls[j].pressed=b->controls.controls[j].released=b->controls.controls[j].repeat=0;
 return e;
}
static int checkpoint_inputs(struct ssx3_player_manager *m,const void *owner,uint64_t cutoff,
 struct ssx3_player_causal_replay_image *out,const struct ssx3_player_causal_replay_image *held)
{
 if(!m||!owner||(!out&&!held)||!m->gameplay||!m->gameplay->process||!m->gameplay->process->callbacks)return EINVAL;
 if(!ssx3_native_actor_is_current(m->gameplay->process->callbacks->actor))return EPERM;
 struct ssx3_player_domain_timing *t=&m->domain_timing;
 struct ssx3_player_causal_inputs *o=t->inputs;
 if(!o||o->manager!=m||owner!=&m->gameplay->schedule||o->domain_owner!=owner||t->owner!=owner||
    o->generation!=m->physics_generation||o->epoch!=m->physics_epoch)return ESTALE;
 if(o->operation_error)return o->operation_error;if(o->cleanup_error)return o->cleanup_error;
 if(o->closing||o->prepared||m->frame.active||t->prepared||!t->clock.paused||t->clock.pause_ns!=cutoff)return EBUSY;
 struct ssx3_player *roster[6]={0};unsigned count=0,groups=0,index[6]={0};
 int e=ssx3_player_manager_select_update_roster(m,roster,&count);if(e)return e;
 if(!count||count>6)return ESTALE;
 for(unsigned i=0;i<6;i++){
  if((out&&(out->roster[i].actions||out->roster[i].rows))||o->groups[i].loan.token||o->routes[i].pending.first)return EBUSY;
  if(!!o->groups[i].reader!=!!o->groups[i].source||(i>=count&&(o->literals[i]||o->routes[i].generation)))return ESTALE;
 }
 struct ssx3_player_causal_replay_image *image=calloc(1,sizeof *image);if(!image)return ENOMEM;
 image->version=1;image->roster_count=count;
 struct ssx3_native_process_input_replay_capture items[6]={0};
 for(unsigned i=0;i<6;i++)if(o->groups[i].reader){
  index[i]=groups;items[groups]=(struct ssx3_native_process_input_replay_capture){
   o->groups[i].source,o->groups[i].reader,image->groups+groups};++groups;
 }
 image->group_count=groups;
 if(held&&(count!=held->roster_count||groups!=held->group_count)){e=ESTALE;goto done;}
 for(unsigned i=0;i<count;i++){
  struct ssx3_player *p=roster[i];struct ssx3_player_human *h=NULL;
  if(!p||p->manager_owner!=m){e=ESTALE;goto done;}
  struct ssx3_player_causal_replay_roster *r=image->roster+i;
  r->selection=p->selection_index;r->group=r->port=UINT32_MAX;
  const struct ssx3_player_causal_replay_roster *before=held?held->roster+i:NULL;
  if(before&&before->selection!=r->selection){e=ESTALE;goto done;}
  const struct causal_route *route=o->routes+i;
  e=ssx3_player_causal_human(p,&h);if(e)goto done;
  if(!h){if(route->generation||o->literals[i]||(before&&before->group!=UINT32_MAX)){e=ESTALE;goto done;}continue;}
  const struct ssx3_native_ui_controller *input=p->input;
  if(h->replay_input){
   struct ssx3_native_replay *replay=m->gameplay->replay;
   if(!replay||h->replay_input_owner!=&replay->input||
      (replay->input.channels[0]!=h->replay_input&&replay->input.channels[1]!=h->replay_input)){e=ESTALE;goto done;}
   if(h->replay_input->count||h->replay_input->cursor||h->replay_input->remaining){e=ENOTSUP;goto done;}
  }
  if(!input||h->input_delivery.active||h->input_delivery.token||h->input_delivery.retiring){e=EBUSY;goto done;}
  if(before){
   e=ssx3_player_causal_replay_match(input->actions,before->actions,before->actions_size);if(e)goto done;
  }else{
   void *actions=NULL;e=ssx3_player_causal_replay_actions(input->actions,&actions,&r->actions_size);if(e)goto done;
   r->actions=actions;
  }
  if(!input->source){
   struct ssx3_course_input_controller *literal=NULL;struct ssx3_native_game_controls v;uint64_t revision;
   e=ssx3_player_causal_literal(p,&literal,&v,&revision);if(e)goto done;
   if(route->generation||o->literals[i]!=literal||h->input_delivery.backlog.first){e=ESTALE;goto done;}
   if(before){if(before->group!=SSX3_REPLAY_LITERAL_GROUP){e=ESTALE;goto done;}continue;}
   r->group=SSX3_REPLAY_LITERAL_GROUP;
   e=ssx3_native_course_literal_capture(m->gameplay,literal,input,o,t->baseline_ns,r);if(e)goto done;
  }else{
   e=binding_check(input);if(e)goto done;
   if(!route->generation||route->generation!=h->input_delivery.generation||o->literals[i]||
      route->group>=6||route->binding!=input||route->actions!=input->actions||
      route->port!=input->source_port||o->groups[route->group].source!=input->source){e=ESTALE;goto done;}
   r->group=index[route->group];r->port=route->port;
   if(before){if(before->group!=r->group||before->port!=r->port){e=ESTALE;goto done;}continue;}
   e=ssx3_native_input_backlog_capture(&h->input_delivery.backlog,input,r);if(e)goto done;
  }
 }
 if(held)goto done;
 if(groups)e=ssx3_native_process_input_decoded_replay_capture_batch(items,groups,t->baseline_ns,cutoff);
 if(!e)e=ssx3_player_causal_replay_validate(image);
 if(!e){*out=*image;memset(image,0,sizeof *image);}
done:ssx3_player_causal_replay_image_close(image);free(image);return e;
}
int ssx3_player_causal_replay_capture(struct ssx3_player_manager *m,const void *owner,uint64_t cutoff,
 struct ssx3_player_causal_replay_image *out)
{return checkpoint_inputs(m,owner,cutoff,out,NULL);}
int ssx3_player_causal_replay_recheck(struct ssx3_player_manager *m,const void *owner,uint64_t cutoff,
 const struct ssx3_player_causal_replay_image *held)
{return checkpoint_inputs(m,owner,cutoff,NULL,held);}
