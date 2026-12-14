#include "frontend/riders/rider_uber.h"
#include "frontend/riders/character_setup.h"
#include "frontend/startup/owner.h"
#include "services/process/game_process_context.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_services.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/render.h"
#include "rendering/startup/process.h"
#include "rendering/frames/frame.h"
#include "scene/assets/poll.h"
#include "rendering/renderer/owner.h"
#include "rendering/commands/command_banks.h"
#include "services/game/game_camera.h"
#include "services/io/file_channel.h"
#include "frontend/ui/input.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/update.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
int ssx3_test_fe_wait_active(struct ssx3_native_first_state *,struct ssx3_ui_context *);
static int choose_command(struct ssx3_ui_menu *m,uint32_t command,int *error)
{unsigned index=0;for(struct ssx3_ui_object *v=m->group.first;v;v=v->next,++index)
 if(v->command==command)return index<256&&ssx3_ui_menu_select_index(m,(uint8_t)index,error);*error=ENOENT;return 0;}
/* Real Rider action, 66ut_btnmap, native modal and returned Rider. The caller
 * supplies the same real UI, renderer, audio and Source owners as Bio. */
int ssx3_test_fe_rider_uber(struct ssx3_native_first_state *s,struct ssx3_ui_context **rider,
 struct ssx3_command_banks *banks,struct ssx3_renderer_process *renderer)
{
 if(!s||!s->process||!s->process->process_context||!s->process->files||!s->process->file_priority||!s->process->renderer||!s->ui_engine||!rider||!*rider||(*rider)->identity!=13||!(*rider)->registered||!banks||!renderer||s->rider_uber_context)return EINVAL;
 int error=0;const char *stage="Rider activation";struct ssx3_ui_context *uber=NULL;unsigned player=(uint8_t)(*rider)->equipment_category;
 struct ssx3_native_ui_controller *controllers[4]={0};struct ssx3_native_ui_input input={.controllers=controllers};struct timespec delay={0,1000000};
 struct ssx3_character_process *characters=NULL;struct ssx3_character_option *option=NULL,saved={0};int32_t character=-1;uint32_t credit=0;struct ssx3_character_option saved_profiles[3][10][85];int saved_options=0,mode_changed=0;int32_t old_session=s->process->process_context->game_mode.selection.session;
 if(player>=2||!ssx3_game_services_characters(s->process->services,&characters,&error)||!ssx3_game_services_current_character(s->process->services,player,&character,&error)||character<0||character>=10)goto fail;
 if(!ssx3_game_services_mode_session(s->process->services,0,&error))goto fail;mode_changed=1;
 if((error=ssx3_test_fe_wait_active(s,*rider)))goto fail;
 struct ssx3_ui_object *choice=NULL;struct ssx3_ui_menu *menu=NULL;
 for(size_t i=0;i<(*rider)->first_screen->graph.count;i++){struct ssx3_ui_object *v=(*rider)->first_screen->graph.objects[i];
  if(v&&v->command==7&&v->parent&&v->parent->definition&&v->parent->definition->node_kind==3){choice=v;menu=(void *)v->parent;break;}}
 stage="actual Rider Uber action";if(!choice||!menu||!choose_command(menu,7,&error)||!ssx3_ui_menu_action(menu,0,&error))goto fail;
 uber=ssx3_fe_rider_uber_ui(s->rider_uber_context);if(!uber||!uber->registered||uber->identity!=18||uber->equipment_category!=(int8_t)player){error=EIO;goto fail;}*rider=NULL;
 stage="actual Uber activation";if((error=ssx3_test_fe_wait_active(s,uber)))goto fail;
 uint32_t fov_bits=0;memcpy(&fov_bits,&s->camera.projection[0],sizeof fov_bits);
 if(fov_bits!=UINT32_C(0x3edf66f3)||s->camera.position[0]!=0.0f||s->camera.position[1]!=660.0f||s->camera.position[2]!=80.0f){error=EIO;goto fail;}
 /* 8AD20 is dispatched by the real UI update; the production actor update
  * and scene poll supply the actual model/animation publications. */
 stage="actual Uber actor and 1B4 pose";int ready=0;
 for(unsigned attempt=0;attempt<5000;attempt++){
  if(!ssx3_native_file_pump_actor(s->process->files,&error))goto fail;
  if(ssx3_native_ui_engine_update(s->ui_engine,&input,&error)!=SSX3_NATIVE_UI_UPDATE_OK)goto fail;
  ssx3_native_renderer_frame(s->process->renderer,banks);
  if(ssx3_renderer_has_error(s->process->renderer)){error=s->process->renderer->native_error?s->process->renderer->native_error:EIO;goto fail;}
  if(!ssx3_scene_asset_poll(&s->scene_assets,s->process->files,NULL,s->process->file_priority)){error=s->scene_assets.last_failure.native_error?s->scene_assets.last_failure.native_error:EIO;goto fail;}
  error=ssx3_native_first_state_update_actors(s);if(error)goto fail;
  struct ssx3_menu_actor *actor=&s->actors[player];
  if(actor->asset_group==character&&actor->state_flags[0]&&actor->state_flags[1]&&actor->state_flags[2]&&actor->state_flags[3]&&
     actor->animation&&actor->pose_bones_resolved&&actor->transform_override&&actor->current_transform[0]==-228.0f&&
     actor->current_transform[1]==-205.0f&&actor->current_transform[2]==63.0f&&actor->effects_visible&&actor->draw_visible){ready=1;break;}
  if(nanosleep(&delay,NULL)){error=errno;goto fail;}
 }
 if(!ready){error=ETIMEDOUT;goto fail;}
 struct ssx3_ui_object *main=ssx3_ui_graph_find(&uber->first_screen->graph,ssx3_ui_name_id("MenuMain"));
 struct ssx3_ui_object *trick=ssx3_ui_graph_find(&uber->first_screen->graph,ssx3_ui_name_id("MenuTrick"));
 if(!main||!trick||!main->definition||main->definition->node_kind!=3||!trick->definition||trick->definition->node_kind!=3){error=EINVAL;goto fail;}
 const struct ssx3_game_uber_choice *choices=NULL;unsigned count=0;
 if(!ssx3_game_services_uber_options(s->process->services,player,1,&choices,&count,&option,&error)||count<3||!option){if(!error)error=EIO;goto fail;}
 saved=*option;for(unsigned i=0;i<3;i++)for(unsigned j=0;j<10;j++)memcpy(saved_profiles[i][j],characters->profiles[i][j].options,sizeof saved_profiles[i][j]);
 saved_options=1;credit=characters->profiles[player][character].progress[0];
 /* Isolated real profile inputs exercise a paid authored entry. Restore them
  * through the same actual commit before returning to the caller. */
 option->unlocked|=7u;option->available|=4u;characters->profiles[player][character].progress[0]=20000;
 stage="actual group and paid trick action";
 if(!choose_command((void *)main,1,&error)||!ssx3_ui_menu_action((void *)main,0,&error)||!choose_command((void *)trick,2,&error))goto fail;
 stage="actual authored trick preview";if(!ssx3_ui_menu_action((void *)trick,3,&error))goto fail;
 stage="actual paid trick action";if(!ssx3_ui_menu_action((void *)trick,0,&error))goto fail;
 struct ssx3_ui_context *modal=s->ui_engine->first_primary_context;if(!modal||modal==uber||modal->identity!=7||modal->parent!=uber){error=EIO;goto fail;}
 if((error=ssx3_test_fe_wait_active(s,modal)))goto fail;
 struct ssx3_ui_object *yes=ssx3_ui_graph_find(&modal->first_screen->graph,ssx3_ui_name_id("yes"));
 if(!yes||!yes->parent||!yes->parent->definition||yes->parent->definition->node_kind!=3){error=EINVAL;goto fail;}
 struct ssx3_ui_menu *yes_menu=(void *)yes->parent;unsigned index=0;struct ssx3_ui_object *v=yes_menu->group.first;
 while(v&&v!=yes){v=v->next;++index;}if(!v||index>255||!ssx3_ui_menu_select_index(yes_menu,(uint8_t)index,&error)||!ssx3_ui_menu_action(yes_menu,0,&error))goto fail;
 stage="actual purchase retirement";
 for(unsigned i=0;s->ui_engine->first_primary_context==modal;i++){
  if(!ssx3_native_file_pump_actor(s->process->files,&error)||ssx3_native_ui_engine_update(s->ui_engine,&input,&error)!=SSX3_NATIVE_UI_UPDATE_OK)goto fail;
  if(i==9999){error=ETIMEDOUT;goto fail;}if(nanosleep(&delay,NULL)){error=errno;goto fail;}}
 if((option->available&4u)||option->selected!=2||characters->profiles[player][character].progress[0]!=(uint32_t)(20000-choices[2].cost)){error=EIO;goto fail;}
 stage="actual Uber actor and UI draw";
 ssx3_native_game_camera_update_view(&s->camera,s->process->renderer->owner->world->game_camera_basis);
 unsigned bank=(unsigned)(s->process->renderer->frame_number%2);if(bank>1){error=EINVAL;goto fail;}
 size_t before=banks->bank[bank].used;error=ssx3_native_first_state_draw_actors(s,renderer);if(error)goto fail;
 if(banks->bank[bank].used<=before){error=EIO;goto fail;}
 if(!ssx3_ui_engine_draw(s->ui_engine,s->process->renderer,banks,&renderer->view)){error=s->ui_engine->native_error?s->ui_engine->native_error:EIO;goto fail;}
 for(unsigned i=0;i<2;i++){ssx3_native_renderer_frame(s->process->renderer,banks);if(ssx3_renderer_has_error(s->process->renderer)){error=s->process->renderer->native_error?s->process->renderer->native_error:EIO;goto fail;}}
 stage="actual Uber return";
 if(!ssx3_ui_menu_action((void *)trick,1,&error)||!ssx3_ui_menu_action((void *)main,1,&error))goto fail;
 *rider=ssx3_fe_character_setup_context(s->character_setup);if(!*rider||!(*rider)->registered||(*rider)->identity!=13){error=EIO;goto fail;}
 if((error=ssx3_test_fe_wait_active(s,*rider)))goto fail;uber=NULL;
fail:
 if(mode_changed){int restore=0;if(!ssx3_game_services_mode_session(s->process->services,old_session,&restore)&&!error)error=restore?restore:EIO;}
 if(saved_options){*option=saved;characters->profiles[player][character].progress[0]=credit;
  for(unsigned i=0;i<3;i++)for(unsigned j=0;j<10;j++)memcpy(characters->profiles[i][j].options,saved_profiles[i][j],sizeof saved_profiles[i][j]);}
 if(error)fprintf(stderr,"Rider Uber fixture stage=%s error=%d engine=%d\n",stage,error,s->ui_engine->native_error);
 /* The enclosing input session retires all actual contexts on failure. Do not
  * dereference an outgoing owner after the engine may have retired it. */
 return error;
}
