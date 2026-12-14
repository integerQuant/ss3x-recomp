#include "frontend/menus/main_menu.h"
#include "rendering/display/fe_video_settings.h"
#include "frontend/startup/owner.h"
#include "frontend/ui/input.h"
#include "frontend/ui/screen.h"
#include "input/controller.h"
#include "services/game/game_music.h"
#include "rendering/renderer/renderer.h"
#include "services/numeric/renderer_numeric.h"
#include "frontend/ui/text.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/preferences.h"
#include "frontend/menus/multi_popup.h"
#include "frontend/menus/help.h"
#include "frontend/menus/context_factory.h"
#include "frontend/ui/context_registration.h"
#include "services/game/game_services.h"
#include "platform/common/menu_input.h"
#include "frontend/ui/render.h"
#include <stddef.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static int destroy_allocation(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *context)
{
 struct ssx3_fe_main_menu *menu=(struct ssx3_fe_main_menu *)((char *)owner - offsetof(struct ssx3_fe_main_menu,allocation_owner));
 if(!menu->frontend||owner!=&menu->allocation_owner||context!=&menu->context.base||
    context->engine!=menu->frontend->ui_engine)return 0;
 struct ssx3_fe_main_menu *local=menu;int error=0;
 return ssx3_fe_main_menu_close(&local,&error);
}
static int add_video_row(struct ssx3_fe_main_menu *owner,int *error)
{
 struct ssx3_ui_object *node=ssx3_ui_graph_find(&owner->screen->graph,ssx3_ui_name_id("Menu"));
 if(!node||!node->definition||node->definition->node_kind!=3){*error=ENODATA;return 0;}
 struct ssx3_ui_menu *menu=(void *)node;struct ssx3_ui_object *last=menu->group.last;
 if(!last||!last->previous||menu->item_count==255||menu->selection_limit==255){*error=EINVAL;return 0;}
 struct ssx3_ui_object *source=ssx3_ui_graph_find(&owner->screen->graph,ssx3_ui_name_id("1conquer"));
 if(!source||!source->definition||source->definition->node_kind!=7){*error=ENODATA;return 0;}
 struct ssx3_ui_text *template=(void *)source;
 struct ssx3_ui_text *t=calloc(1,sizeof *t);if(!t){*error=ENOMEM;return 0;}
 float pos[3];memcpy(pos,last->position,sizeof pos);pos[1]+=last->position[1]-last->previous->position[1];
 ssx3_ui_text_construct(t,owner->screen,pos,template->default_first);ssx3_ui_text_bind_node(t);
 memset(t->object.rotation,0,sizeof t->object.rotation);
 memcpy(t->object.scale,template->object.scale,sizeof t->object.scale);memcpy(t->object.color,template->object.color,sizeof t->object.color);
 memcpy(t->default_second,template->default_second,sizeof t->default_second);t->text_flags=template->text_flags;
 t->object.flags=(t->object.flags&~UINT32_C(0x7ff00))|(template->object.flags&UINT32_C(0x7ff00));
 t->object.flags=(t->object.flags|0x40u)&~0x20u;t->object.navigation_action[0]=last->navigation_action[0];t->object.navigation_action[1]=last->navigation_action[1];
 if(!ssx3_ui_text_set_wide(t,ssx3_fe_video_settings_label(),8,&ssx3_native_process_ui_text.separator,error)){t->object.node_ops->destroy(&t->object);free(t);return 0;}
 struct ssx3_ui_object *description=ssx3_ui_graph_find(&owner->screen->graph,UINT32_C(0x04a4bda3));
 if(!description||!ssx3_ui_text_is(description)){t->object.node_ops->destroy(&t->object);free(t);*error=ENODATA;return 0;}
 struct ssx3_ui_text *reference=(struct ssx3_ui_text *)description,*detail=calloc(1,sizeof *detail);
 if(!detail){t->object.node_ops->destroy(&t->object);free(t);*error=ENOMEM;return 0;}
 const float detail_position[3]={48.0f,160.0f,0.0f};
 ssx3_ui_text_construct(detail,owner->screen,detail_position,reference->default_first);ssx3_ui_text_bind_node(detail);
 detail->object.flags=(detail->object.flags&~UINT32_C(0x7ff00))|(reference->object.flags&UINT32_C(0x7ff00));
 detail->object.flags&=~UINT32_C(0x40);detail->object.scale[0]=detail->object.scale[1]=0.6f;
 memcpy(detail->object.color,reference->object.color,sizeof detail->object.color);memcpy(detail->default_second,reference->default_second,sizeof detail->default_second);detail->text_flags=reference->text_flags;
 if(!ssx3_ui_screen_append_dynamic(owner->screen,&detail->object)){
  if(!*error)*error=EINVAL;detail->object.node_ops->destroy(&detail->object);free(detail);t->object.node_ops->destroy(&t->object);free(t);return 0;}
 owner->video_settings_description=&detail->object;
 ssx3_ui_group_append(&menu->group,&t->object);++menu->item_count;++menu->selection_limit;owner->video_settings_row=&t->object;return 1;
}
int ssx3_fe_main_menu_construct(struct ssx3_fe_main_menu **out,struct ssx3_native_first_state *frontend,int *error)
{
 if(!error)return 0;*error=0;
 if(!out||!frontend||out!=&frontend->main_menu||(*out&&!(*out)->context.base.registered)||!frontend->ui_engine||!frontend->process||!frontend->process->selected_cursor){*error=EINVAL;return 0;}
 struct ssx3_fe_main_menu *menu=calloc(1,sizeof *menu);if(!menu){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&menu->context,frontend->ui_engine);
 /* 9C960: the actual process global is also shared with title/save UI. */
 *frontend->process->selected_cursor=-1;menu->context.base.identity=2;
 menu->frontend=frontend;menu->accepted=0;menu->pending_choice=NULL;
 menu->context.base.allocation_owner=&menu->allocation_owner;menu->context.base.destroy_allocation=destroy_allocation;
 /* Publish the actual concrete operations after allocation admission. */
 menu->context.base.ops=ssx3_fe_main_menu_operations();*out=menu;return 1;
}
/* 75D50/75D70: preserve selection of all four actual controller wrappers,
 * including ending on slot3. The opened device handle is the predicate. */
int ssx3_fe_main_menu_refresh_controllers(struct ssx3_fe_main_menu *menu,int *error)
{
 if(!error)return 0;*error=0;
 struct ssx3_native_ui_input *input=menu&&menu->frontend?menu->frontend->ui_input:NULL;
 if(!input||!input->controllers){*error=EINVAL;return 0;}
 menu->connected_count=0;
 for(uint8_t i=0;i<4;i++){
  input->selected_index=i;input->selected=input->controllers[i];
  if(input->selected&&ssx3_native_controller_has_handle(input->selected->device))++menu->connected_count;
 }
 return 1;
}
/* 9C9E0: real screen/event, shared reset, music mode and handle count in
 * Source order. Construction and native failures retain their actual owners. */
int ssx3_fe_main_menu_activate(struct ssx3_fe_main_menu *menu,int *error)
{
 if(!error)return 0;*error=0;
 if(!menu||!menu->frontend||!menu->frontend->process||!menu->frontend->process->audio){*error=EINVAL;return 0;}
 if(!menu->context.base.ops){*error=ENOTSUP;return 0;}
 if(menu->activate_error){*error=menu->activate_error;return 0;}
 if(!menu->activate_phase){
  enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(menu->frontend->ui_engine,
   &menu->screen,&menu->context.base,ssx3_ui_name_id("07main_men"),menu->frontend->process->ui_object_initial);
  if(status!=SSX3_UI_ENGINE_OK){
   menu->activate_error=menu->frontend->ui_engine->native_error?menu->frontend->ui_engine->native_error:
    status==SSX3_UI_ENGINE_NOMEM?ENOMEM:ENOTSUP;*error=menu->activate_error;return 0;}
  menu->activate_phase=1;
 }
 if(menu->activate_phase==1){
  if(menu->screen&&ssx3_ui_event_enqueue(&menu->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
  ssx3_frontend_rules_clear(&menu->frontend->process->frontend_rules);
  menu->accepted=0;menu->activate_phase=2;
 }
 if(menu->activate_phase==2){
  if(!ssx3_native_game_audio_set_mode(menu->frontend->process->audio,1,error)){
   menu->activate_error=*error?*error:EIO;return 0;}
  menu->secret_count=0;menu->activate_phase=3;
 }
 if(menu->activate_phase==3){
  if(!ssx3_fe_main_menu_refresh_controllers(menu,error))return 0;
  if(menu->frontend->process->video_settings&&!add_video_row(menu,error))return 0;
  menu->activate_phase=4;
 }
 return 1;
}
/* 9CB00 is invoked by the actual post-construction graph callback. */
int ssx3_fe_main_menu_configure_node(struct ssx3_ui_context *context,struct ssx3_ui_object *object,int *error)
{
 if(!error)return 0;*error=0;if(!context||!object){*error=EINVAL;return 0;}
 static const char *const names[]={"1conquer","2quick play","3multi play","4bonus material","5online"};
 static const uint32_t commands[]={11,9,22,5,49};
 for(unsigned i=0;i<5;i++)if(object->identifier==ssx3_ui_name_id(names[i])){
  object->command=commands[i];
  if(i==4){object->flags&=~UINT32_C(0x40);object->flags|=UINT32_C(0x20);}
  break;
 }
 return 1;
}
/* 9CA70/9C460 execute at the actual context draw call, before screens. */
static int prepare_draw(struct ssx3_fe_main_menu *menu,int *error)
{
 if(!menu->screen)return 1;
 if(menu->video_settings_row){
  struct ssx3_ui_object *previous=ssx3_ui_graph_find(&menu->screen->graph,ssx3_ui_name_id("3multi play"));
  struct ssx3_ui_object *last=ssx3_ui_graph_find(&menu->screen->graph,ssx3_ui_name_id("4bonus material"));
  if(!previous||!last){*error=ENODATA;return 0;}
  struct ssx3_ui_object *row=menu->video_settings_row;
  row->position[0]=last->position[0];row->position[1]=ssx3_native_original_add_f32(last->position[1],ssx3_native_original_sub_f32(last->position[1],previous->position[1]));row->position[2]=last->position[2];
  memcpy(row->scale,last->scale,sizeof row->scale);
  struct ssx3_ui_menu *list=(struct ssx3_ui_menu *)ssx3_ui_graph_find(&menu->screen->graph,ssx3_ui_name_id("Menu"));
  int selected=list->selected==row;
  if(menu->video_settings_description){struct ssx3_ui_object *detail=menu->video_settings_description;
   struct ssx3_ui_text *help=(struct ssx3_ui_text *)detail;
   if(selected&&!help->text_buffer){
    int e=ssx3_fe_video_settings_help(help,"Display, graphics and performance (F10)",207.0f);
    if(e&&e!=EAGAIN){*error=e;return 0;}
   }
   detail->flags=(detail->flags&~UINT32_C(0x40))|(selected?UINT32_C(0x40):0);if(selected){detail->color[0]=1.0f;detail->color[1]=detail->color[2]=detail->color[3]=1.0f;}}
  row->color[0]=1.0f;row->color[1]=row->color[2]=row->color[3]=selected?1.0f:0.0f;
  if(selected){
   static const char *const names[]={"1conquer","2quick play","3multi play","4bonus material"};
   for(unsigned i=0;i<4;i++){struct ssx3_ui_object *other=ssx3_ui_graph_find(&menu->screen->graph,ssx3_ui_name_id(names[i]));
    if(other)other->color[1]=other->color[2]=other->color[3]=0.0f;}
   struct ssx3_ui_object *bar=ssx3_ui_graph_find(&menu->screen->graph,UINT32_C(0x6ec));
   if(bar)bar->position[1]=ssx3_native_original_add_f32(ssx3_native_original_add_f32(row->position[1],list->group.object.position[1]),3.0f);
   static const uint32_t descriptions[]={0x04f567fb,0x04d99bc9,0x04a4bda3,0x09b8aac5,0x07bde3c2};
   for(unsigned i=0;i<5;i++){struct ssx3_ui_object *description=ssx3_ui_graph_find(&menu->screen->graph,descriptions[i]);if(description)description->color[0]=0.0f;}
  }
 }
 struct ssx3_ui_object *object=ssx3_ui_graph_find(&menu->screen->graph,ssx3_ui_name_id("3multi play"));
 if(!object)return 1;
 if(menu->connected_count<=1){
  object->flags|=UINT32_C(0x20);
  if(ssx3_native_original_compare_f32(object->color[0],0.5f)==SSX3_NUM_GREATER)object->color[0]=0.5f;
 }else if(((menu->context.base.state_flags>>8)&63u)==5u){
  if(!object->definition||object->definition->node_kind!=7){*error=EINVAL;return 0;}
  ((struct ssx3_ui_text *)object)->text_flags&=(unsigned char)~0x10u;
  object->flags&=~UINT32_C(0x20);object->color[0]=1.0f;
 }
 return 1;
}
static int desktop_drop(struct ssx3_fe_main_menu *menu,int *error)
{
 if(!menu->desktop_armed)return 1;
 if(menu->video_settings_context){menu->desktop_armed=0;return 1;}
 struct ssx3_native_ui_input *input=menu->frontend?menu->frontend->ui_input:NULL;
 if(input&&input->desktop){int e=ssx3_host_menu_input_reset(input->desktop);if(e){*error=e;return 0;}}
 menu->desktop_armed=0;return 1;
}
static int desktop_modal(const struct ssx3_ui_context *base)
{
 if(base->engine->first_primary_context!=base)return 1;
 for(const struct ssx3_ui_context *p=base->next;p;p=p->next)if(p->state_flags&8u)return 1;
 return 0;
}
static int desktop_main(struct ssx3_fe_main_menu *menu,struct ssx3_native_ui_input *input,int *error)
{
 struct ssx3_ui_context *base=&menu->context.base;
 if(!input||!input->desktop)return desktop_drop(menu,error);
 if(menu->video_settings_context){menu->desktop_armed=0;return 1;}
 if(!base->registered||!(base->state_flags&8u)||!(base->state_flags&0x20u)||((base->state_flags>>8)&63u)!=5u||
    !menu->screen||!menu->video_settings_row||desktop_modal(base))return desktop_drop(menu,error);
 struct ssx3_ui_object *object=ssx3_ui_graph_find(&menu->screen->graph,ssx3_ui_name_id("Menu"));
 if(!object||!object->definition||object->definition->node_kind!=3||!(object->flags&0x10u)||(object->flags&0x20u))return desktop_drop(menu,error);
 struct ssx3_ui_menu *list=(struct ssx3_ui_menu *)object;unsigned index=0;struct ssx3_ui_object *child=list->group.first;
 while(child&&child!=menu->video_settings_row){child=child->next;++index;}
 index+=(unsigned)list->window_start;
 if(!child||index>=list->selection_limit||index>255u||(child->flags&0x20u)||!(child->flags&0x40u))return desktop_drop(menu,error);
 struct ssx3_host_menu_input_event event;unsigned available=0;
 int e=ssx3_host_menu_input_read(input->desktop,(uint64_t)(uintptr_t)base,&event,&available);if(e){*error=e;return 0;}
 menu->desktop_armed=1;if(!available)return 1;
 int choose=0,activate=0;
 if(event.kind==SSX3_MENU_SETTINGS){choose=activate=1;}
 else if(event.kind==SSX3_MENU_ACCEPT){activate=list->selected==child;}
 else if(event.kind==SSX3_MENU_POINTER||event.kind==SSX3_MENU_CLICK){
  float bounds[4],x,y,px,py;if(!prepare_draw(menu,error))return 0;
  if(!ssx3_fe_menu_row_bounds(child,index-list->window_start,menu->frontend->process->renderer,bounds))return 1;
  bounds[0]-=12.0f;bounds[2]+=12.0f;bounds[1]-=4.0f;bounds[3]+=4.0f;
  if(ssx3_ui_pointer_map(menu->frontend->process->renderer,&event,event.x,event.y,&x,&y))return 1;
  if(x>=bounds[0]&&x<=bounds[2]&&y>=bounds[1]&&y<=bounds[3]){
   choose=1;if(event.kind==SSX3_MENU_CLICK&&!ssx3_ui_pointer_map(menu->frontend->process->renderer,&event,event.press_x,event.press_y,&px,&py)&&
    px>=bounds[0]&&px<=bounds[2]&&py>=bounds[1]&&py<=bounds[3])activate=1;
  }
 }
 if(choose&&list->selected!=child&&!ssx3_ui_menu_select_index(list,(unsigned char)index,error))return 0;
 if(activate&&list->selected==child&&!ssx3_ui_menu_action(list,0,error)){
  if(*error!=EBUSY||!base->ops||!base->ops->defer_menu_action||!base->ops->defer_menu_action(base,list,child,0,error))return 0;
  *error=0;
 }
 return 1;
}
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{
 struct ssx3_fe_main_menu *menu=(struct ssx3_fe_main_menu *)base;
 if(!base->first_screen)return;
 if(menu->video_settings_context&&menu->video_settings_context->first_screen&&(menu->video_settings_context->state_flags&8u)){menu->desktop_armed=0;return;}
 int error=0;if(!prepare_draw(menu,&error)){
  if(!base->engine->native_error)base->engine->native_error=error?error:EIO;
  ssx3_renderer_native_fail(renderer);return;
 }
 if(desktop_modal(base)&&!desktop_drop(menu,&error)){if(!base->engine->native_error)base->engine->native_error=error?error:EIO;ssx3_renderer_native_fail(renderer);return;}
 ssx3_fe_ui_context_draw_screens(base,renderer,banks);
}
/* 9CBC0 refreshes actual handles after the ordinary FE input effects. */
static int update_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_fe_main_menu *menu=(struct ssx3_fe_main_menu *)base;
 if(!ssx3_native_ui_input_fe_update(input,base))return 0;
 int error=0;
 if(!ssx3_fe_main_menu_refresh_controllers(menu,&error))goto failed;
 struct ssx3_ui_object *object=menu->screen?ssx3_ui_graph_find(&menu->screen->graph,ssx3_ui_name_id("Menu")):NULL;
 if(object){
  if(!object->definition||object->definition->node_kind!=3){error=EINVAL;goto failed;}
  struct ssx3_ui_menu *list=(struct ssx3_ui_menu *)object;
  if(list->selected_index==2&&menu->connected_count<2&&!ssx3_ui_menu_select_index(list,1,&error))goto failed;
 }
 if(!desktop_main(menu,input,&error))goto failed;
 return 1;
failed:
 if(!base->engine->native_error)base->engine->native_error=error?error:EIO;
 return 0;
}
static int apply_activation(struct ssx3_ui_context *base,int active,int *error)
{
 struct ssx3_fe_main_menu *menu=(struct ssx3_fe_main_menu *)base;
 struct ssx3_ui_screen *screen=base->first_screen;
 struct ssx3_ui_object *object=screen?ssx3_ui_graph_find(&screen->graph,ssx3_ui_name_id("Menu")):NULL;
 if(object){
  uint8_t *preference=NULL;
  if(!object->definition||object->definition->node_kind!=3||
     !ssx3_ui_preferences_bind(&menu->frontend->process->menu_preferences,(int8_t)base->identity,&preference)){
   *error=EINVAL;return 0;
  }
  if(!ssx3_ui_menu_select_index((struct ssx3_ui_menu *)object,*preference,error))return 0;
 }
 /* 8C4E0 passes its argument to1A8230, which ignores it and routes
  * the first screen root through the actual1A81C0 active(1) virtual. */
 (void)active;
 if(base->first_screen&&!ssx3_ui_screen_set_active(base->first_screen,1,error))return 0;
 return 1;
}
static void deactivate(struct ssx3_ui_context *base,int argument)
{
 (void)argument;
 struct ssx3_fe_main_menu *menu=(struct ssx3_fe_main_menu *)base;
 int desktop_error=0;if(!desktop_drop(menu,&desktop_error)&&!base->engine->native_error)base->engine->native_error=desktop_error?desktop_error:EIO;
 struct ssx3_ui_screen *screen=base->first_screen;
 struct ssx3_ui_object *object=screen?ssx3_ui_graph_find(&screen->graph,ssx3_ui_name_id("Menu")):NULL;
 if(object){
  uint8_t *preference=NULL;
  if(!object->definition||object->definition->node_kind!=3||
     !ssx3_ui_preferences_bind(&menu->frontend->process->menu_preferences,(int8_t)base->identity,&preference)){
   if(!base->engine->native_error)base->engine->native_error=EINVAL;return;
  }
  *preference=((struct ssx3_ui_menu *)object)->selected_index;
 }
}
/* Actual 76D70/76D80 leaves and MainMenu9CF00 result, no fabricated work. */
static int transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{(void)base;(void)requested;(void)error;*complete=0;return 1;}
static int poll_deactivation(struct ssx3_ui_context *base,int *complete,int *error)
{(void)base;(void)error;*complete=0;return 1;}
static int menu_query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,
 uint32_t code,uint32_t argument,uint32_t *answer,int *error)
{
 (void)object;(void)argument;(void)error;
 struct ssx3_fe_main_menu *menu=(struct ssx3_fe_main_menu *)base;
 *answer=code==6u?(menu->accepted?0x101u:1u):(code==9u?0x100u:0x101u);return 1;
}
static int close_screens(struct ssx3_ui_context *base,int *error)
{
 if(!error)return 0;*error=0;
 struct ssx3_fe_main_menu *menu=(struct ssx3_fe_main_menu *)base;
 if(menu->video_settings_context){*error=EBUSY;return 0;}
 if(!desktop_drop(menu,error))return 0;
 ssx3_ui_context_close_screens(base);menu->screen=NULL;menu->pending_choice=NULL;menu->video_settings_row=NULL;menu->video_settings_description=NULL;
 /* 1AB280 can retain this allocation in phase8, then reactivate it.
  * Its next actual9C9E0 call must recreate screens and repeat activation. */
 menu->activate_phase=0;return 1;
}
static void multiplayer_labels(struct ssx3_fe_main_menu *menu,int visible)
{
 static const char *const names[]={"hl","3 help multi","btext5","xby"};
 if(!menu->screen)return;
 for(unsigned i=0;i<4;i++){
  struct ssx3_ui_object *object=ssx3_ui_graph_find(&menu->screen->graph,ssx3_ui_name_id(names[i]));
  /* Actual base virtual+20/B9D00 on all four concrete asset nodes. */
  if(object)object->flags=(object->flags&~UINT32_C(0x40))|(visible?UINT32_C(0x40):0);
 }
}
static int register_choice(struct ssx3_fe_main_menu *menu,struct ssx3_ui_object *object,int back,int *error)
{
 struct ssx3_ui_context *next=NULL;
 int okay=back?ssx3_fe_delegate_create_back(menu->frontend,&menu->context.base,object->command,&next,error):
  ssx3_fe_delegate_create_next(menu->frontend,&menu->context.base,object->command,&next,error);
 if(!okay)return 0;if(!next)return 1;
 enum ssx3_ui_engine_status status=ssx3_ui_engine_register_primary(menu->context.base.engine,next);
 if(status==SSX3_UI_ENGINE_OK)return 1;
 *error=menu->context.base.engine->native_error?menu->context.base.engine->native_error:
  status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;
}
/* 9CC30: selection changes the real kind0 state, then restores that state
 * to the character owner before the factory or multiplayer-modal branch. */
int ssx3_fe_main_menu_notify(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;if(!base){*error=EINVAL;return 0;}
 if(!object)return 1;
 struct ssx3_fe_main_menu *menu=(struct ssx3_fe_main_menu *)base;
 if(code==5u&&object==menu->video_settings_row){if(!desktop_drop(menu,error))return 0;return ssx3_fe_video_settings_open(menu,error);}
 if(code==5u){
  struct ssx3_game_services_owner *services=menu->frontend->process->services;
  if(!ssx3_game_services_ensure(services,error))return 0;
  uint32_t command=object->command;
  if(command==11u||command==9u||command==22u||command==49u){
   int32_t session=command==11u?0:command==9u?1:2;
   if(!ssx3_game_services_mode_session(services,session,error))return 0;
   menu->accepted=1;
  }else if(command==5u)menu->accepted=1;
  if(!ssx3_game_services_restore_active_selection_snapshot(services,error))return 0;
  if(command==22u&&!menu->accepted){
   int8_t controller;memcpy(&controller,&base->current_controller,sizeof controller);
   menu->selecting_controller=controller;
   uint8_t mask=(uint8_t)(1u<<((uint32_t)menu->selecting_controller&31u));
   if(!ssx3_fe_multi_popup_open(&menu->mode_popup,menu->frontend,base,mask,error))return 0;
   menu->pending_choice=object;multiplayer_labels(menu,0);return 1;
  }
  return register_choice(menu,object,0,error);
 }
 if(code==6u)return register_choice(menu,object,1,error);
 if(code==7u){
  if(!ssx3_fe_help_construct(&menu->frontend->help_context,menu->frontend,1,error))return 0;
  struct ssx3_ui_context *help=ssx3_fe_help_context(menu->frontend->help_context);
  help->state_flags=(uint16_t)((help->state_flags&0xc1ffu)|0x100u);
  enum ssx3_ui_engine_status status=ssx3_ui_engine_register_ordinary(base->engine,help,0,0);
  if(status==SSX3_UI_ENGINE_OK)return 1;
  *error=base->engine->native_error?base->engine->native_error:
   status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;
 }
 if(code==8u){
  menu->secret_count=(uint8_t)(menu->secret_count+1u);int8_t count;
  memcpy(&count,&menu->secret_count,sizeof count);
  if(count>6&&menu->screen){
   static const char *const names[]={"2quick play","3multi play"};
   for(unsigned i=0;i<2;i++){
    struct ssx3_ui_object *node=ssx3_ui_graph_find(&menu->screen->graph,ssx3_ui_name_id(names[i]));
    if(node)node->flags&=~UINT32_C(0x20); /* Actualbasevirtual+1C. */
   }
  }
 }
 return 1;
}
/* 9CF30: child still belongs to the UI retirement actor during notification.
 * Its actual owner slot clears later, after the callback has consumed it. */
int ssx3_fe_main_menu_parent_notify(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{
 if(!error)return 0;*error=0;if(!base){*error=EINVAL;return 0;}
 if(event!=0x16u)return 1;
 struct ssx3_fe_main_menu *menu=(struct ssx3_fe_main_menu *)base;
 if(child==menu->video_settings_context)return 1;
 if(!menu->mode_popup||ssx3_fe_multi_popup_context(menu->mode_popup)!=child){*error=EINVAL;return 0;}
 if(ssx3_fe_multi_popup_selected(menu->mode_popup)){
  if(!menu->pending_choice){*error=EINVAL;return 0;}
  base->current_controller=(uint8_t)menu->selecting_controller;menu->accepted=1;
  struct ssx3_ui_object *choice=menu->pending_choice;
  uint16_t action=choice->definition?choice->definition->action_numbers[2]:UINT16_MAX;
  if(action!=UINT16_MAX&&choice->screen&&
     ssx3_ui_event_enqueue(&choice->screen->events,action,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
  if(!ssx3_fe_main_menu_notify(base,choice,5,error))return 0;
 }
 multiplayer_labels(menu,1);return 1;
}
int ssx3_fe_main_menu_close(struct ssx3_fe_main_menu **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}
 struct ssx3_fe_main_menu *menu=*slot;if(!menu)return 1;
 if(menu->video_settings_context){*error=EBUSY;return 0;}
 if(!desktop_drop(menu,error))return 0;
 if(menu->mode_popup&&!ssx3_fe_multi_popup_close(&menu->mode_popup,error))return 0;
 ssx3_ui_context_close(&menu->context.base);menu->screen=NULL;menu->pending_choice=NULL;
 if(menu->frontend->main_menu==menu)menu->frontend->main_menu=NULL;
 free(menu);*slot=NULL;return 1;
}

static int activate_ui(struct ssx3_ui_context *base,int *error)
{return ssx3_fe_main_menu_activate((struct ssx3_fe_main_menu *)base,error);}
static int handle_ui_command(struct ssx3_ui_context *base,struct ssx3_ui_screen *screen,uint32_t command)
{(void)base;(void)screen;(void)command;return 0;} /*73580*/
static int pair_ui_query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,
 uint32_t code,uint32_t *answer,int *error)
{(void)base;(void)object;(void)code;*error=0;*answer=0x101;return 1;} /*73610*/
static const struct ssx3_ui_context_ops main_menu_ops={
 .activate=activate_ui,.transition=transition,.apply_activation=apply_activation,
 .poll_deactivation=poll_deactivation,.deactivate=deactivate,.close_screens=close_screens,
 .parent_notify=ssx3_fe_main_menu_parent_notify,.update_input=update_input,
 .handle_command=handle_ui_command,.draw=draw,.menu_query=menu_query,
 .menu_notify=ssx3_fe_main_menu_notify,.pair_query=pair_ui_query,
 .configure_node=ssx3_fe_main_menu_configure_node
};
const struct ssx3_ui_context_ops *ssx3_fe_main_menu_operations(void)
{return &main_menu_ops;}
