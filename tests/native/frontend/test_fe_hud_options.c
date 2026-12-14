#include "frontend/options/hud_options.h"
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
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static int tick(struct ssx3_native_first_state *s,struct ssx3_native_ui_input *input)
{int e=0;if(!ssx3_native_file_pump_actor(s->process->files,&e))return e?e:EIO;
 enum ssx3_native_ui_update_status r=ssx3_native_ui_engine_update(s->ui_engine,input,&e);return r==SSX3_NATIVE_UI_UPDATE_OK?0:e?e:EIO;}
static int wait_active(struct ssx3_native_first_state *s,struct ssx3_native_ui_input *input,struct ssx3_ui_context *context)
{struct timespec delay={0,1000000};for(unsigned i=0;i<10000;i++){int e=tick(s,input);if(e)return e;
 if(context->registered&&(context->state_flags&0x20u)&&((context->state_flags>>8)&63u)==5u&&context->first_screen)return 0;
 if(nanosleep(&delay,NULL))return errno;}return ETIMEDOUT;}
/* Reuse the real frontend LUI, settings, audio, renderer and Source owner. */
int ssx3_test_fe_hud_options(struct ssx3_native_first_state *s,struct ssx3_command_banks *banks,struct ssx3_renderer_process *render)
{
 if(!s||!s->process||!s->ui_engine||!banks||!render||s->help_context||s->hud_options_context||s->ui_engine->first_primary_context)return EINVAL;
 struct ssx3_native_ui_controller *controllers[4]={0};struct ssx3_native_ui_input input={.controllers=controllers};
 int error=0;const char *stage="configuration";struct ssx3_game_configuration *config=NULL;
 if(!ssx3_game_services_configuration(s->process->services,&config,&error))return error?error:EIO;
 struct ssx3_game_configuration_values current=config->current,stored=config->stored;uint8_t dirty=s->process->settings_dirty[2];
 config->current.values=(config->current.values&~3u)|1u;
 stage="help";if(!ssx3_fe_help_construct(&s->help_context,s,0,&error))goto done;
 struct ssx3_ui_context *help=ssx3_fe_help_context(s->help_context);
 if(ssx3_ui_engine_register_primary(s->ui_engine,help)!=SSX3_UI_ENGINE_OK){error=EINVAL;goto done;}
 error=wait_active(s,&input,help);if(error)goto done;
 struct ssx3_ui_object *item=ssx3_ui_graph_find(&help->first_screen->graph,ssx3_ui_name_id("4"));
 struct ssx3_ui_object *menu=ssx3_ui_graph_find(&help->first_screen->graph,ssx3_ui_name_id("Menu"));
 if(!item||item->command!=30||!menu||!menu->definition||menu->definition->node_kind!=3){error=EINVAL;goto done;}
 stage="real help action";if(!ssx3_ui_menu_select_index((void *)menu,3,&error)||!ssx3_ui_menu_action((void *)menu,0,&error))goto done;
 struct ssx3_ui_context *hud=ssx3_fe_hud_options_ui(s->hud_options_context);if(!hud||hud->identity!=30||!hud->registered){error=EIO;goto done;}
 stage="HUD activation";error=wait_active(s,&input,hud);if(error)goto done;
 menu=ssx3_ui_graph_find(&hud->first_screen->graph,ssx3_ui_name_id("Menu"));
 if(!menu||!menu->definition||menu->definition->node_kind!=3){error=EINVAL;goto done;}
 stage="real HUD draw";if(!ssx3_ui_engine_draw(s->ui_engine,s->process->renderer,banks,&render->view)){error=s->ui_engine->native_error?s->ui_engine->native_error:EIO;goto done;}
 ssx3_native_renderer_frame(s->process->renderer,banks);if(ssx3_renderer_has_error(s->process->renderer)){error=s->process->renderer->native_error;goto done;}
 stage="HUD selection";if(!ssx3_ui_menu_select_index((void *)menu,2,&error))goto done;
 if((config->current.values&3u)!=2u||!s->process->settings_dirty[2]){error=EIO;goto done;}
 static const char *const choices[]={"1","2","3"};
 for(unsigned i=0;i<3;i++){struct ssx3_ui_object *choice=ssx3_ui_graph_find(&hud->first_screen->graph,ssx3_ui_name_id(choices[i]));
  if(!choice||!!(choice->flags&0x40u)!=(i==2)){error=EIO;goto done;}}
 stage="real reset action";if(!ssx3_ui_menu_action((void *)menu,3,&error))goto done;
 struct ssx3_ui_context *modal=s->ui_engine->first_primary_context;if(!modal||modal->parent!=hud){error=EIO;goto done;}
 error=wait_active(s,&input,modal);if(error)goto done;
 struct ssx3_ui_object *yes=ssx3_ui_graph_find(&modal->first_screen->graph,ssx3_ui_name_id("yes"));struct ssx3_ui_object *menu_object=yes?yes->parent:NULL;
 if(!yes||!menu_object||!menu_object->definition||menu_object->definition->node_kind!=3){error=EINVAL;goto done;}
 struct ssx3_ui_menu *reset=(void *)menu_object;unsigned index=0;struct ssx3_ui_object *node=reset->group.first;
 while(node&&node!=yes){node=node->next;++index;}if(!node||index>255||!ssx3_ui_menu_select_index(reset,(uint8_t)index,&error)||!ssx3_ui_menu_action(reset,0,&error)){if(!error)error=EINVAL;goto done;}
 for(unsigned i=0;i<10000&&s->ui_engine->first_primary_context==modal;i++){error=tick(s,&input);if(error)goto done;if(i==9999){error=ETIMEDOUT;goto done;}}
 if((config->current.values&3u)||(config->stored.values&3u)||!s->process->settings_dirty[2]){error=EIO;goto done;}
 stage="real back action";if(!ssx3_ui_menu_action((void *)menu,1,&error))goto done;
 if(!s->help_context||!ssx3_fe_help_context(s->help_context)->registered){error=EIO;goto done;}
 for(unsigned i=0;s->hud_options_context&&i<10000;i++){error=tick(s,&input);if(error)goto done;if(i==9999){error=ETIMEDOUT;goto done;}}
 fprintf(stderr,"HUD_OPTIONS_PASS actual_Help_HUD_draw_selection_reset_return_cleanup\n");
done:
 if(error)fprintf(stderr,"HUD options fixture stage=%s error=%d engine=%d\n",stage,error,s->ui_engine->native_error);
 if(s->ui_engine->pending_primary&&!ssx3_native_first_state_destroy_context(s,s->ui_engine->pending_primary)&&!error)error=EBUSY;
 while(s->ui_engine->first_primary_context)if(!ssx3_native_first_state_destroy_context(s,s->ui_engine->first_primary_context)){if(!error)error=EBUSY;break;}
 config->current=current;config->stored=stored;s->process->settings_dirty[2]=dirty;return error;
}

int ssx3_test_hud47_options_producer(struct ssx3_native_first_state *s)
{
 if(!s||!s->process||!s->ui_engine||s->hud_options_context||s->ui_engine->first_primary_context)return EINVAL;
 int e=0,native=0;struct ssx3_ui_context *context=NULL;
 if(!ssx3_fe_hud_options_construct(&s->hud_options_context,s,&native))return native?native:EIO;
 context=ssx3_fe_hud_options_ui(s->hud_options_context);
 if(ssx3_ui_engine_register_primary(s->ui_engine,context)!=SSX3_UI_ENGINE_OK){e=EINVAL;goto done;}
 if(!context->ops->activate(context,&native)||!context->ops->apply_activation(context,1,&native)){e=native?native:EIO;goto done;}
 struct ssx3_ui_object *object=context->first_screen?
  ssx3_ui_graph_find(&context->first_screen->graph,ssx3_ui_name_id("Menu")):NULL;
 if(!object||!object->definition||object->definition->node_kind!=3){e=ENODATA;goto done;}
 unsigned selected=(getenv("SSX3_NATIVE_TEST_HUD47_UNRESTRICTED")||getenv("SSX3_NATIVE_TEST_HUD47_EFFECT_OBSERVE")||getenv("SSX3_NATIVE_TEST_HUD47_SCORE_OBSERVE")||getenv("SSX3_NATIVE_TEST_HUD47_TRICK_OBSERVE"))?0u:2u;
 if(!ssx3_ui_menu_select_index((void *)object,(uint8_t)selected,&native)){e=native?native:EIO;goto done;}
 struct ssx3_game_configuration *configuration=NULL;
 if(!ssx3_game_services_configuration(s->process->services,&configuration,&native)){e=native?native:EIO;goto done;}
 if((configuration->current.values&3u)!=selected||!s->process->settings_dirty[2]){e=EIO;goto done;}
 ssx3_game_configuration_store(configuration);
 fprintf(stderr,"HUD47_OPTIONS_PRODUCER_PASS selected=%u actual_FE_owner_21hud_opt_authored_menu_setter_configuration_owner_commit_before_FE_retirement no_physical_input_claim\n",selected);
done:
 if(context&&context->registered){if(!ssx3_ui_context_retire(context)&&!e)e=EBUSY;}
 else if(s->hud_options_context){native=0;if(!ssx3_fe_hud_options_close(&s->hud_options_context,&native)&&!e)e=native?native:EIO;}
 return e;
}
