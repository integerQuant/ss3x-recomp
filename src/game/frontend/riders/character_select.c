#include "frontend/animation/owner.h"
#include "frontend/riders/character_select.h"
#include "frontend/startup/owner.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/context.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/delegate.h"
#include "services/process/process_callbacks.h"
#include "services/process/game_process_context.h"
#include "services/game/game_services.h"
#include "frontend/menus/profile_context.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "frontend/riders/character_camera.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/text.h"
#include "frontend/riders/character_process.h"
#include "player/animation/runtime.h"
#include "player/animation/pose_math.h"
#include "services/numeric/renderer_numeric.h"
#include "frontend/ui/progress.h"
#include "frontend/ui/input.h"
#include "frontend/menus/context_factory.h"
#include "frontend/menus/help.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/preferences.h"
#include "services/game/game_action_owner.h"
#include "input/controller.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct ssx3_fe_character_select {
 struct ssx3_fe_ui_context context;
 struct ssx3_ui_context_owner allocation_owner;
 struct ssx3_fe_character_select **owner_slot;
 struct ssx3_native_first_state *frontend;
 struct ssx3_ui_screen *screen;
 uint8_t player,initial_selection,model_ready;
 int32_t variant;
 float rotation,zoom,pitch;
 unsigned activate_phase;
 int activate_error;
};
int ssx3_fe_character_rotate_quaternion(float value[4],const float axis[3],float angle)
{
 float sine,cosine,half=ssx3_native_original_mul_f32(angle,0.5f),rotation[4],result[4];
 if(!ssx3_native_original_sincos_f32(half,&cosine,&sine))return 0;
 for(unsigned i=0;i<3;i++)rotation[i]=ssx3_native_original_mul_f32(axis[i],sine);
 rotation[3]=cosine;
 ssx3_animation_quaternion_product(result,value,rotation);memcpy(value,result,sizeof result);
 return 1;
}
/* 20D750 clears each real animation list, retaining its owner and scene. */
/* 88B40 is inactive until the actual actor scene and the screen both admit it. */
int ssx3_fe_character_select_update_pose(struct ssx3_fe_character_select *owner,int *error)
{
 struct ssx3_native_first_state *frontend=owner->frontend;
 struct ssx3_native_first_state_process *process=frontend->process;
 struct ssx3_menu_actor *actor=&frontend->actors[owner->player];
 if(actor->asset_group<0||actor->asset_group>=10||!actor->state_flags[1]||
    !actor->state_flags[0]||!owner->model_ready)return 1;
 struct ssx3_renderer *renderer=process->renderer;
 if(!renderer||!renderer->owner||!renderer->owner->world){*error=EINVAL;return 0;}
 struct ssx3_render_world *world=renderer->owner->world;
 float transform[8]={136.0f,-250.0f,-82.0f,1.0f,0.0f,0.0f,0.0f,1.0f};
 static const float x_axis[3]={1.0f,0.0f,0.0f},y_axis[3]={0.0f,1.0f,0.0f},z_axis[3]={0.0f,0.0f,1.0f};
 float angle=ssx3_native_original_add_mul_f32(100.0f,owner->pitch,0x1.1df46ap-6f);
 if(!ssx3_fe_character_rotate_quaternion(transform+4,x_axis,0.0f)||!ssx3_fe_character_rotate_quaternion(transform+4,y_axis,0.0f)||
    !ssx3_fe_character_rotate_quaternion(transform+4,z_axis,angle)){*error=ERANGE;return 0;}
 memcpy(actor->current_transform,transform,sizeof transform);
 if(!ssx3_menu_actor_update_pose(actor,renderer)){*error=EIO;return 0;}
 if(owner->initial_selection){
  if(actor->animation){
   struct ssx3_animation_runtime *runtime=process->animation;
   if(!runtime||!runtime->selection||!runtime->mapping){*error=EINVAL;return 0;}
   ssx3_menu_animation_owner_reset(actor->animation,world->identity_transform);
   if(ssx3_menu_animation_select(&runtime->selection->catalog,0x1b2u,actor->animation_mask,
       &world->random,&actor->selected_animation)!=SSX3_MENU_ANIMATION_SELECTED){*error=EIO;return 0;}
   if(actor->selected_animation!=0x207u){uint32_t result;
    if(!ssx3_animation_process_apply(runtime->mapping,actor->animation,0x1b2u,
       actor->selected_animation,0,-1.0f,world->identity_transform,&result)){*error=EIO;return 0;}
   }
  }
  actor->transform_override=0;owner->initial_selection=0;
 }
 memcpy(actor->target_transform,transform,sizeof transform);
 actor->target_transform[0]=0.0f;actor->target_transform[1]=10000.0f;
 actor->target_transform[2]=0.0f;actor->target_transform[3]=1.0f;
 if(!ssx3_menu_actor_update_pose(actor,renderer)){*error=EIO;return 0;}
 ssx3_menu_actor_request_active(actor,1);return 1;
}
/* 88780 runs after each actual screen node is loaded. */
static int character_configure_node(struct ssx3_ui_context *base,struct ssx3_ui_object *object,int *error)
{
 struct ssx3_fe_character_select *owner=(struct ssx3_fe_character_select *)base;
 struct ssx3_native_first_state_process *process=owner->frontend->process;
 if(object->identifier==ssx3_ui_name_id("names menu")){
  object->flags=(object->flags&~UINT32_C(1))|UINT32_C(0x80);return 1;
 }
 if(!ssx3_game_services_ensure(process->services,error))return 0;
 int multiplayer=process->process_context->game_mode.selection.session==2;
 if(object->identifier==ssx3_ui_name_id("titlesel_character")){
  if(multiplayer)object->flags&=~UINT32_C(0x40);
  return 1;
 }
 if(object->identifier==ssx3_ui_name_id("titlesel_character_multi")){
  if(!multiplayer){object->flags&=~UINT32_C(0x40);return 1;}
  if(!object->definition||object->definition->node_kind!=7){*error=EINVAL;return 0;}
  ((struct ssx3_ui_text *)object)->text_key=ssx3_ui_name_id(owner->player?
   "kT_TITLEPlayer2SelectCharacter":"kT_TITLEPlayer1SelectCharacter");
  object->flags&=~UINT32_C(4);return 1;
 }
 static const int8_t ordering[10]={4,0,8,5,9,6,7,3,2,1};
 for(unsigned i=0;i<10;i++){
  char name[2]={(char)('0'+i),0};
  if(object->identifier!=ssx3_ui_name_id(name))continue;
  if(!object->definition||object->definition->node_kind!=7){*error=EINVAL;return 0;}
  struct ssx3_character_process *characters=NULL;
  if(!ssx3_game_services_characters(process->services,&characters,error))return 0;
  const char *text=ssx3_character_name(characters,ordering[i],0);
  if(!text||!process->text_globals){*error=EINVAL;return 0;}
  size_t length=strlen(text);struct ssx3_ui_text *label=(struct ssx3_ui_text *)object;
  label->text_key=0;object->flags|=4u;label->text_flags&=(uint8_t)~8u;
  if(length<511){
   uint16_t wide[512];for(size_t n=0;n<=length;n++){
    int8_t byte;memcpy(&byte,text+n,1);wide[n]=(uint16_t)(int16_t)byte;
   }
   if(!ssx3_ui_text_set_wide(label,wide,length,&process->text_globals->separator,error))return 0;
  }
  object->command=i;object->flags&=~UINT32_C(0x40);return 1;
 }
 return 1;
}
static int character_set_text(struct ssx3_fe_character_select *owner,struct ssx3_ui_object *object,
 const char *source,int *error)
{
 if(!object||!object->definition||object->definition->node_kind!=7||!owner->frontend->process->text_globals){*error=EINVAL;return 0;}
 size_t length=strlen(source);struct ssx3_ui_text *text=(struct ssx3_ui_text *)object;
 text->text_key=0;object->flags|=4u;text->text_flags&=(uint8_t)~8u;
 if(length>=511)return 1;
 uint16_t wide[512];for(size_t i=0;i<=length;i++){
  int8_t byte;memcpy(&byte,source+i,1);wide[i]=(uint16_t)(int16_t)byte;
 }
 return ssx3_ui_text_set_wide(text,wide,length,&owner->frontend->process->text_globals->separator,error);
}
/* 888A0 reads the live 3393A0 values, updates the actual seven bars and
 * labels, then requests the selected model on the same actor. */
static int character_display_stats(struct ssx3_fe_character_select *owner,int32_t character,int *error)
{
 struct ssx3_native_first_state_process *process=owner->frontend->process;
 if(!owner->screen||character<0||character>=10){*error=EINVAL;return 0;}
 int32_t values[7];
 if(!ssx3_game_services_current_values(process->services,owner->player,(unsigned)character,values,error))return 0;
 int sum=0;
 for(unsigned i=0;i<7;i++){
  char number_name[9]="NumAttr0",bar_name[4]="0pb",buffer[48];
  number_name[7]=(char)('0'+i);bar_name[0]=(char)('0'+i);
  struct ssx3_ui_object *number=ssx3_ui_graph_find(&owner->screen->graph,ssx3_ui_name_id(number_name));
  struct ssx3_ui_object *bar=ssx3_ui_graph_find(&owner->screen->graph,ssx3_ui_name_id(bar_name));
  if(!number||!bar)continue;
  if(!bar->definition||bar->definition->node_kind!=9){*error=EINVAL;return 0;}
  float value=ssx3_native_original_div_f32(ssx3_native_original_i32_f32(values[i]),5.0f);
  if(snprintf(buffer,sizeof buffer,"%.1f",(double)value)<0){*error=EIO;return 0;}
  sum+=values[i];number->flags|=0x40u;
  if(!character_set_text(owner,number,buffer,error))return 0;
  struct ssx3_ui_progress *progress=(struct ssx3_ui_progress *)bar;
  progress->extent_divisor=55;ssx3_ui_progress_set_value(progress,values[i]<0?0:values[i]);
 }
 sum-=sum%5;
 struct ssx3_ui_object *overall=ssx3_ui_graph_find(&owner->screen->graph,ssx3_ui_name_id("NumAttrOver"));
 struct ssx3_ui_object *bar=ssx3_ui_graph_find(&owner->screen->graph,ssx3_ui_name_id("overall"));
 if(!overall||!bar||!bar->definition||bar->definition->node_kind!=9){*error=EINVAL;return 0;}
 float converted=ssx3_native_original_i32_f32(sum);
 double value=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(converted),35.0f);
 char buffer[48];if(snprintf(buffer,sizeof buffer,"%.1f",value)<0){*error=EIO;return 0;}
 if(!character_set_text(owner,overall,buffer,error))return 0;
 struct ssx3_ui_progress *progress=(struct ssx3_ui_progress *)bar;
 progress->extent_divisor=55;ssx3_ui_progress_set_value(progress,sum/7);
 if(!process->renderer){*error=EINVAL;return 0;}
 ssx3_menu_actor_request_model(&owner->frontend->actors[owner->player],character,0,process->renderer->source_frame_number);
 return 1;
}
static int character_transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{
 struct ssx3_fe_character_select *owner=(struct ssx3_fe_character_select *)base;
 if(requested){int32_t character;
  if(!ssx3_game_services_current_character(owner->frontend->process->services,owner->player,&character,error)||
     !character_display_stats(owner,character,error))return 0;
 }
 *complete=0;return 1;
}
/* 88640 uses the real mapped analog actions in virtual-call order. */
static int character_pre_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base,
 int *consumed,int *error)
{
 struct ssx3_fe_character_select *owner=(struct ssx3_fe_character_select *)base;
 if(!input||!input->selected||!input->selected->actions||!input->selected->controls){*error=EINVAL;return 0;}
 const struct ssx3_native_action_map *actions=input->selected->actions;
 const struct ssx3_native_game_controls *controls=input->selected->controls;
 static const uint8_t ids[3]={0x91,0x90,0x92};
 *consumed=0;
 for(unsigned i=0;i<3;i++){
  int active=0;if(!ssx3_native_action_test(actions,controls,ids[i],&active)){*error=EIO;return 0;}
  if(!active)continue;
  float value;if(!ssx3_native_action_value(actions,controls,ids[i],&value)){*error=EIO;return 0;}
  if(!i){
   float delta=ssx3_native_original_mul_f32(value,3.0f);
   owner->pitch=ssx3_native_original_add_f32(owner->pitch,delta);
   if(owner->pitch>=360.0f){double x=ssx3_native_pc24_load_extended(owner->pitch);
    do{x=ssx3_native_pc24_sub_memory_extended(x,360.0f);}while(x>=360.0);
    owner->pitch=ssx3_native_pc24_store_extended(x);
   }
   if(owner->pitch<0.0f){double x=ssx3_native_pc24_load_extended(owner->pitch);
    do{x=ssx3_native_pc24_add_memory_extended(x,360.0f);}while(x<0.0);
    owner->pitch=ssx3_native_pc24_store_extended(x);
   }
  }else{
   float delta=ssx3_native_original_mul_f32(value,-0x1.99999ap-4f);
   float *target=i==1?&owner->rotation:&owner->zoom;
   float next=ssx3_native_original_add_f32(*target,delta);
   float minimum=i==1?0.0f:-1.0f;
   if(next<minimum)next=minimum;else if(next>1.0f)next=1.0f;
   *target=next;
  }
  *consumed=1;
 }
 return 1;
}
static int character_register_successor(struct ssx3_fe_character_select *owner,struct ssx3_ui_object *object,
 int back,int *registered,int *error)
{
 struct ssx3_ui_context *next=NULL;*registered=0;
 int okay=back?ssx3_fe_delegate_create_back(owner->frontend,&owner->context.base,object->command,&next,error):
  ssx3_fe_delegate_create_next(owner->frontend,&owner->context.base,object->command,&next,error);
 if(!okay)return 0;if(!next)return 1;
 enum ssx3_ui_engine_status status=ssx3_ui_engine_register_primary(owner->context.base.engine,next);
 if(status!=SSX3_UI_ENGINE_OK){*error=owner->context.base.engine->native_error?owner->context.base.engine->native_error:
  status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;}
 *registered=1;return 1;
}
/* 89457: typed owner operation shared by the real input callback and
 * component callers; the controller is an input, never fabricated UI state. */
int ssx3_fe_character_select_open_profile(struct ssx3_fe_character_select *owner,
 int8_t controller,int *error)
{
 if(!error)return 0;*error=0;
 if(!owner||!owner->frontend||!owner->frontend->process||controller<0||controller>=4){*error=EINVAL;return 0;}
 struct ssx3_native_first_state *frontend=owner->frontend;
 struct ssx3_native_first_state_process *process=frontend->process;
 struct ssx3_ui_context *base=&owner->context.base;
 struct ssx3_menu_actor *actor=&frontend->actors[owner->player];
 if(!ssx3_game_services_character_controller(process->services,owner->player,controller,error))return 0;
 uint8_t mask=(uint8_t)(1u<<((uint32_t)controller&31u));
 if(!ssx3_fe_profile_context_construct(&frontend->profile_context,frontend,mask,error))return 0;
 struct ssx3_ui_context *profile=ssx3_fe_profile_context_ui(frontend->profile_context);
 enum ssx3_ui_engine_status status=ssx3_ui_engine_register_primary(base->engine,profile);
 if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:
  status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;}
 if(frontend->fe_delegate){frontend->fe_delegate->return_context_identity=9;frontend->fe_delegate->return_context_identity_set=1;}
 ssx3_menu_actor_request_active(actor,0);owner->model_ready=0;return 1;
}
int ssx3_fe_character_select_confirm(struct ssx3_fe_character_select *owner,
 uint32_t command,int8_t controller,int *error)
{
 if(!error)return 0;*error=0;
 if(!owner||command>=10||controller<0||controller>=4){*error=EINVAL;return 0;}
 static const int8_t order[10]={4,0,8,5,9,6,7,3,2,1};
 struct ssx3_native_first_state *frontend=owner->frontend;
 struct ssx3_native_first_state_process *process=frontend->process;
 struct ssx3_menu_actor *actor=&frontend->actors[owner->player];
 actor->pending_character_audio[1]=1;actor->pending_character_audio[0]=0;
 if(!ssx3_game_services_character_choice(process->services,owner->player,controller,
     order[command],owner->variant,error))return 0;
 uint8_t mask=(uint8_t)(1u<<(unsigned)controller);
 if(!ssx3_fe_ui_delegate_assign_controller(frontend->fe_delegate,owner->player,mask,error))return 0;
 struct ssx3_ui_context *next=NULL;
 if(!ssx3_fe_delegate_create_next(frontend,&owner->context.base,command,&next,error))return 0;
 if(next){enum ssx3_ui_engine_status status=ssx3_ui_engine_register_primary(frontend->ui_engine,next);
  if(status!=SSX3_UI_ENGINE_OK){*error=frontend->ui_engine->native_error?frontend->ui_engine->native_error:
   status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;}}
 ssx3_menu_actor_request_active(actor,0);owner->model_ready=0;return 1;
}
static int character_notice(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,int *error)
{
 if(!object)return 1;
 struct ssx3_fe_character_select *owner=(struct ssx3_fe_character_select *)base;
 struct ssx3_native_first_state *frontend=owner->frontend;
 struct ssx3_native_first_state_process *process=frontend->process;
 struct ssx3_menu_actor *actor=&frontend->actors[owner->player];
 static const int8_t order[10]={4,0,8,5,9,6,7,3,2,1};
 if(code==5){int8_t controller;memcpy(&controller,&base->current_controller,1);
  return ssx3_fe_character_select_confirm(owner,object->command,controller,error);}
 if(code==1){
  if(object->command>=10){*error=EINVAL;return 0;}
  int8_t controller;memcpy(&controller,&base->current_controller,1);
  object->flags|=0x40u;
  if(!character_display_stats(owner,order[object->command],error))return 0;
  return ssx3_game_services_character_choice(process->services,owner->player,controller,
   order[object->command],owner->variant,error);
 }
 if(code==2){object->flags&=~UINT32_C(0x40);return 1;}
 if(code==6){int registered;
  if(!character_register_successor(owner,object,1,&registered,error))return 0;
  if(registered){ssx3_menu_actor_request_active(actor,0);owner->model_ready=0;}
  return 1;
 }
 if(code==7||code==8){
  int8_t controller;memcpy(&controller,&base->current_controller,1);
  if(code==8)return ssx3_fe_character_select_open_profile(owner,controller,error);
  if(!ssx3_game_services_character_controller(process->services,owner->player,controller,error))return 0;
  if(!ssx3_fe_help_construct(&frontend->help_context,frontend,1,error))return 0;
  struct ssx3_ui_context *help=ssx3_fe_help_context(frontend->help_context);
  help->state_flags=(uint16_t)((help->state_flags&0xc1ffu)|0x100u);
  enum ssx3_ui_engine_status status=ssx3_ui_engine_register_ordinary(base->engine,help,0,0);
  if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:
   status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;}
  ssx3_menu_actor_request_active(actor,0);owner->model_ready=0;return 1;
 }
 return 1;
}
static void character_deactivate(struct ssx3_ui_context *base,int argument)
{
 (void)argument;struct ssx3_fe_character_select *owner=(struct ssx3_fe_character_select *)base;
 struct ssx3_ui_object *object=base->first_screen?ssx3_ui_graph_find(&base->first_screen->graph,ssx3_ui_name_id("Menu")):NULL;
 if(object){uint8_t *preference=NULL;
  if(!object->definition||object->definition->node_kind!=3||
     !ssx3_ui_preferences_bind(&owner->frontend->process->menu_preferences,(int8_t)base->identity,&preference)){
   if(!base->engine->native_error)base->engine->native_error=EINVAL;return;
  }
  *preference=((struct ssx3_ui_menu *)object)->selected_index;
 }
}
static int character_close_screens(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_character_select *owner=(struct ssx3_fe_character_select *)base;
 struct ssx3_native_first_state_process *process=owner->frontend->process;
 if(!ssx3_game_services_ensure(process->services,error))return 0;
 if(process->published_frontend&&process->process_context->game_mode.selection.session)
  ssx3_menu_actor_request_active(&process->published_frontend->actors[owner->player],0);
 ssx3_ui_context_close_screens(base);owner->screen=NULL;owner->activate_phase=0;owner->activate_error=0;return 1;
}
static int character_update_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_fe_character_select *owner=(struct ssx3_fe_character_select *)base;
 struct ssx3_native_first_state_process *process=owner->frontend->process;int error=0;
 if(!ssx3_fe_character_select_update_pose(owner,&error))goto failed;
 *process->selected_cursor=-1;
 int32_t controller;
 if(!ssx3_game_services_active_controller(process->services,owner->player,&controller,&error))goto failed;
 if(controller!=-1){
  if(controller<0||controller>=4||!process->actions||!process->actions->controller_slots[controller]){error=ERANGE;goto failed;}
  if(!ssx3_native_controller_has_handle(process->actions->controller_slots[controller]->device))
   *process->selected_cursor=controller;
 }
 return ssx3_native_ui_input_fe_update(input,base);
failed:
 if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;
}
static int character_activate_ui(struct ssx3_ui_context *base,int *error)
{return ssx3_fe_character_select_activate((struct ssx3_fe_character_select *)base,error);}
static int character_poll(struct ssx3_ui_context *base,int *complete,int *error)
{(void)base;(void)error;*complete=0;return 1;}
static int character_handle(struct ssx3_ui_context *base,struct ssx3_ui_screen *screen,uint32_t command)
{(void)base;(void)screen;(void)command;return 0;}
static int character_query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,
 uint32_t argument,uint32_t *answer,int *error)
{(void)base;(void)object;(void)code;(void)argument;(void)error;*answer=0x101;return 1;}
static int character_pair_query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,
 uint32_t code,uint32_t *answer,int *error)
{(void)base;(void)object;(void)code;(void)error;*answer=0x101;return 1;}
/* 891D0 reads the live 51000 selection, not the saved mode snapshot. */
static int character_apply_activation(struct ssx3_ui_context *base,int active,int *error)
{
 (void)active;
 struct ssx3_fe_character_select *owner=(struct ssx3_fe_character_select *)base;
 struct ssx3_native_first_state *frontend=owner->frontend;
 struct ssx3_native_first_state_process *process=frontend->process;
 int32_t character;
 if(!ssx3_game_services_current_character(process->services,owner->player,&character,error))return 0;
 static const int8_t ordering[10]={4,0,8,5,9,6,7,3,2,1};
 for(unsigned index=0;index<10;index++)if(ordering[index]==character){
  struct ssx3_ui_object *menu=owner->screen?ssx3_ui_graph_find(&owner->screen->graph,ssx3_ui_name_id("Menu")):NULL;
  if(menu){
   if(!menu->definition||menu->definition->node_kind!=3){*error=EINVAL;return 0;}
   if(!ssx3_ui_menu_select_index((struct ssx3_ui_menu *)menu,(unsigned char)index,error))return 0;
  }
  break;
 }
 if(!process->renderer){*error=EINVAL;return 0;}
 struct ssx3_menu_actor *actor=&frontend->actors[owner->player];
 ssx3_menu_actor_request_model(actor,ordering[0],0,process->renderer->source_frame_number);
 actor->transform_override=0;
 if(!ssx3_fe_character_select_update_pose(owner,error))return 0;
 return !base->first_screen||ssx3_ui_screen_set_active(base->first_screen,1,error);
}
static int destroy_allocation(struct ssx3_ui_context_owner *allocation,struct ssx3_ui_context *context)
{
 struct ssx3_fe_character_select *owner=(struct ssx3_fe_character_select *)context;
 if(!owner||allocation!=&owner->allocation_owner||context!=&owner->context.base||
    !owner->owner_slot||!owner->frontend||
    context->engine!=owner->frontend->ui_engine)return 0;
 struct ssx3_fe_character_select *retiring=owner;
 int error=0;return ssx3_fe_character_select_close(&retiring,&error);
}
int ssx3_fe_character_select_construct(struct ssx3_fe_character_select **slot,
 struct ssx3_native_first_state *frontend,uint8_t player,int *error)
{
 if(!error)return 0;*error=0;
 if(!slot||!frontend||!frontend->process||!frontend->ui_engine||
    !frontend->process->process_context||!frontend->process->selected_cursor||player>=2){*error=EINVAL;return 0;}
 if(*slot&&!(*slot)->context.base.registered){*error=EBUSY;return 0;}
 if(!ssx3_process_callbacks_is_actor(frontend->process->process_context->callbacks)){*error=EPERM;return 0;}
 struct ssx3_fe_character_select *owner=calloc(1,sizeof *owner);if(!owner){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&owner->context,frontend->ui_engine);
 owner->context.base.ops=NULL;owner->context.base.identity=9;
 owner->context.base.equipment_category=(int8_t)player;

 owner->context.base.allocation_owner=&owner->allocation_owner;owner->context.base.destroy_allocation=destroy_allocation;
 owner->owner_slot=slot;owner->frontend=frontend;owner->player=player;owner->initial_selection=1;
 *frontend->process->selected_cursor=-1;*slot=owner;
 if(!frontend->fe_delegate){*error=EINVAL;return 0;}
 uint8_t allowed=0xff;
 for(unsigned i=0;i<player;i++){uint8_t mask;
  if(!ssx3_fe_ui_delegate_player_controller(frontend->fe_delegate,i,&mask,error))return 0;
  allowed&=(uint8_t)~mask;
 }
 owner->context.base.controller_mask=allowed;
 owner->context.base.ops=ssx3_fe_character_select_operations();return 1;
}
struct ssx3_ui_context *ssx3_fe_character_select_context(struct ssx3_fe_character_select *owner)
{return owner?&owner->context.base:NULL;}
int ssx3_fe_character_select_activate(struct ssx3_fe_character_select *owner,int *error)
{
 if(!error)return 0;*error=0;if(!owner||!owner->frontend||!owner->frontend->process){*error=EINVAL;return 0;}
 struct ssx3_native_first_state *frontend=owner->frontend;
 if(!ssx3_process_callbacks_is_actor(frontend->process->process_context->callbacks)){*error=EPERM;return 0;}
 if(owner->activate_error){*error=owner->activate_error;return 0;}
 if(!owner->activate_phase){
  enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(frontend->ui_engine,&owner->screen,
   &owner->context.base,ssx3_ui_name_id("08sel_char"),frontend->process->ui_object_initial);
  if(status!=SSX3_UI_ENGINE_OK){
   owner->activate_error=frontend->ui_engine->native_error?frontend->ui_engine->native_error:
    status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;*error=owner->activate_error;return 0;}
  owner->activate_phase=1;
 }
 if(owner->activate_phase==1){
  if(ssx3_ui_event_enqueue(&owner->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
  owner->activate_phase=2;
 }
 if(owner->activate_phase==2){
  struct ssx3_renderer *renderer=frontend->process->renderer;
  if(!renderer||!renderer->owner||!renderer->owner->world){*error=EINVAL;return 0;}
  if(!ssx3_fe_character_camera_start(&frontend->camera,renderer->owner->world)){*error=ERANGE;return 0;}
  frontend->camera.projection[0]=0x1.becde6p-2f;
  ssx3_menu_actor_request_active(&frontend->actors[owner->player],0);
  owner->model_ready=1;owner->rotation=0.0f;owner->zoom=-1.0f;owner->pitch=0.0f;
  owner->activate_phase=3;
 }
 return 1;
}
int ssx3_fe_character_select_close(struct ssx3_fe_character_select **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}
 struct ssx3_fe_character_select *owner=*slot;if(!owner)return 1;
 if(!owner->frontend||!owner->frontend->process||
    !ssx3_process_callbacks_is_actor(owner->frontend->process->process_context->callbacks)){*error=EPERM;return 0;}
 if(owner->context.base.registered){*error=EBUSY;return 0;}
 if(owner->activate_phase&&!character_close_screens(&owner->context.base,error))return 0;
 ssx3_ui_context_close(&owner->context.base);
 if(owner->owner_slot&&*owner->owner_slot==owner)*owner->owner_slot=NULL;
 free(owner);*slot=NULL;return 1;
}

static int character_parent_notify(struct ssx3_ui_context *base,struct ssx3_ui_context *child,
 uint32_t event,int *error)
{(void)base;(void)child;(void)event;*error=0;return 1;} /*735E0*/
static const struct ssx3_ui_context_ops character_ops={
 .activate=character_activate_ui,.transition=character_transition,.apply_activation=character_apply_activation,
 .poll_deactivation=character_poll,.deactivate=character_deactivate,.close_screens=character_close_screens,
 .parent_notify=character_parent_notify,.update_input=character_update_input,.handle_command=character_handle,.draw=ssx3_fe_ui_context_draw_screens,
 .menu_query=character_query,.menu_notify=character_notice,.pair_query=character_pair_query,
 .configure_node=character_configure_node,.pre_screen_input=character_pre_input
};
const struct ssx3_ui_context_ops *ssx3_fe_character_select_operations(void){return &character_ops;}
