/* Reuses the frontend's real Source input, UI, renderer and file owners. */
#include "frontend/startup/owner.h"
#include "services/process/game_process_context.h"
#include "services/modes/game_mode.h"
#include "rendering/textures/map_textures.h"
#include "frontend/menus/event_select.h"
#include "frontend/menus/rule_select.h"
#include "frontend/riders/character_setup.h"
#include "frontend/riders/character_select.h"
#include "frontend/lodge/bragging.h"
#include "services/game/game_services.h"
#include "services/game/game_action_owner.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/selector.h"
#include "frontend/menus/rules.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/input.h"
#include "frontend/ui/update.h"
#include "frontend/ui/render.h"
#include "services/io/file_channel.h"
#include "rendering/startup/process.h"
#include "rendering/frames/frame.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
int ssx3_test_fe_bragging(struct ssx3_native_first_state *,struct ssx3_ui_context *,struct ssx3_command_banks *,struct ssx3_renderer_process *);
int ssx3_test_fe_wait_active(struct ssx3_native_first_state *,struct ssx3_ui_context *);
static struct ssx3_ui_menu *menu(struct ssx3_ui_context *c,const char *name)
{
 if(!c||!c->first_screen)return NULL;
 struct ssx3_ui_object *o=ssx3_ui_graph_find(&c->first_screen->graph,ssx3_ui_name_id(name));
 return o&&o->definition&&o->definition->node_kind==3?(void *)o:NULL;
}
static int action_named(struct ssx3_ui_context *c,const char *name,int *error)
{
 struct ssx3_ui_object *o=ssx3_ui_graph_find(&c->first_screen->graph,ssx3_ui_name_id(name));
 if(!o||!o->parent||!o->parent->definition||o->parent->definition->node_kind!=3){*error=EINVAL;return 0;}
 struct ssx3_ui_menu *m=(void *)o->parent;unsigned index=0;struct ssx3_ui_object *v=m->group.first;
 while(v&&v!=o){v=v->next;index++;}if(!v||index>255){*error=EINVAL;return 0;}
 return ssx3_ui_menu_select_index(m,(uint8_t)index,error)&&ssx3_ui_menu_action(m,0,error);
}
static int frame(struct ssx3_native_first_state *s,struct ssx3_map_textures *maps,
 struct ssx3_command_banks *banks,struct ssx3_renderer_process *render)
{
 int error=0;if(!ssx3_native_file_pump_actor(s->process->files,&error))return error?error:EIO;
 error=ssx3_map_textures_update(maps);if(error)return error;
 struct ssx3_native_ui_controller *controllers[4]={0};struct ssx3_native_ui_input input={.controllers=s->process->actions?s->process->actions->controller_slots:controllers};
 if(ssx3_native_ui_engine_update(s->ui_engine,&input,&error)!=SSX3_NATIVE_UI_UPDATE_OK)return error?error:EIO;
 if(!ssx3_ui_engine_draw(s->ui_engine,s->process->renderer,banks,&render->view))return s->ui_engine->native_error?s->ui_engine->native_error:EIO;
 ssx3_native_renderer_frame(s->process->renderer,banks);
 return ssx3_renderer_has_error(s->process->renderer)?s->process->renderer->native_error?s->process->renderer->native_error:EIO:0;
}
/* Catalog and priority are the real decoded outer-owner inputs. The fixture
 * owns an actual map-texture owner and publishes its borrowed process link
 * only while Event contexts can reach it. */
int ssx3_test_fe_event_select(struct ssx3_native_first_state *s,struct ssx3_ui_context **setup,
 struct ssx3_command_banks *banks,struct ssx3_renderer_process *render,
 const struct ssx3_map_texture_catalog *catalog)
{
 if(!s||!s->process||!s->process->process_context||!setup||!*setup||!banks||!render||!catalog||
    s->process->process_context->map_textures||s->event_select_context)return EINVAL;
 const char *stage="map owner open";
 struct ssx3_map_textures *maps=NULL;int error=ssx3_map_textures_open(&maps,s->process->files,
  s->process->renderer,catalog,s->process->file_priority);
 if(error){if(maps){s->process->process_context->map_textures=maps;
   int e=ssx3_map_textures_close(&s->process->process_context->map_textures);
   if(e){fprintf(stderr,"Event fixture retained partial map owner: %d\n",e);_Exit(1);}}return error;}
 s->process->process_context->map_textures=maps;
 if((error=ssx3_test_fe_wait_active(s,*setup)))goto done;
 if(!action_named(*setup,"Option_Continue",&error))goto done;
 struct ssx3_ui_context *event=ssx3_fe_event_select_context(s->event_select_context);
 if(!event||!event->registered||event->identity!=19){error=EIO;goto done;}
 stage="single-player Event activation";
 *setup=NULL;if((error=ssx3_test_fe_wait_active(s,event)))goto done;
 struct ssx3_game_mode_process *mode=&s->process->process_context->game_mode;
 if(mode->map_stage!=0){error=EIO;goto done;}
 struct ssx3_ui_menu *m=menu(event,"SP_PeakList");if(!m){error=EINVAL;goto done;}
 stage="single-player peak/group choice";
 if(!action_named(event,"Peak1",&error))goto done;
 if(mode->map_stage!=1){error=EIO;goto done;}
 m=menu(event,"SPG_Peak1Goals");if(!m){error=EINVAL;goto done;}
 if(!ssx3_ui_menu_select_index(m,0,&error)||!ssx3_ui_menu_action(m,0,&error))goto done;
 if(mode->map_stage!=2){error=EIO;goto done;}
 stage="map image file and GPU publication";
 {struct ssx3_ui_object *picture=ssx3_ui_graph_find(&event->first_screen->graph,ssx3_ui_name_id("MapPic"));
  if(!picture||!picture->definition||picture->definition->node_kind!=1){error=EINVAL;goto done;}
  struct timespec delay={0,1000000};unsigned i;
  for(i=0;i<5000;i++){if((error=frame(s,maps,banks,render)))goto done;
   if((picture->flags&0x40u)&&((struct ssx3_ui_sprite *)picture)->fallback_texture_selector>=0)break;
   if(nanosleep(&delay,NULL)){error=errno;goto done;}}
  if(i==5000){error=ETIMEDOUT;goto done;}
  for(i=0;i<2;i++)if((error=frame(s,maps,banks,render)))goto done;
 }
 m=menu(event,"Peak1RaceLocations");if(!m){error=EINVAL;goto done;}
 for(unsigned i=0;i<4&&!s->rule_select_context;i++){
  if(!ssx3_ui_menu_select_index(m,(uint8_t)i,&error)||!ssx3_ui_menu_action(m,0,&error))goto done;
 }
 stage="actual Rule owner and selector dependencies";
 struct ssx3_ui_context *rules=ssx3_fe_rule_select_context(s->rule_select_context);
 if(!rules||rules->identity!=20){error=EIO;goto done;}
 if((error=ssx3_test_fe_wait_active(s,rules)))goto done;
 /* Real selector callbacks change the same process owner restored by save I/O.
  * The authenticated compatibility table makes NoBoost disable UnlimBoost. */
 struct ssx3_ui_object *head=ssx3_ui_graph_find(&rules->first_screen->graph,ssx3_ui_name_id("2b"));
 struct ssx3_ui_object *no_boost=ssx3_ui_graph_find(&rules->first_screen->graph,ssx3_ui_name_id("5b"));
 struct ssx3_ui_object *unlimited=ssx3_ui_graph_find(&rules->first_screen->graph,ssx3_ui_name_id("4b"));
 if(!head||!no_boost||!unlimited||!head->definition||head->definition->node_kind!=2||
    !no_boost->definition||no_boost->definition->node_kind!=2||!unlimited->definition||unlimited->definition->node_kind!=2){error=EINVAL;goto done;}
 if(!ssx3_ui_selector_choose((void *)head,1,&error)||s->process->frontend_rules.value!=5){if(!error)error=EIO;goto done;}
 if(!ssx3_ui_selector_choose((void *)no_boost,1,&error)||!(s->process->frontend_rules.flags&8u)||!(unlimited->flags&0x20u)){if(!error)error=EIO;goto done;}
 if(!ssx3_ui_selector_choose((void *)no_boost,0,&error)||(s->process->frontend_rules.flags&8u)||(unlimited->flags&0x20u)){if(!error)error=EIO;goto done;}
 for(unsigned i=0;i<2;i++)if((error=frame(s,maps,banks,render)))goto done;
 m=menu(rules,"Menu");if(!m){error=EINVAL;goto done;}
 if(!ssx3_ui_menu_action(m,1,&error))goto done;
 {struct ssx3_frontend_rules zero={0};if(memcmp(&s->process->frontend_rules,&zero,sizeof zero)){error=EIO;goto done;}}

 stage="Rule Back and retained Event reentry";
 event=ssx3_fe_event_select_context(s->event_select_context);
 if(!event||!event->registered){error=EIO;goto done;}
 if((error=ssx3_test_fe_wait_active(s,event)))goto done;
 if(mode->map_stage!=2||!mode->map_retained){error=EIO;goto done;}
 m=menu(event,"Peak1RaceLocations");if(!m){error=EINVAL;goto done;}if(!ssx3_ui_menu_action(m,1,&error))goto done;
 m=menu(event,"SPG_Peak1Goals");if(!m){error=EINVAL;goto done;}if(!ssx3_ui_menu_action(m,1,&error))goto done;
 m=menu(event,"SP_PeakList");if(!m){error=EINVAL;goto done;}if(!ssx3_ui_menu_action(m,1,&error))goto done;
 *setup=ssx3_fe_character_setup_context(s->character_setup);
 if(!*setup||!(*setup)->registered){error=EIO;goto done;}
 if((error=ssx3_test_fe_wait_active(s,*setup)))goto done;
 /* Exercise the actual session2 second-player selection and Event→Bragging
  * caller graph. Existing live Source controls supply the input wrappers. */
 stage="real session2 second-character confirm and Setup";
 if(!ssx3_game_services_mode_session(s->process->services,2,&error))goto done;
 if(!action_named(*setup,"Option_Continue",&error))goto done;
 struct ssx3_ui_context *second=ssx3_fe_character_select_context(s->character_select);
 if(!second||second->equipment_category!=1){error=EIO;goto done;}
 *setup=NULL;if((error=ssx3_test_fe_wait_active(s,second)))goto done;
 m=menu(second,"Menu");
 if(!m||!m->selected||m->selected->command>=10||!m->selected->definition){error=EINVAL;goto done;}
 if(!ssx3_fe_character_select_confirm(s->character_select,m->selected->command,1,&error))goto done;
 /* The typed confirm above supplies its real controller argument. Execute
  * the caller's remaining authored action/sound, rather than fabricating a
  * current-controller receipt or a completed screen transition. */
 uint16_t confirm_action=m->selected->definition->action_numbers[2];
 if(confirm_action==UINT16_MAX){error=ENODATA;goto done;}
 if(ssx3_ui_event_enqueue(&second->first_screen->events,confirm_action,1)!=SSX3_UI_ACTION_OK){error=ENOMEM;goto done;}
 struct ssx3_ui_sound *sound=s->ui_engine->sound;
 if(sound&&(!sound->play||!sound->play(sound,m->selected->navigation_action[1],&error))){if(!error)error=EIO;goto done;}
 stage="actual second-player Setup activation";
 *setup=ssx3_fe_character_setup_context(s->character_setup);
 if(!*setup||(*setup)->equipment_category!=1){error=EIO;goto done;}
 if((error=ssx3_test_fe_wait_active(s,*setup)))goto done;
 if(!action_named(*setup,"Option_Continue",&error))goto done;
 stage="two-player Event and Bragging factory";
 event=ssx3_fe_event_select_context(s->event_select_context);*setup=NULL;
 if(!event){error=EIO;goto done;}if((error=ssx3_test_fe_wait_active(s,event)))goto done;
 if(!action_named(event,"Peak1",&error)||!action_named(event,"Peak1RaceGoal",&error))goto done;
 for(unsigned i=0;i<2;i++)if((error=frame(s,maps,banks,render)))goto done;
 m=menu(event,"Peak1RaceLocations");if(!m){error=EINVAL;goto done;}
 for(unsigned i=0;i<4&&!s->bragging_context;i++){
  if(!ssx3_ui_menu_select_index(m,(uint8_t)i,&error)||!ssx3_ui_menu_action(m,0,&error))goto done;
 }
 struct ssx3_ui_context *brag=ssx3_fe_bragging_context(s->bragging_context);
 if(!brag){error=EIO;goto done;}
 stage="Bragging selectors/ready/GPU/Back";
 if((error=ssx3_test_fe_bragging(s,brag,banks,render)))goto done;
 event=ssx3_fe_event_select_context(s->event_select_context);
 if(!event){error=EIO;goto done;}if((error=ssx3_test_fe_wait_active(s,event)))goto done;
 stage="two-player Event/Setup/selection return";
 const char *back_menus[]={"Peak1RaceLocations","SPG_Peak1Goals","SP_PeakList"};
 for(unsigned i=0;i<3;i++){m=menu(event,back_menus[i]);if(!m){error=EINVAL;goto done;}
  if(!ssx3_ui_menu_action(m,1,&error))goto done;}
 *setup=ssx3_fe_character_setup_context(s->character_setup);
 if(!*setup||(*setup)->equipment_category!=1){error=EIO;goto done;}
 if((error=ssx3_test_fe_wait_active(s,*setup)))goto done;
 m=menu(*setup,"Menu");if(!m){error=EINVAL;goto done;}
 if(!ssx3_ui_menu_action(m,1,&error))goto done;
 second=ssx3_fe_character_select_context(s->character_select);*setup=NULL;
 if(!second){error=EIO;goto done;}if((error=ssx3_test_fe_wait_active(s,second)))goto done;
 m=menu(second,"Menu");if(!m){error=EINVAL;goto done;}
 if(!ssx3_ui_menu_action(m,1,&error))goto done;
 *setup=ssx3_fe_character_setup_context(s->character_setup);
 if(!*setup||(*setup)->equipment_category!=0){error=EIO;goto done;}
 if((error=ssx3_test_fe_wait_active(s,*setup)))goto done;
 if(!ssx3_game_services_mode_session(s->process->services,1,&error))goto done;
 stage="actual map retirement";
 for(unsigned i=0;i<20;i++){if((error=frame(s,maps,banks,render)))goto done;}
done:
 if(error){
  fprintf(stderr,"Event fixture stage=%s error=%d engine=%d\n",stage,error,s->ui_engine->native_error);
  *setup=NULL;
  /* Retire real primary owners in list order. A parent may still own an
   * unregistered successor; do not free that child ahead of its parent. */
  if(!ssx3_native_first_state_title_context_release(s)){fprintf(stderr,"Event fixture retained primary owners\n");_Exit(1);}
 }
 /* A failed live context retains the borrow; its actual outer owner must
  * retire it before this local owner can be closed. */
 if(s->event_select_context){struct ssx3_ui_context *live=ssx3_fe_event_select_context(s->event_select_context);
  if(!ssx3_native_first_state_destroy_context(s,live)){fprintf(stderr,"Event fixture retained live context\n");_Exit(1);}}
 if(error){int reset_error=ssx3_map_textures_reset(maps);
  if(reset_error){fprintf(stderr,"Event fixture retained map resources: %d\n",reset_error);_Exit(1);}}
 {int close_error=ssx3_map_textures_close(&s->process->process_context->map_textures);
  if(close_error){fprintf(stderr,"Event fixture retained map owner: %d\n",close_error);_Exit(1);}}
 if(!error)fprintf(stderr,"EVENT_RULE_PASS actual_Setup_map_peak_group_location_image_GPU_Rule_selector_dependencies_shared_save_owner_Back_reentry_retirement\n");
 return error;
}
