#include "frontend/options/audio_menus.h"
#include "frontend/riders/character_setup.h"
#include "frontend/ui/delegate.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_configuration.h"
#include "services/game/game_music.h"
#include "audio/process/sound_process.h"
#include "audio/music/context.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/update.h"
#include "frontend/ui/input.h"
#include "services/game/game_action_owner.h"
#include "services/io/file_channel.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/render.h"
#include "rendering/startup/process.h"
#include "rendering/frames/frame.h"
#include <errno.h>
#include <stdio.h>
#include <time.h>

static int select_named(struct ssx3_ui_menu *menu,struct ssx3_ui_object *target,int *error)
{
 unsigned index=0;struct ssx3_ui_object *v=menu->group.first;
 while(v&&v!=target){v=v->next;++index;}
 if(!v||index>255){*error=EINVAL;return 0;}return ssx3_ui_menu_select_index(menu,(uint8_t)index,error);
}
int ssx3_test_fe_wait_active(struct ssx3_native_first_state *s,struct ssx3_ui_context *context)
{
 struct ssx3_native_ui_controller *controllers[4]={0};struct ssx3_native_ui_input input={.controllers=s->process->actions?s->process->actions->controller_slots:controllers};
 struct timespec delay={0,1000000};
 for(unsigned i=0;i<10000;i++){
  if(context->registered&&(context->state_flags&0x20u)&&((context->state_flags>>8)&63u)==5u&&context->first_screen)return 0;
  int error=0;if(!ssx3_native_file_pump_actor(s->process->files,&error))return error?error:EIO;
  if(ssx3_native_ui_engine_update(s->ui_engine,&input,&error)!=SSX3_NATIVE_UI_UPDATE_OK)return error?error:EIO;
  if(context->registered&&(context->state_flags&0x20u)&&((context->state_flags>>8)&63u)==5u&&context->first_screen)return 0;
  if(nanosleep(&delay,NULL))return errno;
 }
 return ETIMEDOUT;
}
/* Called at the existing fixture's real active Setup owner. The actual
 * authored entries 0 and 1 are placed in the isolated fixture profile, then
 * original profile and sound values are restored through their real owners.
 * A failure retains any unfinished context for the enclosing fixture cleanup. */
int ssx3_test_fe_audio_menus(struct ssx3_native_first_state *s,struct ssx3_ui_context **setup,
 struct ssx3_command_banks *banks,struct ssx3_renderer_process *render)
{
 if(!s||!s->process||!s->process->audio||!s->process->audio->owner||!setup||!*setup||
    !(*setup)->registered||(*setup)->identity!=12||!(*setup)->first_screen||!banks||!render||
    s->audio_menu_context||s->request_line_context)return EINVAL;
 struct ssx3_native_game_audio *audio=s->process->audio;struct ssx3_native_sound_context *sound=audio->owner;
 if(audio->music->frontend_count<2||audio->music->frontend_count>audio->music->count)return ENODATA;
 int error=0;const char *stage="profile admission";int32_t character=-1;unsigned player=(uint8_t)(*setup)->equipment_category;
 struct ssx3_game_song_profile saved;if(player>=2||!ssx3_game_services_current_character(s->process->services,player,&character,&error)||character<0||
  !ssx3_game_services_song_profile(s->process->services,player,(unsigned)character,&saved,&error))return error?error:EINVAL;
 int32_t saved_output=sound->settings.output_mode;uint64_t saved_request=sound->request_playlist;uint32_t saved_game_mode=audio->game_music_mode;
 if(!ssx3_game_services_song_profile_mode(s->process->services,player,(unsigned)character,0,&error)||
    !ssx3_game_services_song_profile_unlocked(s->process->services,player,(unsigned)character,3,&error)||
    !ssx3_game_services_song_profile_enabled(s->process->services,player,(unsigned)character,3,&error))goto fail;
 struct ssx3_ui_object *menu_object=ssx3_ui_graph_find(&(*setup)->first_screen->graph,ssx3_ui_name_id("Menu"));
 struct ssx3_ui_object *radio=ssx3_ui_graph_find(&(*setup)->first_screen->graph,ssx3_ui_name_id("Option_Radio"));
 if(!menu_object||!radio||!menu_object->definition||menu_object->definition->node_kind!=3||radio->command!=3){error=EINVAL;goto fail;}
 /* The enclosing typed-confirm component explicitly retired its predecessor.
  * Reenter this sole isolated root through real unlink/registration, then let
  * the actual UI engine activate it. Never write a phase or input sample. */
 if(!((*setup)->state_flags&0x20u)){
  if(s->ui_engine->first_primary_context!=*setup||(*setup)->next||s->ui_engine->pending_primary){error=EBUSY;goto fail;}
  ssx3_ui_context_unlink(*setup);
  if(ssx3_ui_engine_register_primary(s->ui_engine,*setup)!=SSX3_UI_ENGINE_OK){error=EINVAL;goto fail;}
 }
 stage="actual Setup activation";error=ssx3_test_fe_wait_active(s,*setup);if(error)goto fail;
 stage="actual Setup to Audio action";if(!select_named((void *)menu_object,radio,&error)||!ssx3_ui_menu_action((void *)menu_object,0,&error))goto fail;
 struct ssx3_ui_context *audio_context=ssx3_fe_audio_menu_ui(s->audio_menu_context);
 if(!audio_context||!audio_context->registered||audio_context->identity!=16){error=EIO;goto fail;}
 *setup=NULL;
 stage="actual Audio activation and predecessor retirement";error=ssx3_test_fe_wait_active(s,audio_context);if(error)goto fail;
 struct ssx3_ui_object *audio_menu=ssx3_ui_graph_find(&audio_context->first_screen->graph,ssx3_ui_name_id("Menu"));
 struct ssx3_ui_object *edit=ssx3_ui_graph_find(&audio_context->first_screen->graph,ssx3_ui_name_id("edit req"));
 if(!audio_menu||!edit||edit->command!=4||!audio_menu->definition||audio_menu->definition->node_kind!=3){error=EINVAL;goto fail;}
 stage="actual Request Line action";if(!select_named((void *)audio_menu,edit,&error)||!ssx3_ui_menu_action((void *)audio_menu,0,&error))goto fail;
 struct ssx3_ui_context *request=ssx3_fe_audio_menu_ui(s->request_line_context);
 if(!request||!request->registered||request->identity!=17){error=EIO;goto fail;}
 stage="actual Request Line activation and draw";error=ssx3_test_fe_wait_active(s,request);if(error)goto fail;
 if(!ssx3_ui_engine_draw(s->ui_engine,s->process->renderer,banks,&render->view)){error=s->ui_engine->native_error?s->ui_engine->native_error:EIO;goto fail;}
 ssx3_native_renderer_frame(s->process->renderer,banks);if(ssx3_renderer_has_error(s->process->renderer)){error=s->process->renderer->native_error;goto fail;}
 struct ssx3_ui_object *list=ssx3_ui_graph_find(&request->first_screen->graph,ssx3_ui_name_id("Menu0000"));
 if(!list||!list->definition||list->definition->node_kind!=3){error=EINVAL;goto fail;}
 stage="actual toggle and preview";if(!ssx3_ui_menu_select_index((void *)list,0,&error)||!ssx3_ui_menu_action((void *)list,0,&error)||!ssx3_ui_menu_action((void *)list,3,&error))goto fail;
 stage="last enabled song admission";uint32_t answer=0;
 if(!request->ops->menu_query(request,list,6,1,&answer,&error)||answer!=0x10){if(!error)error=EIO;goto fail;}
 stage="Request Line to Audio";if(!ssx3_ui_menu_action((void *)list,1,&error))goto fail;
 audio_context=ssx3_fe_audio_menu_ui(s->audio_menu_context);if(!audio_context||!audio_context->registered){error=EIO;goto fail;}
 error=ssx3_test_fe_wait_active(s,audio_context);if(error)goto fail;
 audio_menu=ssx3_ui_graph_find(&audio_context->first_screen->graph,ssx3_ui_name_id("Menu"));if(!audio_menu){error=EINVAL;goto fail;}
 stage="actual Audio back to Setup";if(!ssx3_ui_menu_action((void *)audio_menu,1,&error))goto fail;
 *setup=ssx3_fe_character_setup_context(s->character_setup);if(!*setup||!(*setup)->registered||(*setup)->identity!=12){error=EIO;goto fail;}
 error=ssx3_test_fe_wait_active(s,*setup);if(error)goto fail;
 stage="real profile and sound restoration";
 if(!ssx3_game_services_song_profile_mode(s->process->services,player,(unsigned)character,saved.mode,&error)||
    !ssx3_game_services_song_profile_unlocked(s->process->services,player,(unsigned)character,saved.unlocked,&error)||
    !ssx3_game_services_song_profile_enabled(s->process->services,player,(unsigned)character,saved.enabled,&error)||
    !ssx3_native_game_audio_request_list(audio,saved_request,&error))goto fail;
 struct ssx3_game_configuration *config=NULL;if(!ssx3_game_services_configuration(s->process->services,&config,&error))goto fail;
 int completed=0;if(!ssx3_native_game_audio_ui_mode(audio,saved_output,(uint8_t)((config->current.flags>>17)&1u),&completed,&error)||!completed)goto fail;
 if(!ssx3_native_game_audio_set_mode(audio,(int32_t)saved_game_mode,&error))goto fail;
 return 0;
fail:
 if(!error)error=EIO;fprintf(stderr,"Audio menus fixture stage=%s error=%d engine=%d\n",stage,error,s->ui_engine->native_error);return error;
}

/* The purchase argument is the real Request Line constructor input used by
 * Lodge. This isolated component check does not claim that Lodge is adopted. */
int ssx3_test_fe_audio_purchase(struct ssx3_native_first_state *s)
{
 if(!s||!s->process||!s->ui_engine||!s->process->audio||!s->process->audio->music||
    s->request_line_context||s->ui_engine->first_primary_context||s->ui_engine->pending_primary||
    s->process->audio->music->frontend_count<7)return EINVAL;
 struct ssx3_native_ui_controller *controllers[4]={0};
 struct ssx3_native_ui_input input={.controllers=controllers};
 int error=0;const char *stage="profile";int32_t character=-1;
 /* Explicit component input through actual7E450, as in the character
  * confirm fixture. This assigns UI ownership; no device/input flags change. */
 if(!ssx3_fe_ui_delegate_assign_controller(s->fe_delegate,0,1,&error))return error?error:EIO;
 struct ssx3_game_song_profile saved,after;
 if(!ssx3_game_services_current_character(s->process->services,0,&character,&error)||character<0||
    !ssx3_game_services_song_profile(s->process->services,0,(unsigned)character,&saved,&error))return error?error:EINVAL;
 struct ssx3_character_process *characters=NULL;
 if(!ssx3_game_services_characters(s->process->services,&characters,&error)||!characters)return error?error:EIO;
 uint32_t saved_credit=characters->profiles[0][character].progress[0];
 unsigned pass=0;
again:
 characters->profiles[0][character].progress[0]=pass?6000u:saved_credit;
 if(!ssx3_game_services_song_profile_unlocked(s->process->services,0,(unsigned)character,pass?63u:1u,&error)||
    !ssx3_game_services_song_profile_enabled(s->process->services,0,(unsigned)character,1,&error))goto done;
 stage="construct real purchase request";
 if(!ssx3_fe_audio_menu_construct(&s->request_line_context,s,0,1,1,&error))goto done;
 struct ssx3_ui_context *request=ssx3_fe_audio_menu_ui(s->request_line_context);
 if(ssx3_ui_engine_register_primary(s->ui_engine,request)!=SSX3_UI_ENGINE_OK){error=EINVAL;goto done;}
 struct timespec delay={0,1000000};
 for(unsigned i=0;;i++){
  if(!ssx3_native_file_pump_actor(s->process->files,&error))goto done;
  if(ssx3_native_ui_engine_update(s->ui_engine,&input,&error)!=SSX3_NATIVE_UI_UPDATE_OK)goto done;
  if(request->registered&&(request->state_flags&0x20u)&&((request->state_flags>>8)&63u)==5u&&request->first_screen)break;
  if(i==9999){error=ETIMEDOUT;goto done;}if(nanosleep(&delay,NULL)){error=errno;goto done;}
 }
 struct ssx3_ui_object *list=ssx3_ui_graph_find(&request->first_screen->graph,ssx3_ui_name_id("Menu0000"));
 if(!list||!list->definition||list->definition->node_kind!=3){error=EINVAL;goto done;}
 stage="actual locked song action";
 if(!ssx3_ui_menu_select_index((void *)list,pass?6:1,&error)||!ssx3_ui_menu_action((void *)list,0,&error))goto done;
 struct ssx3_ui_context *modal=s->ui_engine->first_primary_context;
 if(!modal||modal==request||modal->identity!=7||modal->parent!=request){error=EIO;goto done;}
 for(unsigned i=0;;i++){
  if(!ssx3_native_file_pump_actor(s->process->files,&error))goto done;
  if(ssx3_native_ui_engine_update(s->ui_engine,&input,&error)!=SSX3_NATIVE_UI_UPDATE_OK)goto done;
  if(modal->registered&&(modal->state_flags&0x20u)&&((modal->state_flags>>8)&63u)==5u&&modal->first_screen)break;
  if(i==9999){error=ETIMEDOUT;goto done;}if(nanosleep(&delay,NULL)){error=errno;goto done;}
 }
 struct ssx3_ui_object *yes=ssx3_ui_graph_find(&modal->first_screen->graph,ssx3_ui_name_id("yes"));
 struct ssx3_ui_object *menu=yes?yes->parent:NULL;
 if(!menu||!menu->definition||menu->definition->node_kind!=3||!select_named((void *)menu,yes,&error)||
    !ssx3_ui_menu_action((void *)menu,0,&error)){if(!error)error=EINVAL;goto done;}
 stage="real modal retirement and purchase";
 for(unsigned i=0;s->ui_engine->first_primary_context==modal;i++){
  if(!ssx3_native_file_pump_actor(s->process->files,&error))goto done;
  if(ssx3_native_ui_engine_update(s->ui_engine,&input,&error)!=SSX3_NATIVE_UI_UPDATE_OK)goto done;
  if(i==9999){error=ETIMEDOUT;goto done;}if(nanosleep(&delay,NULL)){error=errno;goto done;}
 }
 if(!ssx3_game_services_song_profile(s->process->services,0,(unsigned)character,&after,&error)||
    (after.unlocked&(pass?64u:2u))==0||after.credit!=(pass?1000:saved.credit)){if(!error)error=EIO;goto done;}
 if(!ssx3_native_first_state_destroy_context(s,request)){error=EBUSY;goto done;}
 if(!pass++){stage="paid purchase";goto again;}
done:
 if(error)fprintf(stderr,"Audio purchase fixture stage=%s error=%d engine=%d\n",stage,error,s->ui_engine->native_error);
 while(s->ui_engine->first_primary_context){if(!ssx3_native_first_state_destroy_context(s,s->ui_engine->first_primary_context)){if(!error)error=EBUSY;break;}}
 characters->profiles[0][character].progress[0]=saved_credit;
 int restore_error=0;
 if(!ssx3_game_services_song_profile_unlocked(s->process->services,0,(unsigned)character,saved.unlocked,&restore_error)&&!error)error=restore_error?restore_error:EIO;
 restore_error=0;if(!ssx3_game_services_song_profile_enabled(s->process->services,0,(unsigned)character,saved.enabled,&restore_error)&&!error)error=restore_error?restore_error:EIO;
 return error;
}
