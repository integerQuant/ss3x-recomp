#include "services/errors/diagnostics.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/context.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/input.h"
#include "frontend/ui/scrollbar.h"
#include "rendering/renderer/renderer.h"
#include <stdlib.h>
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdio.h>
#include "input/input_consumer.h"
void ssx3_ui_menu_construct(struct ssx3_ui_menu *menu,struct ssx3_ui_screen *screen,const float initial[3])
{
 ssx3_ui_group_construct(&menu->group,initial);
 /* 1ABB60 is the menu's own draw method; do not admit generic group ops
  * until that method and the error-propagating activation join are ready. */
 menu->group.object.node_ops=NULL;
 menu->group.object.screen=screen;menu->menu_flags=0;
 menu->selected_index=menu->selection_limit=menu->item_count=menu->window_start=0;
 menu->selected=NULL;menu->scrollbar=NULL;menu->pending_selection=0xff;
}
/* 1AB310 selects the original four control indices. */
void ssx3_ui_menu_set_navigation(struct ssx3_ui_menu *menu,int alternate)
{
 unsigned first=alternate?4u:0u;
 for(unsigned i=0;i<4;i++)menu->navigation[i]=(unsigned char)(first+i);
}
/* 1AB400 runs after the factory has transferred all found children. */
void ssx3_ui_menu_load(struct ssx3_ui_menu *menu,const struct ssx3_ui_node_definition *definition)
{
 ssx3_ui_object_load_mesh_header(&menu->group.object,definition->identifier,definition->source_flags,definition);
 unsigned count=0;
 for(struct ssx3_ui_object *child=menu->group.first;child;child=child->next)++count;
 menu->item_count=menu->selection_limit=(unsigned char)count;
 ssx3_ui_menu_set_navigation(menu,0);
}
/* 1ABBE0. The menu owner establishes selection_limit against its actual
 * child list when loading or changing that list. */
int ssx3_ui_menu_find_available(struct ssx3_ui_menu *menu,unsigned char start,unsigned char *result,int *error)
{
 unsigned index=start==0xffu?0u:start;
 for(;index<menu->selection_limit;index++){
  if(menu->menu_flags&4u){
   struct ssx3_ui_context *context=menu->group.object.screen->context;uint32_t answer;
   if(!context||!context->ops||!context->ops->menu_query){*error=ENOTSUP;return 0;}
   if(!context->ops->menu_query(context,&menu->group.object,1,index,&answer,error))return 0;
   if(answer){*result=(unsigned char)index;return 1;}
  }else {
   struct ssx3_ui_object *child=menu->group.first;
   for(unsigned i=0;i<index&&child;i++)child=child->next;
   if(!child){*error=EINVAL;return 0;}
   if(!(child->flags&0x20u)){*result=(unsigned char)index;return 1;}
  }
 }
 *result=0xff;return 1;
}
/* 1AB430/1AB4C0: candidate and iteration budget are byte-sized game
 * values. Availability queries may reenter, so the live limit and source
 * object flags are reloaded at the same branches as the original. */
int ssx3_ui_menu_step_selection(struct ssx3_ui_menu *menu,int forward,unsigned char *result,int *error)
{
 unsigned char remaining=menu->selection_limit;
 unsigned char candidate=(unsigned char)(menu->selected_index+(forward?1u:255u));
 for(;;){
  int at_end=forward?candidate>=menu->selection_limit:candidate==0xffu;
  if(at_end){
   if(!(menu->group.object.flags&0x80u)){*result=menu->selected_index;return 1;}
   candidate=forward?0u:menu->selection_limit;
   if(!forward)--candidate;
  }else {
   int available;
   if(menu->menu_flags&4u){
    struct ssx3_ui_context *context=menu->group.object.screen->context;uint32_t answer;
    if(!context||!context->ops||!context->ops->menu_query){*error=ENOTSUP;return 0;}
    if(!context->ops->menu_query(context,&menu->group.object,1,candidate,&answer,error))return 0;
    available=answer!=0;
   }else {
    struct ssx3_ui_object *child=menu->group.first;
    for(unsigned i=0;i<candidate&&child;i++)child=child->next;
    if(!child){*error=EINVAL;return 0;}
    available=!(child->flags&0x20u);
   }
   if(available){*result=candidate;return 1;}
   candidate=(unsigned char)(candidate+(forward?1u:255u));
  }
  if(!remaining--){*result=0;return 1;}
 }
}
static int notify(struct ssx3_ui_menu *menu,struct ssx3_ui_object *object,unsigned code,int *error)
{
 struct ssx3_ui_context *context=menu->group.object.screen->context;
 if(!context||!context->ops||!context->ops->menu_notify){*error=ENOTSUP;return 0;}
 if(code==5||code==6)ssx3_diagnostic("menu id=%x item=%x action=%u command=%u",
  menu->group.object.identifier,object?object->identifier:0,code,object?object->command:0);
 int ok=context->ops->menu_notify(context,object,code,error);
 if(!ok&&*error!=EBUSY&&*error!=EAGAIN)ssx3_diagnostic("menu action=%u error=%d",code,*error);
 return ok;
}
static int enqueue_object_action(struct ssx3_ui_menu *menu,struct ssx3_ui_object *object,
 unsigned slot,int secondary,int *error)
{
 uint16_t number=object->definition?object->definition->action_numbers[slot]:UINT16_MAX;
 if(number==UINT16_MAX||!object->screen)return 1;
 if(ssx3_ui_event_enqueue(&object->screen->events,number,secondary)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
 return 1;
}
/* 1AB550: release the previous live child, publish the new child, and
 * dispatch its notifications and action in source order. */
int ssx3_ui_menu_change_selection(struct ssx3_ui_menu *menu,struct ssx3_ui_object *selected,int secondary,int *error)
{
 menu->pending_selection=0xff;
 if(menu->selected&&(menu->selected->flags&0x10u)){
  if(!enqueue_object_action(menu,menu->selected,1,1,error))return 0;
  if(!ssx3_ui_node_set_active(menu->selected,0,error))return 0;
  if(!notify(menu,menu->selected,2,error))return 0;
 }
 menu->selected=selected;
 if(!notify(menu,selected,1,error))return 0;
 if(!ssx3_ui_node_set_active(menu->selected,1,error))return 0;
 return enqueue_object_action(menu,menu->selected,0,secondary,error);
}
static int query(struct ssx3_ui_menu *menu,unsigned code,unsigned value,int *error)
{
 struct ssx3_ui_context *context=menu->group.object.screen->context;uint32_t ignored;
 if(!context||!context->ops||!context->ops->menu_query){*error=ENOTSUP;return 0;}
 return context->ops->menu_query(context,&menu->group.object,code,value,&ignored,error);
}
/* 1AB620 applies the selection produced by the real input path. The
 * visible child index is retained across context callbacks as in source. */
int ssx3_ui_menu_apply_step(struct ssx3_ui_menu *menu,unsigned char previous,int *changed,int *error)
{
 unsigned char index=menu->selected_index;
 *changed=0;if(index==previous)return 1;
 int offset=(int)index-(int)menu->window_start;
 if(offset<0){
  menu->window_start=index;offset=0;
  if(!query(menu,2,index,error)||!query(menu,4,menu->window_start,error))return 0;
 }else if(offset>=(int)menu->item_count){
  menu->window_start=(unsigned char)(index-menu->item_count+1u);
  offset=(int)menu->item_count-1;
  if(!query(menu,3,menu->window_start,error)||!query(menu,4,menu->window_start,error))return 0;
 }
 struct ssx3_ui_object *child=menu->group.first;
 for(int i=0;i<offset&&child;i++)child=child->next;
 if(offset<0||!child){*error=EINVAL;return 0;}
 if(!ssx3_ui_menu_change_selection(menu,child,menu->menu_flags&1u,error))return 0;
 if(!query(menu,5,menu->window_start,error))return 0;
 *changed=1;return 1;
}
/* 1ABCD0: a dormant menu retains the requested index. An active menu
 * updates its visible window, dispatches notifications, then transfers the
 * actual child owned by that window. */
int ssx3_ui_menu_select_index(struct ssx3_ui_menu *menu,unsigned char index,int *error)
{
 if(!(menu->group.object.flags&0x10u)||!(menu->group.object.screen->context->state_flags&0x20u)){
  menu->pending_selection=index;return 1;
 }
 menu->selected_index=index;
 unsigned end=(unsigned)menu->window_start+(unsigned)menu->item_count;
 if((unsigned)index>=end){
  menu->window_start=(unsigned char)((unsigned)index-menu->item_count+1u);
  if(!query(menu,3,menu->window_start,error))return 0;
  if(!query(menu,4,menu->window_start,error))return 0;
 }else if(index<menu->window_start){
  menu->window_start=index;
  if(!query(menu,2,index,error))return 0;
  if(!query(menu,4,menu->window_start,error))return 0;
 }
 unsigned offset=(unsigned)index-menu->window_start;
 struct ssx3_ui_object *child=menu->group.first;
 while(offset--&&child)child=child->next;
 if(!child){*error=EINVAL;return 0;} /* actual operation admission */
 return ssx3_ui_menu_change_selection(menu,child,1,error);
}
/* 1ABDB0. Real child action allocation and context callback failures retain
 * all earlier state changes for the owning actor to clean up. */
int ssx3_ui_menu_set_active(struct ssx3_ui_menu *menu,int active,int *error)
{
 menu->group.object.flags=(menu->group.object.flags&~UINT32_C(0x10))|(active?UINT32_C(0x10):0);
 if(active){
  if(menu->pending_selection!=0xff)return ssx3_ui_menu_select_index(menu,menu->pending_selection,error);
  if(!menu->selected){
   unsigned char index;
   if(!ssx3_ui_menu_find_available(menu,0,&index,error))return 0;
   if(index==0xff)index=0;
   return ssx3_ui_menu_select_index(menu,index,error);
  }
  if(menu->selected->flags&0x10u)return 1;
  if(!enqueue_object_action(menu,menu->selected,0,1,error))return 0;
  if(!ssx3_ui_node_set_active(menu->selected,1,error))return 0;
  return notify(menu,menu->selected,1,error);
 }
 if(!menu->selected)return 1;
 if(!enqueue_object_action(menu,menu->selected,1,1,error))return 0;
 if(!ssx3_ui_node_set_active(menu->selected,0,error))return 0;
 return notify(menu,menu->selected,2,error);
}
/* The real 1AF980 scrollbar owner and its setup caller remain separate
 * native joins. A non-null owner is never treated as an effect-free value. */
void ssx3_ui_menu_draw(struct ssx3_ui_menu *menu,struct ssx3_renderer *renderer,
 struct ssx3_command_banks *banks,float x,float y)
{
 if(menu->scrollbar){
  int error=0;
  if(!ssx3_ui_scrollbar_update_checked(menu->scrollbar,menu->window_start,menu->item_count,menu->selection_limit,&error)){
   struct ssx3_ui_engine *engine=menu->group.object.screen->context->engine;
   if(!engine->native_error)engine->native_error=error?error:EIO;
   ssx3_renderer_native_fail(renderer);return;
  }
 }
 for(struct ssx3_ui_object *child=menu->group.first;child;child=child->next){
  if(child->flags&0x40u){
   float child_y=ssx3_native_original_add_f32(y,menu->group.object.position[1]);
   float child_x=ssx3_native_original_add_f32(x,menu->group.object.position[0]);
   if(menu->group.object.screen&&menu->group.object.screen->asset_id==0x083df9d4&&
      child->definition&&child->definition->node_kind==7)child_x-=0.26f*ssx3_fe_menu_margin(renderer);
   child->node_ops->draw(child,renderer,banks,child_x,child_y);
  }
 }
}

static struct ssx3_ui_object *visible_selected(struct ssx3_ui_menu *m)
{
 int offset=(int)m->selected_index-(int)m->window_start;
 if(offset<0)return NULL;
 struct ssx3_ui_object *child=m->group.first;
 while(offset--&&child)child=child->next;return child;
}
static int menu_query_value(struct ssx3_ui_menu *m,unsigned code,unsigned value,uint32_t *answer,int *error)
{
 struct ssx3_ui_context *context=m->group.object.screen->context;
 if(!context||!context->ops||!context->ops->menu_query){*error=ENOTSUP;return 0;}
 return context->ops->menu_query(context,&m->group.object,code,value,answer,error);
}
static int menu_play(struct ssx3_ui_menu *m,uint32_t sound,int *error)
{
 struct ssx3_ui_sound *owner=m->group.object.screen->context->engine->sound;
 if(!owner)return 1; /* The authenticated process fallback 82DD0 returns. */
 if(!owner->play){*error=ENOTSUP;return 0;}
 return owner->play(owner,sound,error);
}
/* The selected menu operation after native input admission. The controller
 * caller and component callers share the real notification/query/action/audio
 * sequence; no controller state or UI transition completion is synthesized. */
int ssx3_ui_menu_finish_action(struct ssx3_ui_menu *m,struct ssx3_ui_object *selected,unsigned which,int *error)
{
 if(!m||!error||which>=4||!selected){if(error)*error=EINVAL;return 0;}
 static const uint8_t question[4]={6,7,9,8},slot[4]={2,3,5,4};
 uint32_t answer,sound=0;unsigned index=(unsigned)m->selected_index-(unsigned)m->window_start;
 if(!menu_query_value(m,question[which],index,&answer,error))return 0;
 if((answer&0x100u)&&!enqueue_object_action(m,selected,slot[which],1,error))return 0;
 if(answer&1u)sound=m->selected->navigation_action[1];
 else if(answer&0x10u)sound=m->selected->navigation_action[0];
 return menu_play(m,sound,error);
}
int ssx3_ui_menu_action(struct ssx3_ui_menu *m,unsigned which,int *error)
{
 if(!m||!error||which>=5||!m->selected){if(error)*error=EINVAL;return 0;}
 struct ssx3_ui_object *selected=visible_selected(m);
 if(!selected){*error=EINVAL;return 0;}
 if(which==4){if(!notify(m,selected,4,error))return 0;return menu_play(m,0,error);}
 static const uint8_t notice[4]={5,6,8,7};
 if(!notify(m,selected,notice[which],error))return 0;
 return ssx3_ui_menu_finish_action(m,selected,which,error);
}
/* 1AB700: all action tests are real native action-map evaluations. The
 * source return (consumed) is separate from native failure. */
static int menu_input(struct ssx3_ui_object *object,struct ssx3_native_ui_input *input,int *consumed,int *error)
{
 struct ssx3_ui_menu *m=(struct ssx3_ui_menu *)object;*consumed=0;
 if((object->flags&0x20u)||!m->selected||!(object->flags&0x10u))return 1;
 if((m->selected->flags&8u)&&!(m->selected->flags&0x20u)){
  if(!ssx3_ui_node_input(m->selected,input,consumed,error))return 0;
  if(*consumed)return 1;
 }
 unsigned char previous=m->selected_index;int value=0,first=0,move=0;
 if(!ssx3_native_ui_input_navigation(input,(int8_t)m->navigation[3],&value))goto input_failure;
 if(value&&!(object->flags&1u))move=1;
 if(!move){
  if(!ssx3_native_ui_input_navigation(input,(int8_t)m->navigation[1],&value))goto input_failure;
  if(value&&(object->flags&1u))move=1;
 }
 if(move){
  if(!ssx3_native_ui_input_navigation(input,(int8_t)m->navigation[3],&first))goto input_failure;
  if(!enqueue_object_action(m,object,first&&(object->flags&1u)?9u:7u,1,error))return 0;
  if(!ssx3_ui_menu_step_selection(m,1,&m->selected_index,error))return 0;
 }else {
  if(!ssx3_native_ui_input_navigation(input,(int8_t)m->navigation[2],&value))goto input_failure;
  if(value&&!(object->flags&1u))move=-1;
  if(!move){
   if(!ssx3_native_ui_input_navigation(input,(int8_t)m->navigation[0],&value))goto input_failure;
   if(value&&(object->flags&1u))move=-1;
  }
  if(move){
   if(!ssx3_native_ui_input_navigation(input,(int8_t)m->navigation[2],&first))goto input_failure;
   if(!enqueue_object_action(m,object,first&&(object->flags&1u)?8u:6u,1,error))return 0;
   if(!ssx3_ui_menu_step_selection(m,0,&m->selected_index,error))return 0;
  }
 }
 uint32_t sound=0;
 if(move){
  if(getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME")){
   static unsigned reports;
   if(reports++<128){const struct ssx3_native_game_controls *c=input->selected?input->selected->controls:NULL;
    const struct ssx3_native_game_control *d=c&&c->count>1?&c->controls[1]:NULL;
    const struct ssx3_native_game_control *s=c&&c->count>19?&c->controls[19]:NULL;
    fprintf(stderr,"HUD47_MENU_MOVE slot=%u previous=%u next=%u limit=%u flags=%u menu_flags=%u down=%g/%u/%u/%d/%d stick=%g/%u/%u/%d/%d\n",(unsigned)input->selected_index,(unsigned)previous,(unsigned)m->selected_index,(unsigned)m->selection_limit,(unsigned)object->flags,(unsigned)m->menu_flags,d?(double)d->value:0.0,d?(unsigned)d->active:0,d?(unsigned)d->repeat:0,d?d->repeat_delay:0,d?d->change_age:0,s?(double)s->value:0.0,s?(unsigned)s->active:0,s?(unsigned)s->repeat:0,s?s->repeat_delay:0,s?s->change_age:0);
   }
  }
  int changed=0;if(!ssx3_ui_menu_apply_step(m,previous,&changed,error))return 0;
  if(!(m->menu_flags&8u))sound=changed?1u:m->selected->navigation_action[0];
 }else {
  static const uint8_t actions[5]={0x7a,0x7b,0x7d,0x7c,0x71};
  unsigned which;for(which=0;which<5;which++){
   if(!ssx3_native_ui_input_action(input,actions[which],&value))goto input_failure;
   if(value)break;
  }
  if(which==5)return 1;
  if(!ssx3_ui_menu_action(m,which,error)){
   struct ssx3_ui_context *context=object->screen->context;
   if(*error!=EBUSY||!context||!context->ops||!context->ops->defer_menu_action||
      !context->ops->defer_menu_action(context,m,visible_selected(m),which,error))return 0;
   *error=0;
  }
  *consumed=1;return 1;
 }
 if(!menu_play(m,sound,error))return 0;*consumed=1;return 1;
input_failure:
 *error=EIO;return 0;
}
static void menu_node_draw(struct ssx3_ui_object *o,struct ssx3_renderer *r,struct ssx3_command_banks *b,float x,float y)
{ssx3_ui_menu_draw((struct ssx3_ui_menu *)o,r,b,x,y);}
static void menu_node_destroy(struct ssx3_ui_object *o)
{
 struct ssx3_ui_menu *m=(struct ssx3_ui_menu *)o;
 struct ssx3_ui_object *child=m->group.first;
 while(child){struct ssx3_ui_object *next=child->next;child->node_ops->destroy(child);free(child);child=next;}
 ssx3_ui_object_destroy_base(o);
}
static void menu_node_update(struct ssx3_ui_object *o,uint32_t frame)
{
 struct ssx3_ui_menu *m=(struct ssx3_ui_menu *)o;
 for(struct ssx3_ui_object *child=m->group.first;child;child=child->next)ssx3_ui_node_update(child,frame);
 ssx3_ui_object_update(o,frame);
}
static int menu_node_active(struct ssx3_ui_object *o,int active,int *error)
{return ssx3_ui_menu_set_active((struct ssx3_ui_menu *)o,active,error);}
static const struct ssx3_ui_node_ops menu_ops={.draw=menu_node_draw,.destroy=menu_node_destroy,
 .update=menu_node_update,.set_active=menu_node_active,.input=menu_input};
void ssx3_ui_menu_bind_node(struct ssx3_ui_menu *m){m->group.object.node_ops=&menu_ops;}
