#include "frontend/options/sound_options.h"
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
#include "frontend/ui/slider.h"
#include "frontend/ui/selector.h"
#include "services/game/game_music.h"
#include "audio/process/sound_process.h"
#include "audio/process/sound_master_settings.h"
#include "audio/device/settings_numeric.h"
#include "frontend/ui/render.h"
#include "rendering/startup/process.h"
#include "rendering/frames/frame.h"
#include <errno.h>
#include <stdio.h>
#include <time.h>

static int tick(struct ssx3_native_first_state *s,struct ssx3_native_ui_input *input)
{int e=0;if(!ssx3_native_file_pump_actor(s->process->files,&e))return e?e:EIO;
 enum ssx3_native_ui_update_status r=ssx3_native_ui_engine_update(s->ui_engine,input,&e);return r==SSX3_NATIVE_UI_UPDATE_OK?0:e?e:EIO;}
static int wait_active(struct ssx3_native_first_state *s,struct ssx3_native_ui_input *input,struct ssx3_ui_context *context)
{struct timespec delay={0,1000000};for(unsigned i=0;i<10000;i++){int e=tick(s,input);if(e)return e;
 if(context->registered&&(context->state_flags&0x20u)&&((context->state_flags>>8)&63u)==5u&&context->first_screen)return 0;
 if(nanosleep(&delay,NULL))return errno;}return ETIMEDOUT;}
/* Reuse the real frontend LUI, settings, audio, renderer and Source owner. */
int ssx3_test_fe_sound_options(struct ssx3_native_first_state *s,struct ssx3_command_banks *banks,struct ssx3_renderer_process *render)
{
 if(!s||!s->process||!s->ui_engine||!banks||!render||s->help_context||s->sound_options_context||s->ui_engine->first_primary_context)return EINVAL;
 struct ssx3_native_ui_controller *controllers[4]={0};struct ssx3_native_ui_input input={.controllers=controllers};
 int error=0;const char *stage="configuration";struct ssx3_game_configuration *config=NULL;
 if(!ssx3_game_services_configuration(s->process->services,&config,&error))return error?error:EIO;
 struct ssx3_game_configuration_values current=config->current,stored=config->stored;uint8_t dirty=s->process->settings_dirty[1];
 if(!s->process->audio||!s->process->audio->owner)return EINVAL;
 struct ssx3_sound_master_settings *sound=&s->process->audio->owner->settings;
 stage="help";if(!ssx3_fe_help_construct(&s->help_context,s,0,&error))goto done;
 struct ssx3_ui_context *help=ssx3_fe_help_context(s->help_context);
 if(ssx3_ui_engine_register_primary(s->ui_engine,help)!=SSX3_UI_ENGINE_OK){error=EINVAL;goto done;}
 error=wait_active(s,&input,help);if(error)goto done;
 struct ssx3_ui_object *item=ssx3_ui_graph_find(&help->first_screen->graph,ssx3_ui_name_id("2"));
 struct ssx3_ui_object *menu=ssx3_ui_graph_find(&help->first_screen->graph,ssx3_ui_name_id("Menu"));
 if(!item||item->command!=29||!menu||!menu->definition||menu->definition->node_kind!=3){error=EINVAL;goto done;}
 stage="real help action";if(!ssx3_ui_menu_select_index((void *)menu,1,&error)||!ssx3_ui_menu_action((void *)menu,0,&error))goto done;
 struct ssx3_ui_context *hud=ssx3_fe_sound_options_ui(s->sound_options_context);if(!hud||hud->identity!=29||!hud->registered){error=EIO;goto done;}
 stage="Sound activation";error=wait_active(s,&input,hud);if(error)goto done;
 struct ssx3_ui_object *hidden=ssx3_ui_graph_find(&hud->first_screen->graph,ssx3_ui_name_id("1lb"));
 if(!hidden||!(hidden->flags&0x20u)||(hidden->flags&0x40u)){error=EIO;goto done;}
 menu=ssx3_ui_graph_find(&hud->first_screen->graph,ssx3_ui_name_id("Menu"));
 if(!menu||!menu->definition||menu->definition->node_kind!=3){error=EINVAL;goto done;}
 stage="real Sound draw";if(!ssx3_ui_engine_draw(s->ui_engine,s->process->renderer,banks,&render->view)){error=s->ui_engine->native_error?s->ui_engine->native_error:EIO;goto done;}
 ssx3_native_renderer_frame(s->process->renderer,banks);if(ssx3_renderer_has_error(s->process->renderer)){error=s->process->renderer->native_error;goto done;}
 stage="real slider operation";
 struct ssx3_ui_object *control=ssx3_ui_graph_find(&hud->first_screen->graph,ssx3_ui_name_id("2sl"));
 if(!control||!control->definition||control->definition->node_kind!=6){error=EINVAL;goto done;}
 struct ssx3_ui_slider *slider=(void *)control;if(!slider->track||!slider->thumb||slider->count!=12){error=EIO;goto done;}
 int direction=slider->value<11?1:-1,changed=0;
 if(!ssx3_ui_slider_step(slider,direction,&changed,&error)||!changed){if(!error)error=EIO;goto done;}
 if((config->current.flags&15u)!=(uint32_t)slider->value||sound->values[1].requested!=ssx3_native_audio_option_gain(slider->value)||!s->process->settings_dirty[1]){error=EIO;goto done;}
 stage="real selector effect";control=ssx3_ui_graph_find(&hud->first_screen->graph,ssx3_ui_name_id("5lb"));
 if(!control||!control->definition||control->definition->node_kind!=2){error=EINVAL;goto done;}
 struct ssx3_ui_selector *selector=(void *)control;if(selector->count!=2){error=EIO;goto done;}
 unsigned toggle=selector->selected?0u:1u;ssx3_ui_selector_select(selector,(uint8_t)toggle);
 if(!hud->ops->menu_notify(hud,control,9,&error)||((config->current.flags>>17)&1u)!=toggle){if(!error)error=EIO;goto done;}
 stage="real reset action";if(!ssx3_ui_menu_action((void *)menu,3,&error))goto done;
 struct ssx3_ui_context *modal=s->ui_engine->first_primary_context;if(!modal||modal->parent!=hud){error=EIO;goto done;}
 error=wait_active(s,&input,modal);if(error)goto done;
 struct ssx3_ui_object *yes=ssx3_ui_graph_find(&modal->first_screen->graph,ssx3_ui_name_id("yes"));struct ssx3_ui_object *menu_object=yes?yes->parent:NULL;
 if(!yes||!menu_object||!menu_object->definition||menu_object->definition->node_kind!=3){error=EINVAL;goto done;}
 struct ssx3_ui_menu *reset=(void *)menu_object;unsigned index=0;struct ssx3_ui_object *node=reset->group.first;
 while(node&&node!=yes){node=node->next;++index;}if(!node||index>255||!ssx3_ui_menu_select_index(reset,(uint8_t)index,&error)||!ssx3_ui_menu_action(reset,0,&error)){if(!error)error=EINVAL;goto done;}
 for(unsigned i=0;i<10000&&s->ui_engine->first_primary_context==modal;i++){error=tick(s,&input);if(error)goto done;if(i==9999){error=ETIMEDOUT;goto done;}}
 if((config->current.flags&0x00070000u)!=0x00070000u||config->stored.flags!=config->current.flags||!s->process->settings_dirty[1]){error=EIO;goto done;}
 stage="real back action";if(!ssx3_ui_menu_action((void *)menu,1,&error))goto done;
 if(!s->help_context||!ssx3_fe_help_context(s->help_context)->registered){error=EIO;goto done;}
 for(unsigned i=0;s->sound_options_context&&i<10000;i++){error=tick(s,&input);if(error)goto done;if(i==9999){error=ETIMEDOUT;goto done;}}
 fprintf(stderr,"SOUND_OPTIONS_PASS actual_Help_slider_selector_audio_draw_reset_return_cleanup\n");
done:
 if(error)fprintf(stderr,"Sound options fixture stage=%s error=%d engine=%d\n",stage,error,s->ui_engine->native_error);
 if(s->ui_engine->pending_primary&&!ssx3_native_first_state_destroy_context(s,s->ui_engine->pending_primary)&&!error)error=EBUSY;
 while(s->ui_engine->first_primary_context)if(!ssx3_native_first_state_destroy_context(s,s->ui_engine->first_primary_context)){if(!error)error=EBUSY;break;}
 config->current=current;config->stored=stored;s->process->settings_dirty[1]=dirty;
 int restore=ssx3_sound_settings_option_a(sound,(int32_t)(current.flags&15u));
 if(!restore)restore=ssx3_sound_settings_option_b(sound,(int32_t)((current.flags>>8)&15u));
 if(!restore)restore=ssx3_sound_settings_option_c(sound,(int32_t)((current.flags>>4)&15u));
 if(!restore)restore=ssx3_sound_settings_secondary(sound,(uint8_t)((current.flags>>17)&1u));
 if(!restore)restore=ssx3_sound_settings_extra(sound,(uint8_t)((current.flags>>16)&1u));
 return error?error:restore;
}
