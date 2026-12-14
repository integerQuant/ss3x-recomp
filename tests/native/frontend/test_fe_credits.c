#include "frontend/menus/credits.h"
#include "frontend/menus/help.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/startup/owner.h"
#include "services/file_channel.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/update.h"
#include "frontend/ui/input.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/text_list.h"
#include "frontend/ui/render.h"
#include "rendering/renderer_process.h"
#include "rendering/renderer_frame.h"
#include <errno.h>
#include <stdio.h>
#include <time.h>

static int tick(struct ssx3_native_first_state *s,struct ssx3_native_ui_input *input)
{int e=0;if(!ssx3_native_file_pump_actor(s->process->files,&e))return e?e:EIO;
 enum ssx3_native_ui_update_status status=ssx3_native_ui_engine_update(s->ui_engine,input,&e);return status==SSX3_NATIVE_UI_UPDATE_OK?0:e?e:EIO;}
static int active(struct ssx3_native_first_state *s,struct ssx3_native_ui_input *input,struct ssx3_ui_context *context)
{struct timespec delay={0,1000000};for(unsigned i=0;i<10000;i++){int e=tick(s,input);if(e)return e;
 if(context->registered&&(context->state_flags&0x20u)&&((context->state_flags>>8)&63u)==5u&&context->first_screen)return 0;
 if(nanosleep(&delay,NULL))return errno;}return ETIMEDOUT;}
/* The actual Help action and UI-engine lifecycle qualify this owner. The
 * isolated input has no physical controllers; no button sample is fabricated. */
int ssx3_test_fe_credits(struct ssx3_native_first_state *s,struct ssx3_command_banks *banks,struct ssx3_renderer_process *render)
{
 if(!s||!s->process||!s->ui_engine||!banks||!render||s->credits_context||s->ui_engine->first_primary_context)return EINVAL;
 struct ssx3_native_ui_controller *controllers[4]={0};struct ssx3_native_ui_input input={.controllers=controllers};
 int error=0;const char *stage="help";
 if(!ssx3_fe_help_construct(&s->help_context,s,0,&error))goto done;
 struct ssx3_ui_context *help=ssx3_fe_help_context(s->help_context);
 if(ssx3_ui_engine_register_primary(s->ui_engine,help)!=SSX3_UI_ENGINE_OK){error=EINVAL;goto done;}
 error=active(s,&input,help);if(error)goto done;
 for(unsigned pass=0;pass<2;pass++){
  stage="actual Help to Credits action";
  struct ssx3_ui_object *menu=ssx3_ui_graph_find(&help->first_screen->graph,ssx3_ui_name_id("Menu"));
  struct ssx3_ui_object *item=ssx3_ui_graph_find(&help->first_screen->graph,ssx3_ui_name_id("7"));
  if(!menu||!item||item->command!=36||!menu->definition||menu->definition->node_kind!=3){error=EINVAL;goto done;}
  if(!ssx3_ui_menu_select_index((void *)menu,6,&error)||!ssx3_ui_menu_action((void *)menu,0,&error))goto done;
  struct ssx3_ui_context *credits=ssx3_fe_credits_ui(s->credits_context);if(!credits||!credits->registered||credits->identity!=36){error=EIO;goto done;}
  stage="Credits activation and owned rows";error=active(s,&input,credits);if(error)goto done;
  struct ssx3_ui_object *object=ssx3_ui_graph_find(&credits->first_screen->graph,ssx3_ui_name_id("TextScroll"));
  if(!object||!object->definition||object->definition->node_kind!=16||object->flags&0x40u){error=EINVAL;goto done;}
  struct ssx3_ui_text_list *list=(void *)object;
  if(list->row_count<100||object->parameters[0]!=600.0f||!ssx3_ui_text_list_row(list,0)||!ssx3_ui_text_list_font(list)){error=EIO;goto done;}
  stage="actual update and custom glyph drawing";
  ssx3_fe_credits_adjust_speed(s->credits_context,1);
  for(unsigned i=0;i<60;i++){error=tick(s,&input);if(error)goto done;}
  ssx3_fe_credits_adjust_speed(s->credits_context,-1);
  if(!ssx3_ui_engine_draw(s->ui_engine,s->process->renderer,banks,&render->view)){error=s->ui_engine->native_error?s->ui_engine->native_error:EIO;goto done;}
  ssx3_native_renderer_frame(s->process->renderer,banks);if(ssx3_renderer_has_error(s->process->renderer)){error=s->process->renderer->native_error;goto done;}
  stage="actual Credits back and retirement";
  menu=ssx3_ui_graph_find(&credits->first_screen->graph,ssx3_ui_name_id("Menu0000"));
  if(!menu||!menu->definition||menu->definition->node_kind!=3||!ssx3_ui_menu_action((void *)menu,1,&error)){if(!error)error=EINVAL;goto done;}
  help=ssx3_fe_help_context(s->help_context);if(!help||!help->registered){error=EIO;goto done;}
  error=active(s,&input,help);if(error)goto done;
  if(s->credits_context){error=EBUSY;goto done;}
 }
 fprintf(stderr,"CREDITS_PASS actual_Help_credits_rows_update_gpu_back_reentry_cleanup\n");
done:
 if(error)fprintf(stderr,"Credits fixture stage=%s error=%d engine=%d\n",stage,error,s->ui_engine->native_error);
 if(s->ui_engine->pending_primary&&!ssx3_native_first_state_destroy_context(s,s->ui_engine->pending_primary)&&!error)error=EBUSY;
 while(s->ui_engine->first_primary_context)if(!ssx3_native_first_state_destroy_context(s,s->ui_engine->first_primary_context)){if(!error)error=EBUSY;break;}
 return error;
}
