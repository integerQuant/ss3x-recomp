#include "frontend/options/controller_options.h"
#include "frontend/menus/help.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/startup/owner.h"
#include "services/game/game_configuration.h"
#include "services/game/game_services.h"
#include "services/io/file_channel.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/update.h"
#include "frontend/ui/input.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/render.h"
#include "rendering/startup/process.h"
#include "rendering/frames/frame.h"
#include "frontend/ui/selector.h"
#include "services/game/game_services_data.h"
#include "services/process/game_process_context.h"
#include "services/process/game_process_input.h"
#include "services/process/process_startup.h"
#include "input/process_input.h"
#include <string.h>
#include <errno.h>
#include <stdio.h>
#include <time.h>

int ssx3_test_fe_credits(struct ssx3_native_first_state *,struct ssx3_command_banks *,struct ssx3_renderer_process *);
int ssx3_test_fe_audio_purchase(struct ssx3_native_first_state *);

static int tick(struct ssx3_native_first_state *s,struct ssx3_native_ui_input *input)
{int e=0;if(!ssx3_native_file_pump_actor(s->process->files,&e))return e?e:EIO;
 enum ssx3_native_ui_update_status r=ssx3_native_ui_engine_update(s->ui_engine,input,&e);return r==SSX3_NATIVE_UI_UPDATE_OK?0:e?e:EIO;}
static int wait_active(struct ssx3_native_first_state *s,struct ssx3_native_ui_input *input,struct ssx3_ui_context *context)
{struct timespec delay={0,1000000};for(unsigned i=0;i<10000;i++){int e=tick(s,input);if(e)return e;
 if(context->registered&&(context->state_flags&0x20u)&&((context->state_flags>>8)&63u)==5u&&context->first_screen)return 0;
 if(nanosleep(&delay,NULL))return errno;}return ETIMEDOUT;}
/* The caller supplies the real process input/session; no controller state is synthesized. */
int ssx3_test_fe_controller_options(struct ssx3_native_first_state *s,struct ssx3_command_banks *banks,struct ssx3_renderer_process *render,struct ssx3_game_services_data *data)
{
 if(!s||!s->process||!s->ui_engine||!banks||!render||!data||s->help_context||s->controller_options_context||s->ui_engine->first_primary_context)return EINVAL;
 struct ssx3_native_game_process_context *p=s->process->process_context;
 if(!p||!p->engine||!p->engine->input||!ssx3_native_process_input_controller(p->engine->input,0)||!ssx3_native_process_input_controller(p->engine->input,1))return ENODEV;
 struct ssx3_character_process *characters=NULL;int error=0;
 if(!ssx3_game_services_characters(s->process->services,&characters,&error))return error?error:EIO;
 struct ssx3_character_selection saved[6],live[6];memcpy(saved,characters->selections,sizeof saved);memcpy(live,data->current_selections,sizeof live);
 uint8_t dirty=s->process->settings_dirty[3];const char *stage="help";
 struct ssx3_native_ui_controller *controllers[4]={0};struct ssx3_native_ui_input input={.controllers=controllers};
 if(!ssx3_fe_help_construct(&s->help_context,s,0,&error))goto done;
 struct ssx3_ui_context *help=ssx3_fe_help_context(s->help_context);
 if(ssx3_ui_engine_register_primary(s->ui_engine,help)!=SSX3_UI_ENGINE_OK){error=EINVAL;goto done;}
 error=wait_active(s,&input,help);if(error)goto done;
 struct ssx3_ui_object *item=ssx3_ui_graph_find(&help->first_screen->graph,ssx3_ui_name_id("3"));
 struct ssx3_ui_object *menu=ssx3_ui_graph_find(&help->first_screen->graph,ssx3_ui_name_id("Menu"));
 if(!item||item->command!=31||!menu||!menu->definition||menu->definition->node_kind!=3){error=EINVAL;goto done;}
 stage="actual Help action";if(!ssx3_ui_menu_select_index((void *)menu,2,&error)||!ssx3_ui_menu_action((void *)menu,0,&error))goto done;
 struct ssx3_ui_context *options=ssx3_fe_controller_options_ui(s->controller_options_context);
 if(!options||options->identity!=31||!options->registered){error=EIO;goto done;}
 stage="Controller activation";error=wait_active(s,&input,options);if(error)goto done;
 menu=ssx3_ui_graph_find(&options->first_screen->graph,ssx3_ui_name_id("Menu"));if(!menu||!menu->definition||menu->definition->node_kind!=3){error=EINVAL;goto done;}
 stage="actual draw";if(!ssx3_ui_engine_draw(s->ui_engine,s->process->renderer,banks,&render->view)){error=s->ui_engine->native_error?s->ui_engine->native_error:EIO;goto done;}
 ssx3_native_renderer_frame(s->process->renderer,banks);if(ssx3_renderer_has_error(s->process->renderer)){error=s->process->renderer->native_error;goto done;}
 static const char *const names[]={"1lb","2lb","3lb","4lb"};
 stage="both player selection and motor admission";
 for(unsigned i=0;i<4;i++){
  struct ssx3_ui_object *v=ssx3_ui_graph_find(&options->first_screen->graph,ssx3_ui_name_id(names[i]));
  if(!v||!v->definition||v->definition->node_kind!=2){error=EINVAL;goto done;}
  struct ssx3_ui_selector *sel=(void *)v;if(sel->count!=2||sel->entries[1].value!=1){error=EIO;goto done;}
  ssx3_ui_selector_select(sel,1);if(!options->ops->menu_notify(options,v,9,&error))goto done;
  int enabled=0;int32_t scheme=0;if(!ssx3_game_services_controller_options_get(s->process->services,i%2,&enabled,&scheme,&error))goto done;
  if((i<2&&!enabled)||(i>=2&&scheme!=1)){error=EIO;goto done;}
 }
 if(!s->process->settings_dirty[3]){error=EIO;goto done;}
 /* Run the real UI update path across the 60-count boundary. */
 for(unsigned i=0;i<61;i++){error=tick(s,&input);if(error)goto done;}
 stage="actual reset action";if(!ssx3_ui_menu_action((void *)menu,3,&error))goto done;
 struct ssx3_ui_context *modal=s->ui_engine->first_primary_context;if(!modal||modal->parent!=options){error=EIO;goto done;}
 error=wait_active(s,&input,modal);if(error)goto done;
 struct ssx3_ui_object *yes=ssx3_ui_graph_find(&modal->first_screen->graph,ssx3_ui_name_id("yes"));struct ssx3_ui_object *m=yes?yes->parent:NULL;
 if(!yes||!m||!m->definition||m->definition->node_kind!=3){error=EINVAL;goto done;}
 struct ssx3_ui_menu *reset=(void *)m;unsigned index=0;struct ssx3_ui_object *node=reset->group.first;
 while(node&&node!=yes){node=node->next;++index;}if(!node||index>255||!ssx3_ui_menu_select_index(reset,(uint8_t)index,&error)||!ssx3_ui_menu_action(reset,0,&error)){if(!error)error=EINVAL;goto done;}
 for(unsigned i=0;i<10000&&s->ui_engine->first_primary_context==modal;i++){error=tick(s,&input);if(error)goto done;if(i==9999){error=ETIMEDOUT;goto done;}}
 for(unsigned i=0;i<6;i++)if(!(characters->selections[i].flags&2u)||characters->selections[i].values[0]){error=EIO;goto done;}
 stage="actual back action";if(!ssx3_ui_menu_action((void *)menu,1,&error))goto done;
 if(!s->help_context||!ssx3_fe_help_context(s->help_context)->registered){error=EIO;goto done;}
 for(unsigned i=0;s->controller_options_context&&i<10000;i++){error=tick(s,&input);if(error)goto done;if(i==9999){error=ETIMEDOUT;goto done;}}
 fprintf(stderr,"CONTROLLER_OPTIONS_PASS real_session_both_players_reset_return\n");
done:
 if(error)fprintf(stderr,"Controller options fixture stage=%s error=%d engine=%d\n",stage,error,s->ui_engine->native_error);
 if(s->ui_engine->pending_primary&&!ssx3_native_first_state_destroy_context(s,s->ui_engine->pending_primary)&&!error)error=EBUSY;
 while(s->ui_engine->first_primary_context)if(!ssx3_native_first_state_destroy_context(s,s->ui_engine->first_primary_context)){if(!error)error=EBUSY;break;}
 if(!s->ui_engine->first_primary_context&&!s->ui_engine->pending_primary&&!s->controller_options_context&&!s->help_context){
  memcpy(characters->selections,saved,sizeof saved);memcpy(data->current_selections,live,sizeof live);s->process->settings_dirty[3]=dirty;
 }else if(!error)error=EBUSY;return error;
}

/* Reused component fixture: the title's actual Source/MAIN input lifecycle,
 * kept in game_engine.input so an unsuccessful cleanup retains its owner. */
int ssx3_test_fe_controller_options_session(struct ssx3_native_first_state *s,
 struct ssx3_command_banks *banks,struct ssx3_renderer_process *render,
 struct ssx3_game_services_data *data,ssx3_startup_native_graphics *core,
 struct ssx3_native_timer_service *timers,uint32_t actual_focus,
 int (*continuation)(struct ssx3_native_first_state *,struct ssx3_renderer_process *,void *),void *context,
 struct ssx3_native_process_services *process_services,int engine_scope,const void *executable,size_t executable_bytes)
{
 if(!s||!s->process||!s->process->process_context||!core||!timers||actual_focus>1)return EINVAL;
 struct ssx3_native_game_process_input *engine=s->process->process_context->engine;
 if(!engine||engine->input||s->process->actions||engine->actions.attached||engine->actions.binding[0].channel||engine->actions.binding[1].channel)return EBUSY;
 int error=0,cleanup=0,controls_open=0;struct ssx3_native_process_input_outcome result={0};
 if(engine_scope){
  struct ssx3_native_game_process_input_result owned={0};
  if(!ssx3_native_game_process_engine_start(engine,core,process_services,&owned)||
     !ssx3_native_game_process_replay_open(engine,actual_focus,16,100,&owned)){error=owned.native_error?owned.native_error:EIO;goto done;}
  if(engine_scope==2){
   error=ssx3_native_process_startup_open(s->process->process_context->startup,engine,render,0,NULL,executable,executable_bytes);
   if(error)goto done;
  }else if(!ssx3_native_game_process_controls_prepare(engine,&owned)){error=owned.native_error?owned.native_error:EIO;goto done;}
 }else{
  if(!ssx3_native_process_input_source_create(&engine->input,core,&error)){if(!error)error=EIO;goto done;}
  if(!ssx3_native_process_input_source_start(engine->input,timers,60,&error)){if(!error)error=EIO;goto done;}
  ssx3_native_graphics_outcome outcome=ssx3_native_process_input_source_open(core,&engine->input,actual_focus,16,100,&result);
  if(outcome.code||!result.success){error=outcome.native_error?outcome.native_error:result.native_error?result.native_error:EIO;goto done;}
  if(!ssx3_native_process_input_source_publish(engine->input,&error)){if(!error)error=EIO;goto done;}
 }
 /* These frontend callbacks read actual controller availability as well as
  * accepting UI actions. Own the real controls and both authored input maps
  * through all their updates; no fake controller handle/sample is installed. */
 if(!engine_scope&&!ssx3_native_process_input_source_controls_prepare(engine->input,&error))goto done;
 if(!ssx3_native_game_actions_load(&engine->actions,s->process->files,s->process->file_priority)){
  unsigned which=engine->actions.binding[1].channel?1:0;
  error=engine->actions.binding[which].native_error?engine->actions.binding[which].native_error:EIO;goto done;
 }
 if(!ssx3_native_process_input_source_controls_init(engine->input,&error))goto done;controls_open=1;
 if(engine_scope)engine->controls_open=1;
 if(!ssx3_native_game_actions_attach(&engine->actions,engine->input)){error=EINVAL;goto done;}
 s->process->actions=&engine->actions;
 error=ssx3_test_fe_credits(s,banks,render);
 if(!error)error=ssx3_test_fe_audio_purchase(s);
 if(!error)error=ssx3_test_fe_controller_options(s,banks,render,data);
 if(!error&&continuation)error=continuation(s,render,context);
done:
 /* All menu callbacks borrow these input owners through natural transitions.
  * Retire the isolated fixture contexts before releasing those owners. */
 if(s->ui_engine->pending_primary&&!ssx3_native_first_state_destroy_context(s,s->ui_engine->pending_primary)&&!error)error=EBUSY;
 while(s->ui_engine->first_primary_context)if(!ssx3_native_first_state_destroy_context(s,s->ui_engine->first_primary_context)){if(!error)error=EBUSY;break;}
 /* A context that could not retire still borrows the real input owner. */
 if(s->controller_options_context||s->help_context||s->ui_engine->first_primary_context||s->ui_engine->pending_primary)return error?error:EBUSY;
 /* The process input/action owners outlive the FE component during the
  * separate score_scope=2 gameplay lifetime. The caller retires them after
  * all real Human input loans have gone. */
 if(engine_scope==2&&!error)return 0;
 if(engine_scope){struct ssx3_native_game_process_input_result owned={0};
  if(!ssx3_native_game_process_actions_close(engine,&owned))return error?error:owned.native_error?owned.native_error:EIO;
 }else if(!ssx3_native_game_actions_close(&engine->actions))return error?error:EIO;
 if(s->process->actions==&engine->actions)s->process->actions=NULL;
 if(engine->input){
  if(controls_open){
   if(!ssx3_native_process_input_source_controls_close(engine->input,&cleanup))return error?error:cleanup?cleanup:EIO;
   if(engine_scope)engine->controls_open=0;
  }
  if(engine_scope){
   struct ssx3_native_game_process_input_result owned={0};
   if(!ssx3_native_game_process_input_release(engine,&owned))return error?error:owned.native_error?owned.native_error:EIO;
   if(!ssx3_native_game_process_engine_close(engine,&owned))return error?error:owned.native_error?owned.native_error:EIO;
   return error;
  }
  if(!ssx3_native_process_input_source_retire(engine->input,&cleanup)){if(!error)error=cleanup?cleanup:EIO;return error;}
  ssx3_native_graphics_outcome outcome=ssx3_native_process_input_source_detach(core,&engine->input,&result);
  if(outcome.code||!result.success){if(!error)error=outcome.native_error?outcome.native_error:result.native_error?result.native_error:EIO;return error;}
  if(ssx3_native_process_input_execution(engine->input)&&!ssx3_native_process_input_source_stop(engine->input,&cleanup)){if(!error)error=cleanup?cleanup:EIO;return error;}
  outcome=ssx3_native_process_input_source_close(core,&engine->input,&result);
  if(outcome.code||!result.success){if(!error)error=outcome.native_error?outcome.native_error:result.native_error?result.native_error:EIO;return error;}
 }
 return error;
}
