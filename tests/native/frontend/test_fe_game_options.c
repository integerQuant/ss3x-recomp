#include "frontend/options/game_options.h"
#include "frontend/menus/help.h"
#include "frontend/ui/first_state_context.h"
#include "services/io/file_channel.h"
#include "frontend/startup/owner.h"
#include "services/game/game_configuration.h"
#include "services/game/game_services.h"
#include "services/game/game_start_services.h"
#include "services/game/game_music.h"
#include "audio/process/sound_process.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/input.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/render.h"
#include "rendering/startup/process.h"
#include "rendering/frames/frame.h"
#include "services/process/game_process_context.h"
#include "services/process/process_startup.h"
#include "frontend/ui/selector.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/pair.h"
#include "rendering/renderer/owner.h"
#include "frontend/ui/update.h"
#include <errno.h>
#include <stdio.h>
#include <time.h>

static int tick(struct ssx3_native_first_state *s,struct ssx3_native_ui_input *input)
{
 int error=0;if(!ssx3_native_file_pump_actor(s->process->files,&error))return error?error:EIO;
 enum ssx3_native_ui_update_status result=ssx3_native_ui_engine_update(s->ui_engine,input,&error);
 return result==SSX3_NATIVE_UI_UPDATE_OK?0:error?error:EIO;
}
static int wait_active(struct ssx3_native_first_state *s,struct ssx3_native_ui_input *input,struct ssx3_ui_context *context)
{
 struct timespec delay={0,1000000};
 for(unsigned i=0;i<10000;i++){
  int error=tick(s,input);if(error)return error;
  if(context->registered&&(context->state_flags&0x20u)&&((context->state_flags>>8)&63u)==5u&&context->first_screen)return 0;
  if(nanosleep(&delay,NULL))return errno;
 }
 fprintf(stderr,"UI wait context=%d flags=%04x screen=%d pending=%d head=%d\n",context->identity,context->state_flags,!!context->first_screen,s->ui_engine->pending_primary?s->ui_engine->pending_primary->identity:-1,s->ui_engine->first_primary_context?s->ui_engine->first_primary_context->identity:-1);
 return ETIMEDOUT;
}
/* Use the actual authored control owner. Calibration labels6/7 are native
 * text children of Menu, while the Back control is a pair. */
static int activate_control(struct ssx3_ui_context *u,const char *name,int *error)
{
 struct ssx3_ui_object *v=u&&u->first_screen?ssx3_ui_graph_find(&u->first_screen->graph,ssx3_ui_name_id(name)):NULL;
 if(!v||!v->definition){*error=EINVAL;return 0;}
 if(v->parent&&v->parent->definition&&v->parent->definition->node_kind==3){
  struct ssx3_ui_menu *m=(void *)v->parent;unsigned index=0;struct ssx3_ui_object *n=m->group.first;
  while(n&&n!=v){n=n->next;++index;}if(!n||index>255){*error=EINVAL;return 0;}
  return ssx3_ui_menu_select_index(m,(uint8_t)index,error)&&ssx3_ui_menu_action(m,0,error);
 }
 if(v->definition->node_kind==5)return ssx3_ui_pair_action((void *)v,0,error);
 *error=EINVAL;return 0;
}
static int wait_return(struct ssx3_native_first_state *s,struct ssx3_native_ui_input *input,struct ssx3_ui_context *parent)
{
 struct timespec delay={0,1000000};
 for(unsigned i=0;i<10000;i++){
  int error=tick(s,input);if(error)return error;
  if(s->ui_engine->first_primary_context==parent&&!s->ui_engine->pending_primary)return wait_active(s,input,parent);
  if(nanosleep(&delay,NULL))return errno;
 }
 return ETIMEDOUT;
}
/* Reuses the Source-owned frontend, real settings/configuration, LUI and
 * sound owners. UI notification calls are the actual control operations. */
int ssx3_test_fe_game_options(struct ssx3_native_first_state *s,struct ssx3_command_banks *banks)
{
 if(!s||!s->process||!s->ui_engine||!banks||s->help_context||s->game_options_context||s->ui_engine->first_primary_context)return EINVAL;
 struct ssx3_native_ui_controller *controllers[4]={0};struct ssx3_native_ui_input input={.controllers=controllers};
 int error=0;const char *stage="help construct";struct ssx3_game_configuration *config=NULL;
 if(!ssx3_game_services_configuration(s->process->services,&config,&error))return error?error:EIO;
 struct ssx3_game_configuration_values old_current=config->current,old_stored=config->stored;
 uint8_t old_dirty=s->process->settings_dirty[0];
 if(!ssx3_fe_help_construct(&s->help_context,s,0,&error))goto done;
 struct ssx3_ui_context *help=ssx3_fe_help_context(s->help_context);
 if(ssx3_ui_engine_register_primary(s->ui_engine,help)!=SSX3_UI_ENGINE_OK){error=EINVAL;goto done;}
 stage="help activation";error=wait_active(s,&input,help);if(error)goto done;
 struct ssx3_ui_object *item=ssx3_ui_graph_find(&help->first_screen->graph,ssx3_ui_name_id("1"));
 struct ssx3_ui_object *menu_object=ssx3_ui_graph_find(&help->first_screen->graph,ssx3_ui_name_id("Menu"));
 if(!item||item->command!=28||!menu_object||!menu_object->definition||menu_object->definition->node_kind!=3){error=EINVAL;goto done;}
 if(!ssx3_ui_menu_select_index((void *)menu_object,0,&error)||
    !ssx3_ui_menu_action((void *)menu_object,0,&error)){if(!error)error=EIO;goto done;}
 struct ssx3_ui_context *options=ssx3_fe_game_options_ui(s->game_options_context);
 if(!options||options->identity!=28||!options->registered){error=EIO;goto done;}
 stage="game options activation";error=wait_active(s,&input,options);if(error)goto done;
 struct ssx3_ui_object *object=ssx3_ui_graph_find(&options->first_screen->graph,ssx3_ui_name_id("4lb"));
 if(!object||!object->definition||object->definition->node_kind!=2){error=EIO;goto done;}
 struct ssx3_ui_selector *selector=(void *)object;if(selector->count!=2||!selector->entries[0].text||!selector->entries[1].text){error=EIO;goto done;}
 stage="actual options GPU draw";
 struct ssx3_renderer_process *render=s->process->process_context&&s->process->process_context->startup?
  s->process->process_context->startup->renderer_process:NULL;
 if(!render||!s->process->renderer){error=EINVAL;goto done;}
 if(!ssx3_ui_engine_draw(s->ui_engine,s->process->renderer,banks,&render->view)){error=s->ui_engine->native_error?s->ui_engine->native_error:EIO;goto done;}
 ssx3_native_renderer_frame(s->process->renderer,banks);
 ssx3_native_renderer_frame(s->process->renderer,banks);
 if(ssx3_renderer_has_error(s->process->renderer)){error=s->process->renderer->native_error?s->process->renderer->native_error:EIO;goto done;}

 /* Dispatch the actual authored control's confirm operation. */
 stage="position open for cancel";
 if(!activate_control(options,"6",&error))goto done;
 struct ssx3_ui_context *position=s->ui_engine->first_primary_context;
 if(!position||position==options||position->parent!=options){error=EIO;goto done;}
 error=wait_active(s,&input,position);if(error)goto done;
 uint32_t initial_values=config->current.values;
 float original_x=s->process->renderer->owner->viewport_offset[0],original_y=s->process->renderer->owner->viewport_offset[1];
 if(!ssx3_fe_game_options_position_action(position,SSX3_FE_POSITION_RIGHT,&error)||
    !ssx3_fe_game_options_position_action(position,SSX3_FE_POSITION_CANCEL,&error))goto done;
 stage="position cancel retirement";error=wait_return(s,&input,options);if(error)goto done;
 if(config->current.values!=initial_values||config->stored.values!=initial_values||
    s->process->renderer->owner->viewport_offset[0]!=original_x||s->process->renderer->owner->viewport_offset[1]!=original_y){error=EIO;goto done;}
 stage="position open for confirm";
 if(!activate_control(options,"6",&error))goto done;
 position=s->ui_engine->first_primary_context;
 if(!position||position==options||position->parent!=options){error=EIO;goto done;}
 error=wait_active(s,&input,position);if(error)goto done;
 /* Each operation is a real admitted movement, with Source updates draining
  * authored actions. The final extra right operation exercises the clamp. */
 for(unsigned i=0;i<62&&s->process->renderer->owner->viewport_offset[0]!=30.0f;i++){
  if(!ssx3_fe_game_options_position_action(position,SSX3_FE_POSITION_RIGHT,&error))goto done;
  error=tick(s,&input);if(error)goto done;
 }
 if(s->process->renderer->owner->viewport_offset[0]!=30.0f){error=EIO;goto done;}
 if(!ssx3_fe_game_options_position_action(position,SSX3_FE_POSITION_RIGHT,&error))goto done;
 if(s->process->renderer->owner->viewport_offset[0]!=30.0f){error=EIO;goto done;}
 if(!ssx3_ui_engine_draw(s->ui_engine,s->process->renderer,banks,&render->view)){error=s->ui_engine->native_error?s->ui_engine->native_error:EIO;goto done;}
 ssx3_native_renderer_frame(s->process->renderer,banks);
 ssx3_native_renderer_frame(s->process->renderer,banks);
 if(ssx3_renderer_has_error(s->process->renderer)){error=s->process->renderer->native_error?s->process->renderer->native_error:EIO;goto done;}
 if(!ssx3_fe_game_options_position_action(position,SSX3_FE_POSITION_CONFIRM,&error))goto done;
 stage="position confirm retirement";error=wait_return(s,&input,options);if(error)goto done;
 if(((config->current.values>>16)&255u)!=30u||config->stored.values!=config->current.values||
    !s->process->settings_dirty[0]||s->process->renderer->owner->viewport_offset[0]!=30.0f){error=EIO;goto done;}
 stage="THX open and first page";
 if(!activate_control(options,"7",&error))goto done;
 struct ssx3_ui_context *video=s->ui_engine->first_primary_context;
 if(!video||video==options||video->parent!=options){error=EIO;goto done;}
 error=wait_active(s,&input,video);if(error)goto done;
 struct ssx3_ui_object *bright=ssx3_ui_graph_find(&video->first_screen->graph,ssx3_ui_name_id("brightxbox"));
 struct ssx3_ui_object *bars=ssx3_ui_graph_find(&video->first_screen->graph,ssx3_ui_name_id("barsxbox"));
 if(!bright||!bars||!(bright->flags&0x40u)){error=EIO;goto done;}
 if(!ssx3_ui_engine_draw(s->ui_engine,s->process->renderer,banks,&render->view)){error=s->ui_engine->native_error?s->ui_engine->native_error:EIO;goto done;}
 ssx3_native_renderer_frame(s->process->renderer,banks);
 ssx3_native_renderer_frame(s->process->renderer,banks);
 if(ssx3_renderer_has_error(s->process->renderer)){error=s->process->renderer->native_error?s->process->renderer->native_error:EIO;goto done;}
 stage="THX second page and retirement";
 if(!ssx3_fe_game_options_video_confirm(video,&error))goto done;
 if((bright->flags&0x40u)||!(bars->flags&0x40u)){error=EIO;goto done;}
 if(!ssx3_ui_engine_draw(s->ui_engine,s->process->renderer,banks,&render->view)){error=s->ui_engine->native_error?s->ui_engine->native_error:EIO;goto done;}
 ssx3_native_renderer_frame(s->process->renderer,banks);
 ssx3_native_renderer_frame(s->process->renderer,banks);
 if(ssx3_renderer_has_error(s->process->renderer)){error=s->process->renderer->native_error?s->process->renderer->native_error:EIO;goto done;}
 if(!ssx3_fe_game_options_video_confirm(video,&error))goto done;
 error=wait_return(s,&input,options);if(error)goto done;
 /* Exercise a real language transition with the already constructed sound,
  * file and speech owners. The reset below then exercises the reverse
  * transition when the system's configured default differs. */
 stage="speech language transition";
 if(!s->process->audio||!s->process->audio->owner){error=EINVAL;goto done;}
 struct ssx3_native_sound_context *sound=s->process->audio->owner;
 unsigned language=sound->language==2?0u:1u;
 config->current.flags=(config->current.flags&~(7u<<22))|(language<<22);
 error=ssx3_native_sound_context_reload_language(sound);if(error)goto done;
 if(sound->language!=(language==1?2:1)||sound->speech_reload_phase||!sound->speech.voices||!sound->speech.voices[0]){error=EIO;goto done;}

 unsigned chosen=((config->current.flags>>19)&1u)^1u;ssx3_ui_selector_select(selector,(uint8_t)chosen);
 stage="real speed unit effect";if(!options->ops->menu_notify(options,object,9,&error))goto done;
 if(((config->current.flags>>19)&1u)!=chosen||!s->process->settings_dirty[0]){error=EIO;goto done;}
 stage="real reset modal";if(!options->ops->menu_notify(options,object,7,&error))goto done;
 struct ssx3_ui_context *modal=s->ui_engine->first_primary_context;
 if(!modal||modal->parent!=options){error=EIO;goto done;}
 error=wait_active(s,&input,modal);if(error)goto done;
 struct ssx3_ui_object *yes=ssx3_ui_graph_find(&modal->first_screen->graph,ssx3_ui_name_id("yes"));
 menu_object=yes?yes->parent:NULL;
 if(!yes||!menu_object||!menu_object->definition||menu_object->definition->node_kind!=3){error=EINVAL;goto done;}
 struct ssx3_ui_menu *menu=(void *)menu_object;unsigned yes_index=0;
 struct ssx3_ui_object *child=menu->group.first;
 while(child&&child!=yes){child=child->next;++yes_index;}
 if(!child||yes_index>255||!ssx3_ui_menu_select_index(menu,(unsigned char)yes_index,&error)||
    !ssx3_ui_menu_action(menu,0,&error)){if(!error)error=EINVAL;goto done;}
 for(unsigned i=0;i<10000&&s->ui_engine->first_primary_context==modal;i++){
  error=tick(s,&input);if(error)goto done;
  if(s->ui_engine->pending_primary){struct timespec delay={0,1000000};if(nanosleep(&delay,NULL)){error=errno;goto done;}}
  if(i==9999){error=ETIMEDOUT;goto done;}}
 stage="real return to help";
 struct ssx3_ui_object *pair=ssx3_ui_graph_find(&options->first_screen->graph,ssx3_ui_name_id("4"));
 if(!pair||!pair->definition||pair->definition->node_kind!=5){error=EINVAL;goto done;}
 if(!ssx3_ui_pair_action((void *)pair,1,&error))goto done;
 if(!s->help_context||!ssx3_fe_help_context(s->help_context)->registered){error=EIO;goto done;}
 for(unsigned i=0;s->game_options_context&&i<10000;i++){
  error=tick(s,&input);if(error)goto done;
  if(i==9999){error=ETIMEDOUT;goto done;}}
 fprintf(stderr,"GAME_OPTIONS_PASS actual_Help_selector_calibration_cancel_confirm_THX_GPU_language_reload_reset_return_cleanup\n");
done:
 if(error)fprintf(stderr,"game options fixture stage=%s error=%d engine=%d\n",stage,error,s->ui_engine->native_error);
 /* Preserve the caller's real owners; retire all contexts before restoring
  * fixture-owned settings, and never close a child still parented by us. */
 if(s->ui_engine->pending_primary&&!ssx3_native_first_state_destroy_context(s,s->ui_engine->pending_primary)){
  fprintf(stderr,"game options fixture retained pending context\n");return error?error:EBUSY;}
 while(s->ui_engine->first_primary_context){struct ssx3_ui_context *context=s->ui_engine->first_primary_context;
  if(!ssx3_native_first_state_destroy_context(s,context)){fprintf(stderr,"game options fixture retained context\n");return error?error:EBUSY;}}
 if(s->game_options_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_game_options_ui(s->game_options_context)))return error?error:EBUSY;
 if(s->help_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_help_context(s->help_context)))return error?error:EBUSY;
 config->current=old_current;config->stored=old_stored;s->process->settings_dirty[0]=old_dirty;
 int restore=0;if(!ssx3_native_process_renderer_settings(s->process,&restore)&&!error)error=restore?restore:EIO;
 if(s->process->locale&&!ssx3_ui_locale_set_language(s->process->locale,(uint8_t)((old_current.flags>>22)&7u),s->process->files,s->process->file_priority,&restore)&&!error)error=restore?restore:EIO;
 if(s->process->audio&&s->process->audio->owner){restore=ssx3_native_sound_context_reload_language(s->process->audio->owner);if(restore&&!error)error=restore;}
 return error;
}
