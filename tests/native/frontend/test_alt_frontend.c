#include "frontend/alternate/state.h"
#include "services/startup/startup_states.h"
#include "frontend/startup/owner.h"
#include "services/process/game_process_context.h"
#include "services/process/game_process_input.h"
#include "input/process_input.h"
#include "services/process/process_startup.h"
#include "services/process/execution_manager.h"
#include "services/io/file_channel.h"
#include "rendering/startup/process.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
/* The surrounding character fixture owns the real Source input session,
 * renderer, files and high-level sound until this component retires. */
int ssx3_test_alt_frontend(struct ssx3_native_first_state *frontend,
 struct ssx3_renderer_process *renderer)
{
 if(!frontend||!frontend->process||!renderer)return EINVAL;
 struct ssx3_native_first_state_process *p=frontend->process;
 if(!p->process_context||!p->process_context->startup||!p->process_context->engine||
    !p->process_context->engine->input||!p->actions||!p->actions->attached||
    p->process_context->startup->renderer_process!=renderer||!p->game_loop||
    p->game_loop->current||p->game_loop->next||p->published_frontend||p->published_next_frontend)return EBUSY;
 struct ssx3_native_execution_manager *execution=ssx3_native_process_input_execution(p->process_context->engine->input);
 if(!execution||ssx3_native_execution_manager_pending(execution))return EBUSY;
 struct ssx3_native_startup_state_context context={.startup=p->process_context->startup,.frontend=p};
 struct ssx3_native_game_state *state=NULL;int error=0,cleanup=0,submitted=0;
 const char *phase="construct";
 if(!ssx3_native_alt_frontend_construct(&state,&context,&error))return error?error:EIO;
 phase="load task";
 if(!ssx3_native_execution_manager_submit(execution,&state->task,&error))goto done;
 submitted=1;
 while(ssx3_native_execution_manager_pending(execution)){
  if(!ssx3_native_execution_manager_service_callback(execution,&error))goto done;
  if(ssx3_native_execution_manager_pending(execution)&&!ssx3_native_execution_manager_wait(execution,&error))goto done;
 }
 submitted=0;error=ssx3_native_execution_manager_status(execution);if(error)goto done;
 phase="start";
 {struct ssx3_native_game_state_result r=state->ops->start(state);if(r.native_error){error=r.native_error;goto done;}}
 unsigned drawn=0;
 phase="update";
 {struct ssx3_native_game_state_result r=state->ops->update(state);if(r.native_error){error=r.native_error;goto done;}}
 phase="draw";
 for(unsigned i=0;i<1000&&drawn<3;i++){
  struct ssx3_native_game_state_result r=state->ops->draw(state);if(r.native_error){error=r.native_error;goto done;}
  drawn+=!!r.value;
  if(drawn<3){if(!ssx3_native_file_pump_actor(p->files,&error)){if(!error)error=EIO;goto done;}
   struct timespec wait={0,1000000};if(nanosleep(&wait,NULL)){error=errno;goto done;}}
 }
 if(drawn<3){error=ETIMEDOUT;goto done;}
 /* 6FFE0 retires the menu after the caller observes its completed fade.
  * The opaque fade frame also consumes the preceding menu's late glyphs.
  * Use actual input samples for these component updates; no process counter
  * or completion value is supplied by the fixture. */
 phase="ready fade on real input timer";
 struct timespec fade_start={0};
 if(clock_gettime(CLOCK_MONOTONIC,&fade_start)){error=errno;goto done;}
 for(;;){
  struct ssx3_native_game_state_result r=state->ops->ready(state);
  if(r.native_error){error=r.native_error;goto done;}
  if(r.value)break;
  if(ssx3_native_process_input_consume(p->process_context->engine->input)){
   r=state->ops->update(state);if(r.native_error){error=r.native_error;goto done;}
   r=state->ops->draw(state);if(r.native_error){error=r.native_error;goto done;}
  }else{
   if(!ssx3_native_execution_manager_service_callback(execution,&error)||
      !ssx3_native_file_pump_actor(p->files,&error)){if(!error)error=EIO;goto done;}
   struct timespec wait={0,1000000};if(nanosleep(&wait,NULL)){error=errno;goto done;}
  }
  struct timespec now={0};if(clock_gettime(CLOCK_MONOTONIC,&now)){error=errno;goto done;}
  if(now.tv_sec-fade_start.tv_sec>=5){error=ETIMEDOUT;goto done;}
 }
done:
 if(error)fprintf(stderr,"alternate frontend fixture: phase=%s error=%d\n",phase,error);
 /* A worker that has not joined still owns the state and its borrowed inputs. */
 if(submitted&&ssx3_native_execution_manager_pending(execution)){
  fprintf(stderr,"alternate frontend fixture retained a live worker: %d\n",error);_Exit(1);
 }
 if(state){struct ssx3_native_game_state_result r=state->ops->stop(state);
  if(r.native_error&&!error)error=r.native_error;
  r=state->ops->destroy(state);if(r.native_error&&!error)error=r.native_error;
  if(!r.consumed){cleanup=r.native_error?r.native_error:EBUSY;
   fprintf(stderr,"alternate frontend fixture retained its state: %d\n",cleanup);_Exit(1);}
 }
 return error?error:cleanup;
}
