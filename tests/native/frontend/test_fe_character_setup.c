/* Reused character fixture continuation. The caller owns real renderer,
 * frontend, services, animation and audio owners until this returns. */
#include "frontend/startup/owner.h"
#include "frontend/riders/character_select.h"
#include "frontend/riders/character_setup.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/delegate.h"
#include "frontend/menus/context_factory.h"
#include "services/modes/game_mode_selection.h"
#include "services/game/game_music.h"
#include "services/game/game_services.h"
#include "frontend/riders/cheat_character.h"
#include "services/saves/autoload_popup.h"
#include "audio/process/sound_process.h"
#include "audio/speech/events.h"
#include "services/process/game_process_context.h"
#include "services/process/process_startup.h"
#include "rendering/frames/frame.h"
#include "rendering/startup/process.h"
#include "rendering/commands/command_banks.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/input.h"
#include "frontend/ui/update.h"
#include "frontend/ui/menu.h"
#include "services/io/file_channel.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

int ssx3_test_fe_equipment(struct ssx3_native_first_state *,struct ssx3_ui_context **,
 struct ssx3_command_banks *,struct ssx3_renderer_process *);
struct ssx3_map_texture_catalog;
int ssx3_test_fe_event_select(struct ssx3_native_first_state *,struct ssx3_ui_context **,
 struct ssx3_command_banks *,struct ssx3_renderer_process *,const struct ssx3_map_texture_catalog *);

/* Retire the actual modal through the shared UI lifecycle. Stop when the
 * engine releases that allocation; no next controller sample is invented. */
static int retire_modal(struct ssx3_native_first_state *state,struct ssx3_ui_context **slot)
{
 struct ssx3_native_ui_controller *controllers[4]={0};
 struct ssx3_native_ui_input input={.controllers=controllers};
 struct ssx3_ui_context *child=*slot;
 for(unsigned tick=0;tick<1000;tick++){
  int error=0;
  if(!ssx3_native_file_pump_actor(state->process->files,&error))return error?error:EIO;
  enum ssx3_native_ui_update_status status=ssx3_native_ui_engine_update(state->ui_engine,&input,&error);
  int retained=state->ui_engine->pending_primary==child;
  for(struct ssx3_ui_context *c=state->ui_engine->first_primary_context;c;c=c->next)if(c==child)retained=1;
  if(!retained)*slot=NULL;
  if(status!=SSX3_NATIVE_UI_UPDATE_OK)return error?error:EIO;
  if(!retained)return 0;
 }
 return ETIMEDOUT;
}

int ssx3_test_fe_rewards(struct ssx3_native_first_state *,struct ssx3_ui_context **,struct ssx3_command_banks *,struct ssx3_renderer_process *,struct ssx3_native_file_provider *);
int ssx3_test_fe_rider_uber(struct ssx3_native_first_state *,struct ssx3_ui_context **,struct ssx3_command_banks *,struct ssx3_renderer_process *);
int ssx3_test_fe_rider_bio(struct ssx3_native_first_state *,struct ssx3_ui_context **,struct ssx3_command_banks *,struct ssx3_renderer_process *);
int ssx3_test_fe_audio_menus(struct ssx3_native_first_state *,struct ssx3_ui_context **,struct ssx3_command_banks *,struct ssx3_renderer_process *);
int ssx3_test_fe_wait_active(struct ssx3_native_first_state *,struct ssx3_ui_context *);

int ssx3_test_fe_character_setup(struct ssx3_native_first_state *state,struct ssx3_command_banks *banks,struct ssx3_renderer_process *renderer,const struct ssx3_map_texture_catalog *maps,struct ssx3_native_file_provider *rewards)
{
 if(!state||!state->process||!state->character_select||!state->fe_delegate||!state->ui_engine||
    !state->process->process_context||!state->process->renderer||!renderer||!banks||state->character_setup)return EINVAL;
 struct ssx3_game_mode_selection *selection=&state->process->process_context->game_mode.selection;
 struct ssx3_game_mode_selection saved=*selection;
 struct ssx3_ui_context *original=ssx3_fe_character_select_context(state->character_select),*setup=NULL,*rider=NULL,*cheat=NULL;
 int error=0;const char *stage="mode";
 if(ssx3_game_mode_selection_session(selection,1)){error=EINVAL;goto done;}
 /* Controller mask is the real frontend delegate input for this component;
  * no controller device or input sample is manufactured. */
 if(!ssx3_fe_ui_delegate_assign_controller(state->fe_delegate,0,1,&error))goto done;
 stage="actual typed character confirm";
 if(!ssx3_fe_character_select_confirm(state->character_select,0,0,&error))goto failed;
 setup=ssx3_fe_character_setup_context(state->character_setup);
 if(!setup||setup->identity!=12||!setup->registered||!state->actors[0].pending_character_audio[1])goto failed;
 /* Retire the real predecessor through its owner; it is not a synthetic
  * phase change and no controller sample or startup completion is invented. */
 if(!ssx3_native_first_state_destroy_context(state,original))goto failed;original=NULL;
 stage="activate actual setup";
 if(!setup->ops->activate(setup,&error)||
    !setup->ops->apply_activation(setup,1,&error))goto failed;
 if(!setup->first_screen||!ssx3_ui_graph_find(&setup->first_screen->graph,ssx3_ui_name_id("Option_Rider")))goto failed;
 stage="actual setup pose and draw";
 if(!ssx3_fe_character_setup_update_pose(state->character_setup,&error))goto failed;
 if(state->actors[0].pending_character_audio[1]||!state->actors[0].effects_visible||!state->actors[0].draw_visible)goto failed;
 if(!state->process->audio||!state->process->audio->owner)goto failed;
 struct ssx3_speech_schedule *speech=&state->process->audio->owner->process->speech_schedule;
 unsigned queued=0;
 for(unsigned i=0;i<16;i++)if(speech->pending[i].active&&speech->pending[i].request.event_id==UINT32_C(0x010020bc)&&
   speech->pending[i].request.parameter_count==1&&speech->pending[i].request.parameters[0]==32)++queued;
 unsigned mapped=0;
 struct ssx3_native_sound_context *sound=state->process->audio->owner;
 for(unsigned i=0;i<10;i++)if(sound->speech.timers[i].active&&sound->speech.timers[i].voice==0&&
    sound->speech.timers[i].event==0x20bc&&sound->speech.timers[i].category==4)++mapped;
 int32_t event_owner=-1;
 const struct ssx3_speech_event_record *record=ssx3_speech_events_find(&sound->process->speech_events,0,1,0x20bc,&event_owner);
 /* Original speech admission may decline a missing/chance-filtered event.
  * Do not force a queued utterance or alter the game's random selection. */
 if(!mapped||(!queued&&record&&record->chance>=100)){
  fprintf(stderr,"character speech mapping=%u queued=%u record=%d chance=%d gain=%g session=%u\n",
   mapped,queued,!!record,record?record->chance:-1,(double)sound->settings.values[4].requested,selection->session);
  stage="real selected-character speech admission";goto failed;}
 unsigned bank=(unsigned)(state->process->renderer->frame_number%2);size_t before=banks->bank[bank].used;
 error=ssx3_native_first_state_draw_actors(state,renderer);if(error||banks->bank[bank].used<=before)goto failed;
 for(unsigned frame=0;frame<2;frame++){
  ssx3_native_renderer_frame(state->process->renderer,banks);
  if(ssx3_renderer_has_error(state->process->renderer)){error=state->process->renderer->native_error;goto failed;}
 }
 stage="actual Audio menu lifecycle";
 error=ssx3_test_fe_audio_menus(state,&setup,banks,renderer);if(error)goto failed;
 /* The real BRONCO cheat is a source-authenticated unlock producer. */
 int recognized=0;
 if(!ssx3_game_services_apply_cheat(state->process->services,NULL,"BRONCO",&recognized,&error)||!recognized)goto failed;
 stage="actual Setup to Rider action and activation";
 struct ssx3_ui_object *setup_menu=ssx3_ui_graph_find(&setup->first_screen->graph,ssx3_ui_name_id("Menu"));
 struct ssx3_ui_object *rider_option=ssx3_ui_graph_find(&setup->first_screen->graph,ssx3_ui_name_id("Option_Rider"));
 if(!setup_menu||!rider_option||!setup_menu->definition||setup_menu->definition->node_kind!=3||rider_option->command!=2)goto failed;
 struct ssx3_ui_menu *menu=(void *)setup_menu;unsigned rider_index=0;
 struct ssx3_ui_object *item=menu->group.first;
 while(item&&item!=rider_option){item=item->next;++rider_index;}
 if(!item||rider_index>255||!ssx3_ui_menu_select_index(menu,(uint8_t)rider_index,&error)||
    !ssx3_ui_menu_action(menu,0,&error))goto failed;
 rider=ssx3_fe_character_setup_context(state->character_setup);
 if(!rider||rider->identity!=13||!rider->registered)goto failed;
 setup=NULL; /* The UI engine owns the outgoing Setup until real retirement. */
 error=ssx3_test_fe_wait_active(state,rider);if(error)goto failed;
 struct ssx3_ui_object *rename=rider->first_screen?ssx3_ui_graph_find(&rider->first_screen->graph,ssx3_ui_name_id("Option_4")):NULL;
 if(!rename||rename->command!=8)goto failed;
 stage="actual unlocked variant child";
 struct ssx3_ui_object *variants=ssx3_ui_graph_find(&rider->first_screen->graph,ssx3_ui_name_id("Option_2"));
 if(!variants||variants->command!=6||!rider->ops->menu_notify(rider,variants,5,&error))goto failed;
 cheat=state->ui_engine->first_primary_context;
 if(!cheat||cheat->parent!=rider)goto failed;
 error=ssx3_test_fe_wait_active(state,cheat);if(error)goto failed;
 static const char *const portraits[]={"pic1","pic2","pic3","pic4","pic5","pic6"};
 for(unsigned i=0;i<6;i++){struct ssx3_ui_object *portrait=ssx3_ui_graph_find(&cheat->first_screen->graph,ssx3_ui_name_id(portraits[i]));
  if(!portrait||((portrait->flags&0x20u)&&(portrait->flags&0x40u)))goto failed;}
 struct ssx3_ui_object *pics=cheat->first_screen?ssx3_ui_graph_find(&cheat->first_screen->graph,ssx3_ui_name_id("6pics")):NULL;
 if(!pics||!pics->definition||pics->definition->node_kind!=3||
    !ssx3_ui_menu_select_index((struct ssx3_ui_menu *)pics,1,&error)||
    !ssx3_ui_menu_action((struct ssx3_ui_menu *)pics,0,&error))goto failed;
 int32_t actual_variant=0;if(!ssx3_game_services_character_variant(state->process->services,0,&actual_variant,&error)||(actual_variant<10||actual_variant>=30))goto failed;
 error=retire_modal(state,&cheat);if(error)goto failed;
 stage="actual rider name child";
 if(!rider->ops->menu_notify(rider,rename,5,&error))goto failed;
 struct ssx3_ui_context *keyboard=state->ui_engine->first_primary_context;
 if(!keyboard||keyboard->parent!=rider||keyboard==rider)goto failed;
 error=ssx3_test_fe_wait_active(state,keyboard);if(error)goto failed;
 /* The real unconfirmed child return has no name mutation. */
 if(!keyboard->ops->menu_notify(keyboard,NULL,6,&error)||
    !rider->ops->menu_notify(rider,NULL,14,&error))goto failed;
 error=retire_modal(state,&keyboard);if(error)goto failed;
 stage="actual rider name confirmation";
 if(!rider->ops->menu_notify(rider,rename,5,&error))goto failed;
 keyboard=state->ui_engine->first_primary_context;
 if(!keyboard||keyboard->parent!=rider)goto failed;
 error=ssx3_test_fe_wait_active(state,keyboard);if(error)goto failed;
 /* The concrete keyboard owns the native context prefix. The component
  * supplies text and activates its real configured Enter key, using75020
  * shared with the controller; it never writes a confirmation flag. */
 struct ssx3_autoload_keyboard *keys=(void *)keyboard;
 if(!ssx3_ui_keyboard_set_text(keys,"NATIVE",&error)||
    !ssx3_ui_keyboard_select_current(keys,0,&error)||!ssx3_ui_keyboard_confirmed(keys))goto failed;
 error=retire_modal(state,&keyboard);if(error)goto failed;
 const char *actual_name=NULL;
 if(!ssx3_game_services_profile_name(state->process->services,state->process->locale,0,&actual_name,&error)||
    !actual_name||strcmp(actual_name,"NATIVE"))goto failed;
 stage="actual Rider Bio four tabs and return";
 for(unsigned cycle=0;cycle<2;cycle++){
  error=ssx3_test_fe_rider_bio(state,&rider,banks,renderer);if(error)goto failed;
 }
 fprintf(stderr,"RIDER_BIO_PASS actual_Rider_four_tabs_text_portraits_GPU_return_reentry_cleanup\n");
 stage="actual Rewards and gallery owners";
 error=ssx3_test_fe_rewards(state,&rider,banks,renderer,rewards);if(error)goto failed;
 stage="actual Uber actor preview purchase and return";
 error=ssx3_test_fe_rider_uber(state,&rider,banks,renderer);if(error)goto failed;
 fprintf(stderr,"RIDER_UBER_PASS actual_Rider_actor_1B4_pose_trick_preview_GPU_purchase_commit_return_cleanup\n");
 stage="rider back to actual setup";
 struct ssx3_ui_object *rider_menu=ssx3_ui_graph_find(&rider->first_screen->graph,ssx3_ui_name_id("Menu"));
 if(!rider_menu||!rider_menu->definition||rider_menu->definition->node_kind!=3||
    !ssx3_ui_menu_action((void *)rider_menu,1,&error))goto failed;
 setup=ssx3_fe_character_setup_context(state->character_setup);
 if(!setup||setup->identity!=12||!setup->registered)goto failed;
 rider=NULL;error=ssx3_test_fe_wait_active(state,setup);if(error)goto failed;
 stage="actual Equipment actor and return";
 error=ssx3_test_fe_equipment(state,&setup,banks,renderer);if(error)goto failed;
 stage="actual Event/Rule and return";
 error=ssx3_test_fe_event_select(state,&setup,banks,renderer,maps);if(error)goto failed;
 fprintf(stderr,"EQUIPMENT_PASS actual_Setup_equipment_model_toggle_draw_return_cleanup\n");
 stage="setup back to actual character select";
 setup_menu=ssx3_ui_graph_find(&setup->first_screen->graph,ssx3_ui_name_id("Menu"));
 if(!setup_menu||!setup_menu->definition||setup_menu->definition->node_kind!=3||
    !ssx3_ui_menu_action((void *)setup_menu,1,&error))goto failed;
 struct ssx3_ui_context *back=ssx3_fe_character_select_context(state->character_select);
 if(!back||back->identity!=9||!back->registered||back->equipment_category!=0)goto failed;
 setup=NULL;error=ssx3_test_fe_wait_active(state,back);if(error)goto failed;
 fprintf(stderr,"CHARACTER_SETUP_PASS actual_confirm_capture_setup_RiderDetail_cheat_variant_keyboard_cancel_confirm_name_real_modal_retirement_back_speech20BC_mapping queued=%u native_owners\n",queued);
 goto done;
failed: if(!error)error=EIO;
done:
 if(error)fprintf(stderr,"character setup fixture stage=%s error=%d\n",stage,error);
 /* The fixture must retire only its real allocations; no synthetic frame or
  * completion is used to remove either context. */
 if(cheat){if(!ssx3_native_first_state_destroy_context(state,cheat)&&!error)error=EBUSY;}
 if(rider){if(!ssx3_native_first_state_destroy_context(state,rider)&&!error)error=EBUSY;}
 if(setup){if(!ssx3_native_first_state_destroy_context(state,setup)&&!error)error=EBUSY;}
 *selection=saved;return error;
}
