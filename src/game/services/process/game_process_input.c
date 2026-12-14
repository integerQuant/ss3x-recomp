#include "services/process/game_process_input.h"
#include <errno.h>
#include "services/process/execution_manager.h"
#include "services/io/file_channel.h"
#include <string.h>
int ssx3_native_game_process_engine_start(struct ssx3_native_game_process_input *p,ssx3_startup_native_graphics *graphics,struct ssx3_native_process_services *services,struct ssx3_native_game_process_input_result *result)
{
 if(!p||!graphics||!services||!result||p->input)return 0;memset(result,0,sizeof *result);
 struct ssx3_process_callbacks *callbacks=ssx3_native_process_services_callbacks(services);
 struct ssx3_native_timer_service *timers=ssx3_native_process_services_timers(services);
 if(!callbacks||!timers){result->native_error=EINVAL;return 0;}p->graphics=graphics;p->services=services;
 if(!ssx3_native_process_input_source_create(&p->input,graphics,&result->native_error))return 0;
 if(!ssx3_native_game_loop_init(&p->loop,p->input,callbacks)){result->native_error=EINVAL;return 0;}
 if(!ssx3_native_process_input_source_start(p->input,timers,60,&result->native_error))return 0;
 if(!ssx3_native_game_loop_attach_execution(&p->loop)){result->native_error=EINVAL;return 0;}return 1;
}
int ssx3_native_game_process_replay_open(struct ssx3_native_game_process_input *p,uint32_t focus,uint32_t refresh,uint32_t duration,struct ssx3_native_game_process_input_result *result)
{
 if(!p||!p->input||!result||!ssx3_native_process_input_execution(p->input))return 0;memset(result,0,sizeof *result);
 result->lifecycle=ssx3_native_process_input_source_open(p->graphics,&p->input,focus,refresh,duration,&result->input);
 if(result->lifecycle.code||!result->input.success)return 0;
 int okay=ssx3_native_process_input_source_publish_continue(p->input,&result->input_lifecycle);
 if(result->input_lifecycle.completed)p->replay_published=1;
 result->native_error=result->input_lifecycle.error;return okay;
}
/* Called at E1C30, after E1BDB publishes replay and before E2170 loads maps. */
int ssx3_native_game_process_controls_prepare(struct ssx3_native_game_process_input *p,struct ssx3_native_game_process_input_result *result)
{
 if(!p||!p->input||!result||!p->replay_published||p->controls_prepared)return 0;memset(result,0,sizeof *result);
 int okay=ssx3_native_process_input_source_controls_prepare_continue(p->input,&result->input_lifecycle);
 if(result->input_lifecycle.completed)p->controls_prepared=1;
 result->native_error=result->input_lifecycle.error;return okay;
}
/* E22B3 loads both maps, then E22E2 attaches controls and map to wrappers. */
int ssx3_native_game_process_controls_open(struct ssx3_native_game_process_input *p,struct ssx3_native_execution_task *task,const int32_t *live_priority,struct ssx3_native_game_process_input_result *result)
{
 if(!p||!p->input||!task||!result||!live_priority||!p->replay_published||!p->controls_prepared||p->controls_open)return 0;memset(result,0,sizeof *result);
 if(!ssx3_native_execution_manager_is_running_task(ssx3_native_process_input_execution(p->input),task)){result->native_error=EPERM;return 0;}
 struct ssx3_native_file_channel *files=ssx3_native_process_services_files(p->services);
 if(!files){result->native_error=EINVAL;return 0;}
 if(!ssx3_native_game_actions_load(&p->actions,files,live_priority)){
  unsigned i=p->actions.binding[1].channel?1:0;
  result->action_file=p->actions.binding[i].text.result;
  result->native_error=p->actions.binding[i].native_error;return 0;
 }
 int okay=ssx3_native_process_input_worker_controls_init_continue(p->input,task,&result->input_lifecycle);
 if(result->input_lifecycle.completed)p->controls_open=1;
 result->native_error=result->input_lifecycle.error;if(!okay)return 0;
 if(!ssx3_native_game_actions_attach(&p->actions,p->input)){result->native_error=EINVAL;return 0;}
 return 1;
}
int ssx3_native_game_process_run(struct ssx3_native_game_process_input *p,struct ssx3_native_game_state *first,struct ssx3_native_game_process_input_result *result)
{
 if(!p||!p->input||!p->replay_published||!p->controls_prepared||!first||!result)return 0;
 memset(result,0,sizeof *result);int okay=ssx3_native_game_loop_run(&p->loop,first,&result->native_error);
 if(!okay){p->native_failure=1;if(!result->native_error)result->native_error=EINVAL;}else p->run_completed=1;return okay;
}
static int abort_pump(void *context,int *error,struct ssx3_native_execution_pump_outcome *out)
{
 struct ssx3_native_file_pump_outcome child={0};int okay=ssx3_native_file_pump_actor_continue(context,error,&child);
 out->operation_error=child.operation_error;out->cleanup_error=child.cleanup_error;return okay;
}
int ssx3_native_game_process_abort_workers(struct ssx3_native_game_process_input *p,struct ssx3_native_game_process_input_result *result)
{
 if(!p||!p->input||!result)return 0;memset(result,0,sizeof *result);
 if(p->run_completed&&!p->native_failure){result->native_error=EBUSY;return 0;}
 struct ssx3_native_execution_manager *manager=ssx3_native_process_input_execution(p->input);
 if(!manager)return 1;
 if(p->loop.execution&&p->loop.execution!=manager){result->native_error=EINVAL;return 0;}
 struct ssx3_native_file_channel *files=ssx3_native_process_services_files(p->services);
 if(!files){result->native_error=ENODEV;return 0;}
 return ssx3_native_execution_manager_quiesce_typed(manager,abort_pump,files,&result->native_error,&result->worker_retirement);
}
/* E1FB0 releases the two binding owners before its intervening UI teardown.
 * The game actor must have joined every action consumer before this call. */
int ssx3_native_game_process_actions_close(struct ssx3_native_game_process_input *p,struct ssx3_native_game_process_input_result *result)
{
 if(!p||!result)return 0;memset(result,0,sizeof *result);
 if(!ssx3_native_game_actions_close(&p->actions)){
  for(unsigned i=0;i<2;i++)if(p->actions.binding[i].channel){
   const struct ssx3_native_action_binding *binding=&p->actions.binding[i];
   result->action_file=binding->text.result;
   result->native_error=result->action_file.native_error?result->action_file.native_error:
    binding->native_error?binding->native_error:EIO;
   break;
  }
  if(!result->native_error)result->native_error=EIO;
  return 0;
 }
 return 1;
}
int ssx3_native_game_process_input_release(struct ssx3_native_game_process_input *p,struct ssx3_native_game_process_input_result *result)
{
 if(!p||!p->input||!result)return 0;memset(result,0,sizeof *result);
 struct ssx3_native_execution_manager *execution=ssx3_native_process_input_execution(p->input);
 if((!p->run_completed||p->native_failure)&&execution&&ssx3_native_execution_manager_pending(execution)){result->native_error=EBUSY;return 0;}
 if(p->actions.binding[0].channel||p->actions.binding[1].channel||p->actions.attached){result->native_error=EBUSY;return 0;}
 if(p->controls_open){int okay=ssx3_native_process_input_source_controls_close_continue(p->input,&result->input_lifecycle);
  if(result->input_lifecycle.completed)p->controls_open=0;
  result->native_error=result->input_lifecycle.error;
  if(!okay){if(result->native_error&&(result->input_lifecycle.completed||(result->native_error!=EBUSY&&result->native_error!=EAGAIN))&&!p->retirement_error)p->retirement_error=result->native_error;return 0;}}
 if(!p->replay_retired){int okay=ssx3_native_process_input_source_retire_continue(p->input,&result->input_lifecycle);
  if(result->input_lifecycle.completed){p->replay_retired=1;p->replay_published=0;}
  result->native_error=result->input_lifecycle.error;
  if(!okay){if(result->native_error&&(result->input_lifecycle.completed||(result->native_error!=EBUSY&&result->native_error!=EAGAIN))&&!p->retirement_error)p->retirement_error=result->native_error;return 0;}}
 if(!p->session_detached){result->lifecycle=ssx3_native_process_input_source_detach(p->graphics,&p->input,&result->input);
  if(result->input.success){p->session_detached=1;
   if(result->lifecycle.code&&!p->retirement_error)p->retirement_error=result->lifecycle.native_error?result->lifecycle.native_error:EIO;
  }else return 0;}
 return 1;
}
int ssx3_native_game_process_engine_close(struct ssx3_native_game_process_input *p,struct ssx3_native_game_process_input_result *result)
{
 if(!p||!p->input||!result)return 0;memset(result,0,sizeof *result);
 if(!p->replay_retired||!p->session_detached){result->native_error=EBUSY;return 0;}
 if(ssx3_native_process_input_execution(p->input)){
  int okay=ssx3_native_process_input_source_stop_continue(p->input,&result->native_error,&result->worker_retirement);
  p->loop.execution=ssx3_native_process_input_execution(p->input);
  if(!okay)return 0;
 }
 result->lifecycle=ssx3_native_process_input_source_close(p->graphics,&p->input,&result->input);
 if(result->input.cleanup_error&&!p->retirement_error)p->retirement_error=result->input.cleanup_error;
 if(!p->input){p->loop.input=NULL;p->loop.execution=NULL;
  if(result->lifecycle.code&&!p->retirement_error)p->retirement_error=result->lifecycle.native_error?result->lifecycle.native_error:EIO;
  return result->input.success;
 }
 return 0;
}
