#include "frontend/loading/frontend.h"
#include "services/startup/startup_states.h"
#include "frontend/startup/owner.h"
#include "services/process/game_process_context.h"
#include "services/process/process_startup.h"
#include "services/process/execution_manager.h"
#include "services/io/file_channel.h"
#include "services/game/game_services.h"
#include "rendering/renderer/renderer.h"
#include "rendering/textures/texture_table.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

/* Exercise the real DA5B0 task and its UI/GPU consumer. This does not qualify
 * D7130's publication of another FE state or fabricate its completion. */
static int run_loading_frontend(struct ssx3_native_first_state *frontend,int lodge)
{
 if(!frontend||!frontend->process)return EINVAL;
 struct ssx3_native_first_state_process *p=frontend->process;
 if(!p->process_context||!p->process_context->startup||!p->game_loop||
    !p->game_loop->execution||p->game_loop->current||p->game_loop->next)return EBUSY;
 struct ssx3_native_execution_manager *execution=p->game_loop->execution;
 if(ssx3_native_execution_manager_pending(execution))return EBUSY;
 struct ssx3_native_startup_state_context context={.startup=p->process_context->startup,.frontend=p};
 struct ssx3_native_game_state *state=NULL;
 int error=0,submitted=0;unsigned drawn=0;
 int32_t previous_selection=p->frontend_selection;
 uint8_t prior_cursor=p->process_context->game_mode.loading_hint_cursor;
 /* Lodge is an explicit component input. Ordinary uses the live selection. */
 if(lodge)p->frontend_selection=39;
 else if(p->frontend_selection!=0)return ENOTSUP;
 if(!ssx3_native_loading_frontend_construct(&state,&context,&error))goto done;
 if(!ssx3_native_execution_manager_submit(execution,&state->task,&error))goto done;
 submitted=1;
 while(ssx3_native_execution_manager_pending(execution)){
  if(!ssx3_native_execution_manager_service_callback(execution,&error))goto done;
  if(ssx3_native_execution_manager_pending(execution)&&!ssx3_native_execution_manager_wait(execution,&error))goto done;
 }
 submitted=0;error=ssx3_native_execution_manager_status(execution);if(error)goto done;
 unsigned expected=prior_cursor+1u;if(expected==12)++expected;expected%=15;
 for(unsigned i=0;i<1000&&(drawn<3||(!lodge&&p->process_context->game_mode.loading_hint_cursor!=expected));i++){
  struct ssx3_native_game_state_result r=state->ops->update(state);
  if(r.native_error){error=r.native_error;goto done;}
  r=state->ops->draw(state);if(r.native_error){error=r.native_error;goto done;}drawn+=!!r.value;
  if(drawn<3||(!lodge&&p->process_context->game_mode.loading_hint_cursor!=expected)){
   if(!ssx3_native_file_pump_actor(p->files,&error)){if(!error)error=EIO;goto done;}
   struct timespec wait={0,1000000};if(nanosleep(&wait,NULL)){error=errno;goto done;}
  }
 }
 if(drawn<3)error=ETIMEDOUT;
 if(!error&&!lodge){
  if(p->process_context->game_mode.loading_hint_cursor!=expected)error=ETIMEDOUT;
 }
done:
 if(submitted&&ssx3_native_execution_manager_pending(execution)){
  fprintf(stderr,"loading fixture retained a live worker: %d\n",error);_Exit(1);
 }
 if(state){
  struct ssx3_native_game_state_result r=state->ops->stop(state);if(r.native_error&&!error)error=r.native_error;
  r=state->ops->destroy(state);if(r.native_error&&!error)error=r.native_error;
  if(!r.consumed){fprintf(stderr,"loading fixture retained its owner: %d\n",r.native_error);_Exit(1);}
 }
 p->frontend_selection=previous_selection;
 if(error)fprintf(stderr,"loading task/UI/draw fixture error=%d drawn=%u\n",error,drawn);
 return error;
}

int ssx3_test_loading_frontend(struct ssx3_native_first_state *frontend)
{
 int error=run_loading_frontend(frontend,1);if(error)return error;
 if(!frontend||!frontend->process||!frontend->process->process_context)return EINVAL;
 struct ssx3_native_first_state_process *p=frontend->process;
 /* The immediately preceding real DebugMenu constructor is the producer of
  * the session and active character selections used by the hint branch. */
 if(p->process_context->game_mode.selection.session!=0)return ENOTSUP;
 return run_loading_frontend(frontend,0);
}
