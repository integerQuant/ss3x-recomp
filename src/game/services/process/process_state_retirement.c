#include "services/process/process_state_retirement.h"
#include "services/process/game_process_input.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "frontend/startup/abort.h"
#include "frontend/alternate/state.h"
#include "gameplay/session/production_game_module.h"
#include "services/process/execution_manager.h"
#include "services/process/process_callbacks.h"
#include <errno.h>
#include <string.h>

static int has_owners(struct ssx3_native_game_process_input *engine,struct ssx3_native_first_state_process *frontend)
{
 struct ssx3_native_game_process_context *p=frontend->process_context;
 return engine->loop.current||engine->loop.next||frontend->published_frontend||
  frontend->published_next_frontend||frontend->constructing_frontend||
  (p&&(p->module_owner||p->gameplay||p->published_game_module));
}
static int worker_pending(struct ssx3_native_game_process_input *engine)
{
 struct ssx3_native_execution_manager *actual=engine->input?ssx3_native_process_input_execution(engine->input):NULL;
 return (engine->loop.execution&&ssx3_native_execution_manager_pending(engine->loop.execution))||
  (actual&&actual!=engine->loop.execution&&ssx3_native_execution_manager_pending(actual));
}
static int admission(struct ssx3_native_game_process_input *engine,struct ssx3_native_first_state_process *frontend)
{
 struct ssx3_native_game_loop *loop=&engine->loop;struct ssx3_native_game_process_context *p=frontend->process_context;
 if(!loop->callbacks||!ssx3_process_callbacks_is_actor(loop->callbacks))return EPERM;
 if(!p||frontend->game_loop!=loop||p->engine!=engine||p->frontend!=frontend||
    p->callbacks!=loop->callbacks||ssx3_native_game_process_current()!=p)return EINVAL;
 if(engine->input){struct ssx3_native_execution_manager *actual=ssx3_native_process_input_execution(engine->input);
  if(actual!=loop->execution)return EBUSY;}
 if(loop->execution&&ssx3_native_execution_manager_pending(loop->execution))return EBUSY;
 if(loop->current&&loop->current==loop->next)return EBUSY;
 if(frontend->published_next_frontend&&!ssx3_native_alt_frontend_is(frontend->published_next_frontend,frontend))return ENOTSUP;
 return 0;
}
static int consume_result(struct ssx3_native_process_state_retirement *o,struct ssx3_native_game_state_result r)
{
 if(!r.consumed)return r.native_error?r.native_error:EIO;
 if(r.native_error&&!o->consumed_error)o->consumed_error=r.native_error;
 if(r.native_error&&!o->cleanup_error)o->cleanup_error=r.native_error;
 return 0;
}
static int retire_module(struct ssx3_native_process_state_retirement *o,struct ssx3_native_game_state *s)
{
 struct ssx3_native_module_retirement_outcome child={0};
 struct ssx3_native_game_state_result r=ssx3_native_production_game_module_abort_continue(s,&child);
 if(child.operation_error&&!o->operation_error)o->operation_error=child.operation_error;
 if(child.frame_operation_error){
  if(!o->module_frame_operation_error){o->module_frame_operation_error=child.frame_operation_error;o->module_frame_host_cancelled=child.frame_host_cancelled;}
  else if(o->module_frame_host_cancelled&&(!child.frame_host_cancelled||child.frame_operation_error!=o->module_frame_operation_error)&&!o->module_other_operation_error)
   o->module_other_operation_error=child.frame_operation_error;
 }
 if(child.other_operation_error&&!o->module_other_operation_error)o->module_other_operation_error=child.other_operation_error;
 if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
 if(!child.completed)return r.native_error?r.native_error:EBUSY;
 if(r.native_error&&!o->consumed_error)o->consumed_error=r.native_error;
 return 0;
}
static int retire_first(struct ssx3_native_process_state_retirement *o,struct ssx3_native_first_state *s)
{
 struct ssx3_native_first_state_process *frontend=o->frontend;
 if(s->process!=frontend)return EINVAL;
 int constructing=frontend->constructing_frontend==s;
 struct ssx3_native_game_state_result r=ssx3_native_first_state_abort_for_process_close(s);
 if(r.consumed&&constructing)frontend->constructing_frontend=NULL;
 return consume_result(o,r);
}
static int retire_slot(struct ssx3_native_process_state_retirement *o,struct ssx3_native_game_state **slot,int current)
{
 struct ssx3_native_game_state *s=*slot;struct ssx3_native_first_state_process *frontend=o->frontend;
 if(!s)return 0;
 int e;
 if(frontend->published_frontend&&s==&frontend->published_frontend->state)e=retire_first(o,frontend->published_frontend);
 else if(frontend->constructing_frontend&&s==&frontend->constructing_frontend->state)e=retire_first(o,frontend->constructing_frontend);
 else if(ssx3_native_production_game_module_is(s))e=retire_module(o,s);
 else if(ssx3_native_alt_frontend_is(s,frontend))e=consume_result(o,s->ops->destroy(s));
 else {
  if(!s->ops||!s->ops->destroy||(current&&!s->ops->stop))return ENOTSUP;
  if(s->source_actor!=o->engine->loop.callbacks->actor)return EPERM;
  if(current&&!o->current_stopped){struct ssx3_native_game_state_result r=s->ops->stop(s);
   if(!r.stopped)return r.native_error?r.native_error:EBUSY;
   if(r.native_error&&!o->consumed_error)o->consumed_error=r.native_error;
   if(r.native_error&&!o->cleanup_error)o->cleanup_error=r.native_error;o->current_stopped=1;}
  if(*slot!=s)return EBUSY;
  e=consume_result(o,s->ops->destroy(s));
 }
 if(e)return e;
 if(*slot!=s)return EBUSY;
 *slot=NULL;return 0;
}
int ssx3_native_process_state_retirement_continue(struct ssx3_native_process_state_retirement *o,
 struct ssx3_native_game_process_input *engine,struct ssx3_native_first_state_process *frontend,int *done)
{
 if(!o||!engine||!frontend||!done)return EINVAL;*done=0;
 if(o->engine&&(o->engine!=engine||o->frontend!=frontend))return EBUSY;
 if(o->complete){if(has_owners(engine,frontend)||worker_pending(engine))return EBUSY;*done=1;return o->operation_error?o->operation_error:o->cleanup_error?o->cleanup_error:o->consumed_error;}
 if(!o->engine&&!has_owners(engine,frontend)){
  if(worker_pending(engine))return EBUSY;
  o->engine=engine;o->frontend=frontend;o->complete=1;*done=1;return 0;
 }
 int e=admission(engine,frontend);if(e)return e;
 if(!o->engine){o->engine=engine;o->frontend=frontend;o->execution=engine->loop.execution;o->current=engine->loop.current;}
 else if(o->execution!=engine->loop.execution)return EBUSY;
 struct ssx3_native_game_loop *loop=&engine->loop;
 if(!o->stage){if(loop->current!=o->current)return EBUSY;e=retire_slot(o,&loop->current,1);if(e)return e;
  o->current=NULL;o->current_stopped=0;o->stage=1;}
 if(o->stage==1){if(o->current&&loop->next!=o->current)return EBUSY;o->current=loop->next;
  e=retire_slot(o,&loop->next,0);if(e)return e;o->current=NULL;o->stage=2;}
 if(o->stage==2){struct ssx3_native_first_state *s=frontend->constructing_frontend;
  if(o->current&&(!s||o->current!=&s->state))return EBUSY;
  if(s){o->current=&s->state;e=retire_first(o,s);if(e)return e;}o->current=NULL;o->stage=3;}
 if(o->stage==3){struct ssx3_native_first_state *s=frontend->published_frontend;
  if(o->current&&(!s||o->current!=&s->state))return EBUSY;
  if(s){o->current=&s->state;e=retire_first(o,s);if(e)return e;}o->current=NULL;o->stage=4;}
 if(o->stage==4){struct ssx3_native_game_state *s=frontend->published_next_frontend;
  if(o->current&&o->current!=s)return EBUSY;
  if(s){o->current=s;e=consume_result(o,s->ops->destroy(s));if(e)return e;
   if(frontend->published_next_frontend)return EBUSY;}o->current=NULL;o->stage=5;}
 if(o->stage==5){struct ssx3_native_game_state *s=frontend->process_context->module_owner;
  if(o->current&&o->current!=s)return EBUSY;
  if(s){if(!ssx3_native_production_game_module_is(s))return ENOTSUP;
   o->current=s;e=retire_module(o,s);if(e)return e;
   if(frontend->process_context->module_owner)return EBUSY;}o->current=NULL;o->stage=6;}
 if(has_owners(engine,frontend)||worker_pending(engine))return EBUSY;
 o->complete=1;*done=1;return o->operation_error?o->operation_error:o->cleanup_error?o->cleanup_error:o->consumed_error;
}
int ssx3_native_process_state_retirement_close(struct ssx3_native_process_state_retirement *o)
{
 if(!o)return EINVAL;if(o->engine&&!o->complete)return EBUSY;memset(o,0,sizeof *o);return 0;
}
