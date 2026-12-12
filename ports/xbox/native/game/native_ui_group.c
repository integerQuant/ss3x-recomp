#include "native_ui_group.h"
#include "native_ui_context.h"
#include "native_ui_screen.h"
#include "native_renderer_numeric.h"
#include "native_renderer.h"
#include <stdlib.h>
static void draw(struct ssx3_ui_object *object,struct ssx3_renderer *renderer,
 struct ssx3_command_banks *banks,float x,float y)
{
 struct ssx3_ui_group *group=(struct ssx3_ui_group *)object;
 float margin=ssx3_fe_menu_margin(renderer);
 float spread=0.62f*margin;
 if(spread>0.0f&&object->position[0]>=420.0f&&object->position[0]<=435.0f&&object->position[1]==370.0f&&
    (object->identifier==UINT32_C(0x06196af3)||object->identifier==UINT32_C(0x0069acf4)||
     object->identifier==UINT32_C(0x09cbb693)||object->identifier==UINT32_C(0x09cb6f33)))x+=spread;
 for(struct ssx3_ui_object *child=group->first;child;child=child->next){
  if(child->flags&0x40u){
   float child_y=ssx3_native_original_add_f32(y,object->position[1]);
   float child_x=ssx3_native_original_add_f32(x,object->position[0]);
   float sx=child->scale[0],sy=child->scale[1];
   if(margin>0.0f){
    uint32_t id=child->identifier;
    if(object->identifier==UINT32_C(0x0f92bfd3)&&id==UINT32_C(0x0af96be2)&&
       child_x+child->position[0]>=640.0f)continue;
    if(object->identifier==UINT32_C(0x0a7f2263)){
     if(id==UINT32_C(0x01e3c8b4))child->scale[0]*=1.0f+spread/325.0f;
     if(id==UINT32_C(0x06884d63)&&child->position[0]>400.0f)child_x+=spread;
    }
    uint32_t asset=object->screen?object->screen->asset_id:0;
    if(object->identifier==UINT32_C(0x0b626874)&&asset!=UINT32_C(0x0ca31fa2)&&
       asset!=UINT32_C(0x08065fde)&&asset!=UINT32_C(0x0437fec5)){
     if(id==UINT32_C(0x00acd7a5))child->scale[0]*=1.0f+spread/241.0f;
     if(id==UINT32_C(0x0aba3a9f)||id==UINT32_C(0x0cf89245))child_x+=spread;
    }
    if(object->identifier==UINT32_C(0x0e75f658)&&asset==UINT32_C(0x067aafb3)){
     float ratio=margin*0.0021f;
     child_y+=(child_y+child->position[1]-80.0f)*ratio;child->scale[1]*=1.0f+ratio;
    }
    if(object->identifier==UINT32_C(0x05c5de78)&&asset==UINT32_C(0x08065fde)){
     float ratio=margin*0.0015f*309.0f/518.0f;
     child_x+=(child->position[0]-5.0f)*ratio;child->scale[0]*=1.0f+ratio;
    }
   }
   child->node_ops->draw(child,renderer,banks,child_x,child_y);
   if(margin>0.0f){child->scale[0]=sx;child->scale[1]=sy;}
   if(ssx3_renderer_has_error(renderer))return;
  }
 }
}
static void destroy(struct ssx3_ui_object *object)
{
 struct ssx3_ui_group *group=(struct ssx3_ui_group *)object;
 struct ssx3_ui_object *child=group->first;
 while(child){
  struct ssx3_ui_object *next=child->next;
  child->node_ops->destroy(child);free(child);child=next;
 }
 ssx3_ui_object_destroy_base(object);
}
static void update(struct ssx3_ui_object *object,uint32_t frame)
{
 struct ssx3_ui_group *group=(struct ssx3_ui_group *)object;
 for(struct ssx3_ui_object *child=group->first;child;child=child->next)
  ssx3_ui_node_update(child,frame);
 ssx3_ui_object_update(object,frame);
}
static int set_active(struct ssx3_ui_object *object,int active,int *error)
{
 struct ssx3_ui_group *group=(struct ssx3_ui_group *)object;
 for(struct ssx3_ui_object *child=group->first;child;){
  struct ssx3_ui_object *next=child->next;
  if(!ssx3_ui_node_set_active(child,active,error))return 0;
  child=next;
 }
 object->flags=(object->flags&~UINT32_C(0x10))|(active?UINT32_C(0x10):0);return 1;
}
static int input(struct ssx3_ui_object *object,struct ssx3_native_ui_input *owner,int *consumed,int *error)
{
 struct ssx3_ui_group *group=(struct ssx3_ui_group *)object;*consumed=0;
 if(object->flags&0x20u)return 1;
 for(struct ssx3_ui_object *child=group->first;child;){
  struct ssx3_ui_object *next=child->next;
  if(!ssx3_ui_node_input(child,owner,consumed,error))return 0;
  if(*consumed)return 1;child=next;
 }
 return 1;
}
static const struct ssx3_ui_node_ops ops={.draw=draw,.destroy=destroy,.update=update,.set_active=set_active,.input=input};
int ssx3_ui_group_is(const struct ssx3_ui_object *object)
{return object&&object->node_ops==&ops;}
void ssx3_ui_group_construct(struct ssx3_ui_group *group,const float initial[3])
{
 ssx3_ui_object_construct(&group->object,initial);
 group->object.node_ops=&ops;group->first=group->last=NULL;
}
void ssx3_ui_group_append(struct ssx3_ui_group *group,struct ssx3_ui_object *child)
{
 child->parent=&group->object;child->list_group=group;child->list_screen=NULL;child->previous=group->last;child->next=NULL;
 if(group->last)group->last->next=child;else group->first=child;
 group->last=child;
}
void ssx3_ui_group_remove(struct ssx3_ui_group *group,struct ssx3_ui_object *child)
{
 if(child->previous)child->previous->next=child->next;else group->first=child->next;
 if(child->next)child->next->previous=child->previous;else group->last=child->previous;
 child->previous=child->next=NULL;child->list_group=NULL;
}
