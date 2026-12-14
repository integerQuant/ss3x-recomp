#include "frontend/riders/character_setup.h"
#include "frontend/riders/setup_pose.h"
#include "frontend/riders/cheat_character.h"
#include "frontend/startup/owner.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/delegate.h"
#include "frontend/menus/context_factory.h"
#include "frontend/riders/character_camera.h"
#include "frontend/menus/help.h"
#include "services/saves/autoload_popup.h"
#include "services/game/game_services.h"
#include "services/process/game_process_context.h"
#include "services/game/game_music.h"
#include "frontend/riders/character_process.h"
#include "services/process/process_callbacks.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/text.h"
#include "frontend/ui/input.h"
#include "frontend/ui/preferences.h"
#include "frontend/ui/controller_overlay.h"
#include "services/game/game_action_owner.h"
#include "input/controller.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

struct ssx3_fe_character_setup {
 struct ssx3_fe_ui_context context;
 struct ssx3_ui_context_owner allocation_owner;
 struct ssx3_fe_character_setup **owner_slot;
 struct ssx3_native_first_state *frontend;
 struct ssx3_ui_screen *screen;
 struct ssx3_autoload_keyboard *keyboard;
 struct ssx3_fe_cheat_character *cheat;
 struct ssx3_fe_setup_pose pose;
 uint8_t player,rider_detail,rider_has_rewards;
 unsigned activate_phase,keyboard_phase;
 int activate_error;
};
static const struct ssx3_ui_context_ops setup_ops;
struct ssx3_ui_context *ssx3_fe_character_setup_context(struct ssx3_fe_character_setup *o)
{return o?&o->context.base:NULL;}
int ssx3_fe_character_setup_update_pose(struct ssx3_fe_character_setup *o,int *error)
{if(!o){if(error)*error=EINVAL;return 0;}return ssx3_fe_setup_update_pose(o->frontend,o->player,&o->pose,error);}
int ssx3_fe_character_setup_close(struct ssx3_fe_character_setup **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}
 struct ssx3_fe_character_setup *o=*slot;if(!o)return 1;
 if(!o->frontend||!o->frontend->process||!o->frontend->process->process_context||
    !ssx3_process_callbacks_is_actor(o->frontend->process->process_context->callbacks)){*error=EPERM;return 0;}
 if(o->context.base.registered){*error=EBUSY;return 0;}
 if(o->keyboard&&!ssx3_ui_keyboard_close(&o->keyboard,error))return 0;
 if(o->cheat&&!ssx3_fe_cheat_character_close(&o->cheat,error))return 0;
 ssx3_ui_context_close(&o->context.base);
 if(o->owner_slot&&*o->owner_slot==o)*o->owner_slot=NULL;free(o);*slot=NULL;return 1;
}
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{
 struct ssx3_fe_character_setup *o=(void *)base;
 if(!o||owner!=&o->allocation_owner)return 0;
 struct ssx3_fe_character_setup *local=o;int error=0;return ssx3_fe_character_setup_close(&local,&error);
}
int ssx3_fe_character_setup_construct(struct ssx3_fe_character_setup **slot,
 struct ssx3_native_first_state *frontend,uint8_t player,int rider_detail,int *error)
{
 if(!error)return 0;*error=0;
 if(!slot||!frontend||!frontend->process||!frontend->ui_engine||!frontend->fe_delegate||
    !frontend->process->process_context||!frontend->process->selected_cursor||player>=2){*error=EINVAL;return 0;}
 if(*slot&&!(*slot)->context.base.registered){*error=EBUSY;return 0;}
 if(!ssx3_process_callbacks_is_actor(frontend->process->process_context->callbacks)){*error=EPERM;return 0;}
 struct ssx3_fe_character_setup *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&o->context,frontend->ui_engine);
 o->owner_slot=slot;o->frontend=frontend;o->player=player;o->rider_detail=!!rider_detail;
 o->context.base.identity=rider_detail?13:12;o->context.base.equipment_category=(int8_t)player;
 o->context.base.allocation_owner=&o->allocation_owner;o->context.base.destroy_allocation=destroy;
 *slot=o;*frontend->process->selected_cursor=-1;
 if(!ssx3_fe_ui_delegate_player_controller(frontend->fe_delegate,player,&o->context.base.controller_mask,error))return 0;
 o->context.base.ops=&setup_ops;return 1;
}
static int set_name(struct ssx3_fe_character_setup *o,struct ssx3_ui_object *node,const char *name,int *error)
{
 if(!node)return 1;
 if(!node->definition||node->definition->node_kind!=7||!o->frontend->process->text_globals||!name){*error=EINVAL;return 0;}
 struct ssx3_ui_text *text=(void *)node;text->text_key=0;
 node->flags|=4u;text->text_flags&=(uint8_t)~8u;
 size_t length=strlen(name);if(length>=511)return 1;
 uint16_t wide[512];for(size_t i=0;i<=length;i++){
  int8_t byte;memcpy(&byte,name+i,1);wide[i]=(uint16_t)(int16_t)byte;
 }
 return ssx3_ui_text_set_wide(text,wide,length,&o->frontend->process->text_globals->separator,error);
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_character_setup *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;
 if(o->activate_error){*error=o->activate_error;return 0;}
 if(!o->activate_phase){
  enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(base->engine,&o->screen,base,
   ssx3_ui_name_id(o->rider_detail?"154rider_details":"09set_char"),p->ui_object_initial);
  if(status!=SSX3_UI_ENGINE_OK){o->activate_error=base->engine->native_error?base->engine->native_error:
    status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;*error=o->activate_error;return 0;}
  o->activate_phase=1;
 }
 if(o->activate_phase==1){if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}o->activate_phase=2;}
 if(o->activate_phase==2){
  struct ssx3_character_process *characters=NULL;int32_t character;
  if(!ssx3_game_services_characters(p->services,&characters,error)||
     !ssx3_game_services_current_character(p->services,o->player,&character,error))return 0;
  if(!set_name(o,ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id("rider name")),
     ssx3_character_name(characters,character,0),error))return 0;
  if(!p->renderer||!p->renderer->owner||!p->renderer->owner->world){*error=EINVAL;return 0;}
  if(!ssx3_fe_character_camera_start(&o->frontend->camera,p->renderer->owner->world)){*error=ERANGE;return 0;}
  {uint32_t bits=UINT32_C(0x3edf66f3);memcpy(&o->frontend->camera.projection[0],&bits,sizeof bits);}
  o->pose=(struct ssx3_fe_setup_pose){.initial_animation=1,.visible=1};o->activate_phase=3;
 }
 if(o->activate_phase==3){
  if(!ssx3_fe_setup_update_pose(o->frontend,o->player,&o->pose,error))return 0;
  o->activate_phase=4;
 }
 if(o->activate_phase==4){int32_t character;
  if(!ssx3_game_services_current_character(p->services,o->player,&character,error)||
     !ssx3_game_services_capture_current_selection(p->services,error))return 0;
  ssx3_menu_actor_request_active(&o->frontend->actors[o->player],0);
  ssx3_menu_actor_request_model(&o->frontend->actors[o->player],character,0,p->renderer->source_frame_number);
  o->activate_phase=5;
 }
 if(o->activate_phase==5){if(!p->audio||!ssx3_native_game_audio_set_mode(p->audio,1,error))return 0;o->activate_phase=6;}
 if(o->activate_phase==6){
  if(o->rider_detail){struct ssx3_character_process *characters=NULL;int32_t character;unsigned count;
   if(!ssx3_game_services_characters(p->services,&characters,error)||
      !ssx3_game_services_current_character(p->services,o->player,&character,error))return 0;
   if(character<0||!ssx3_character_rider_detail_count(characters,o->player,(unsigned)character,&count)){*error=EINVAL;return 0;}
   o->rider_has_rewards=count!=0;
  }else{
   struct ssx3_ui_object *title=ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id("title"));
   if(title&&p->process_context->game_mode.selection.session==2){
    if(!title->definition||title->definition->node_kind!=7){*error=EINVAL;return 0;}
    ((struct ssx3_ui_text *)title)->text_key=ssx3_ui_name_id(o->player?"kT_TITLEPlayer2SetupCharacter":"kT_TITLEPlayer1SetupCharacter");
   }
   static const char *names[]={"Option_Continue","Option_Equip","Option_Rider","Option_Radio","Option_GBA"};
   for(unsigned i=0;i<5;i++){struct ssx3_ui_object *node=ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id(names[i]));
    if(node){if(i==4){node->flags&=~UINT32_C(0x40);node->flags|=UINT32_C(0x20);}
     else {node->flags|=UINT32_C(0x40);node->command=i;}}}
  }
  o->activate_phase=7;
 }
 return 1;
}
static int transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{(void)base;(void)requested;if(!complete||!error)return 0;*complete=0;*error=0;return 1;}
static int apply(struct ssx3_ui_context *base,int active,int *error)
{
 (void)active;struct ssx3_fe_character_setup *o=(void *)base;
 if(o->rider_detail&&base->first_screen){
  static const char *names[]={"Option_1","Option_2","Option_3","Option_4","Option_5"};
  for(unsigned i=0;i<5;i++){struct ssx3_ui_object *node=ssx3_ui_graph_find(&base->first_screen->graph,ssx3_ui_name_id(names[i]));
   if(node){node->flags|=UINT32_C(0x40);node->command=i+5;}}
 }
 struct ssx3_ui_object *menu=base->first_screen?ssx3_ui_graph_find(&base->first_screen->graph,ssx3_ui_name_id("Menu")):NULL;
 if(menu){uint8_t *preference=NULL;
  if(!menu->definition||menu->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,(int8_t)base->identity,&preference)){*error=EINVAL;return 0;}
  if(!ssx3_ui_menu_select_index((struct ssx3_ui_menu *)menu,*preference,error))return 0;
 }
 return !base->first_screen||ssx3_ui_screen_set_active(base->first_screen,1,error);
}
static int poll(struct ssx3_ui_context *base,int *complete,int *error)
{(void)base;if(!complete||!error)return 0;*error=0;*complete=0;return 1;}
static void deactivate(struct ssx3_ui_context *base,int arg)
{
 (void)arg;struct ssx3_fe_character_setup *o=(void *)base;
 struct ssx3_ui_object *menu=base->first_screen?ssx3_ui_graph_find(&base->first_screen->graph,ssx3_ui_name_id("Menu")):NULL;
 if(menu){uint8_t *preference=NULL;
  if(!menu->definition||menu->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,(int8_t)base->identity,&preference)){
   if(!base->engine->native_error)base->engine->native_error=EINVAL;return;}
  *preference=((struct ssx3_ui_menu *)menu)->selected_index;
 }
}
static int close_screens(struct ssx3_ui_context *base,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_fe_character_setup *o=(void *)base;
 if(!ssx3_ui_keyboard_close(&o->keyboard,error)||!ssx3_fe_cheat_character_close(&o->cheat,error))return 0;
 o->keyboard_phase=0;
 ssx3_menu_actor_request_active(&o->frontend->actors[o->player],0);
 o->pose=(struct ssx3_fe_setup_pose){.initial_animation=1};
 ssx3_ui_context_close_screens(base);o->screen=NULL;o->activate_phase=0;o->activate_error=0;return 1;
}
static int parent_notify(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_fe_character_setup *o=(void *)base;
 if(!o->rider_detail)return 1;
 if(!ssx3_game_services_ensure(o->frontend->process->services,error))return 0;
 if(event!=22)return 1;
 if(!child){*error=EINVAL;return 0;}
 if(o->keyboard&&child==ssx3_ui_keyboard_context(o->keyboard)){
  if(ssx3_ui_keyboard_confirmed(o->keyboard)){
   const char *name=ssx3_ui_keyboard_text(o->keyboard);
   if(!name){*error=EINVAL;return 0;}
   if(*name&&!ssx3_game_services_rider_name(o->frontend->process->services,o->player,name,error))return 0;
  }
  o->keyboard_phase=0;o->pose.visible=1;return 1;
 }
 if(child->identity==(int32_t)ssx3_ui_name_id("131cheat_char")){
  int accepted=0;int32_t variant=0;if(!o->cheat||child!=ssx3_fe_cheat_character_context(o->cheat)||!ssx3_fe_cheat_character_result(o->cheat,&accepted,&variant)){*error=EINVAL;return 0;}
  if(accepted&&!ssx3_game_services_character_variant_commit(o->frontend->process->services,o->player,variant,error))return 0;
  o->pose.visible=1;return 1;
 }
 o->pose.visible=1;return 1;
}
static int update_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_fe_character_setup *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;
 int error=0;int32_t controller=-1;*p->selected_cursor=-1;
 if(!ssx3_game_services_active_controller(p->services,o->player,&controller,&error))goto failed;
 if(controller!=-1){if(controller<0||controller>=4||!p->actions||!p->actions->controller_slots[controller]||!p->actions->controller_slots[controller]->device){error=ENODEV;goto failed;}
  if(!ssx3_native_controller_has_handle(p->actions->controller_slots[controller]->device))*p->selected_cursor=controller;}
 if(!ssx3_native_ui_input_fe_update(input,base)){error=base->engine->native_error?base->engine->native_error:EIO;goto failed;}
 if(!ssx3_fe_character_setup_update_pose(o,&error))goto failed;
 return 1;
failed: if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;
}
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{
 struct ssx3_fe_character_setup *o=(void *)base;
 if(o->rider_detail&&!o->rider_has_rewards&&o->screen){
  struct ssx3_ui_object *node=ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id("Option_2"));
  if(node){node->flags|=UINT32_C(0x20);
   if(ssx3_native_original_compare_f32(node->color[0],0.5f)==SSX3_NUM_GREATER)node->color[0]=0.5f;
  }
 }
 ssx3_fe_ui_context_draw_screens(base,renderer,banks);
 int32_t controller=*o->frontend->process->selected_cursor;
 if(controller!=-1){int error=0;if(controller<0||controller>=32||!ssx3_native_ui_controller_overlay_draw(o->frontend,renderer,banks,1u<<(unsigned)controller,&error))
  if(!base->engine->native_error)base->engine->native_error=error?error:EINVAL;}
}
static int query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)base;(void)object;(void)index;if(!answer||!error)return 0;*error=0;*answer=code==9?0x100:0x101;return 1;}
static int pair_query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,uint32_t *answer,int *error)
{(void)base;(void)object;(void)code;if(!answer||!error)return 0;*error=0;*answer=0x101;return 1;}
static int open_rider_name(struct ssx3_fe_character_setup *o,int *error)
{
 if(!o->keyboard_phase){
  if(!ssx3_ui_keyboard_construct(&o->keyboard,o->frontend,&o->context.base,error))return 0;
  o->keyboard_phase=1;
 }
 if(o->keyboard_phase==1){
  if(!ssx3_ui_keyboard_configure_rider_name(o->keyboard,error))return 0;
  o->keyboard_phase=2;
 }
 if(o->keyboard_phase==2){const char *name=NULL;
  if(!ssx3_game_services_profile_name(o->frontend->process->services,o->frontend->process->locale,o->player,&name,error)||
     !ssx3_ui_keyboard_set_text(o->keyboard,name,error))return 0;
  o->keyboard_phase=3;
 }
 if(o->keyboard_phase==3){
  if(!ssx3_ui_keyboard_register(o->keyboard,error))return 0;
  o->keyboard_phase=4;
 }else {*error=EBUSY;return 0;}
 ssx3_menu_actor_request_active(&o->frontend->actors[o->player],0);
 o->pose=(struct ssx3_fe_setup_pose){.initial_animation=1};return 1;
}
static int notice(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;if(!object)return 1;
 struct ssx3_fe_character_setup *o=(void *)base;
 if(o->rider_detail&&code==5&&object->command==8){
  return open_rider_name(o,error);
 }
 if(o->rider_detail&&code==5&&object->command==6){
  struct ssx3_character_process *characters=NULL;int32_t character;unsigned rewards=0;
  if(!ssx3_game_services_characters(o->frontend->process->services,&characters,error)||
     !ssx3_game_services_current_character(o->frontend->process->services,o->player,&character,error))return 0;
  if(character<0||!ssx3_character_rider_detail_count(characters,o->player,(unsigned)character,&rewards)){*error=EINVAL;return 0;}
  if(!rewards){ssx3_menu_actor_request_active(&o->frontend->actors[o->player],0);o->pose=(struct ssx3_fe_setup_pose){.initial_animation=1};return 1;}
  if(!ssx3_fe_cheat_character_construct(&o->cheat,o->frontend,base,o->player,character,error))return 0;
  enum ssx3_ui_engine_status st=ssx3_ui_engine_register_modal(base->engine,ssx3_fe_cheat_character_context(o->cheat));
  if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EINVAL;return 0;}
  ssx3_menu_actor_request_active(&o->frontend->actors[o->player],0);o->pose=(struct ssx3_fe_setup_pose){.initial_animation=1};return 1;
 }
 if(code==5||code==6){struct ssx3_ui_context *next=NULL;
  int okay=code==5?ssx3_fe_delegate_create_next(o->frontend,base,object->command,&next,error):
   ssx3_fe_delegate_create_back(o->frontend,base,object->command,&next,error);
  if(!okay)return 0;if(code==6&&!next)return 1;
  if(next){enum ssx3_ui_engine_status status=ssx3_ui_engine_register_primary(base->engine,next);
   if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EINVAL;return 0;}}
  ssx3_menu_actor_request_active(&o->frontend->actors[o->player],0);o->pose=(struct ssx3_fe_setup_pose){.initial_animation=1};
  return 1;
 }
 if(code==7){
  if(!ssx3_fe_help_construct(&o->frontend->help_context,o->frontend,1,error))return 0;
  struct ssx3_ui_context *help=ssx3_fe_help_context(o->frontend->help_context);
  help->state_flags=(uint16_t)((help->state_flags&0xc1ffu)|0x100u);
  enum ssx3_ui_engine_status status=ssx3_ui_engine_register_ordinary(base->engine,help,0,0);
  if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EINVAL;return 0;}
 }
 return 1;
}
static int command(struct ssx3_ui_context *base,struct ssx3_ui_screen *screen,uint32_t value)
{(void)base;(void)screen;(void)value;return 0;}
static const struct ssx3_ui_context_ops setup_ops={
 .activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,
 .deactivate=deactivate,.close_screens=close_screens,.parent_notify=parent_notify,
 .update_input=update_input,.handle_command=command,.draw=draw,.menu_query=query,
 .menu_notify=notice,.pair_query=pair_query
};
