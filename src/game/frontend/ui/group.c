#include "frontend/ui/group.h"
#include "frontend/ui/context.h"
#include "frontend/menus/menu_layout.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/text.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/renderer.h"
#include "rendering/startup/graphics_owner.h"
#include "rendering/display/widescreen.h"
#include <stdlib.h>
static float header_rule_start(const struct ssx3_ui_screen *s,float offset)
{
 if(s&&s->asset_id==SSX3_FE_MAP_TEMPLATE){
  const struct ssx3_ui_object *title=ssx3_ui_context_find(s->context,SSX3_FE_MAP_TITLE);
  float bounds[4];
  if(ssx3_ui_screen_heading(title)&&ssx3_ui_text_is(title)&&
     ssx3_ui_text_line_bounds((const struct ssx3_ui_text *)title,bounds))
   return bounds[2]-title->screen->root.position[0]+offset+18.0f;
 }
 float start=0.0f;
 if(s)for(const struct ssx3_ui_object *o=s->first;o;o=o->next){
  float bounds[4];
  if(ssx3_ui_screen_heading(o)&&ssx3_ui_text_is(o)&&
     ssx3_ui_text_line_bounds((const struct ssx3_ui_text *)o,bounds)){
   float end=bounds[2]-s->root.position[0]+offset+18.0f;
   if(end>start)start=end;
  }
 }
 return start>0.0f?start:280.0f+offset;
}
static void draw(struct ssx3_ui_object *object,struct ssx3_renderer *renderer,
 struct ssx3_command_banks *banks,float x,float y)
{
 struct ssx3_ui_group *group=(struct ssx3_ui_group *)object;
 float margin=ssx3_fe_menu_margin(renderer);
 float left=ssx3_fe_menu_left(margin),spread=ssx3_fe_menu_right(margin);
 uint32_t asset=object->screen?object->screen->asset_id:0;
 const struct ssx3_ui_object *badge=margin>0.0f&&(object->identifier==0x0a7f2263||object->identifier==0x0b626874)?
  ssx3_ui_screen_badge(object->screen):NULL;
 int pause_prompts=asset==SSX3_FE_MESSAGE_LIST||asset==0x05a57e05||asset==0x061777d3;
 if(spread>0.0f&&!pause_prompts&&object->position[0]>=420.0f&&object->position[0]<=435.0f&&object->position[1]==370.0f&&
    (object->identifier==UINT32_C(0x06196af3)||object->identifier==UINT32_C(0x0069acf4)||
     object->identifier==UINT32_C(0x09cbb693)||object->identifier==UINT32_C(0x09cb6f33)))x+=spread;
 float edge=margin>0.0f&&asset==0x0cee25e5?
  ssx3_widescreen_margin(renderer->graphics->default_width,renderer->graphics->default_height)+15.0f:0.0f;
 if(edge&&object->identifier==0x093e3fd4)x+=edge;
 unsigned prompt=0;
 for(struct ssx3_ui_object *child=group->first;child;child=child->next){
  if(child->flags&0x40u){
   float child_y=ssx3_native_original_add_f32(y,object->position[1]);
   float child_x=ssx3_native_original_add_f32(x,object->position[0]);
   float sx=child->scale[0],sy=child->scale[1];
   uint32_t id=child->identifier;
   int trim=object->identifier==0x0a7f2263&&
    (id==0x0a1e9894||id==0x01e3c8b4||id==0x0c972085)&&
    renderer->graphics&&renderer->graphics->color_target==renderer->default_color_target;
   if(trim){
    child_y-=(child->position[1]-366.0f)*0.30f;
    child->scale[1]*=0.70f;
    if(id==0x0c972085)child_y-=1.25f;
    if(id==0x01e3c8b4)child_x-=22.0f;
   }
   if(margin>0.0f){
    if(object->identifier==UINT32_C(0x0f92bfd3)&&id==UINT32_C(0x0af96be2)&&
       child_x+child->position[0]>=640.0f)continue;
    if(object->identifier==0x0a7f2263){
     if(id==0x0d678c27||id==0x0a1e9894)child_x+=left;
     if(id==0x01e3c8b4||id==0x0c972085){
      child_x+=left;child->scale[0]*=1.0f+(spread-left)/(id==0x01e3c8b4?325.0f:436.0f);
     }
     if(child==badge){
      struct ssx3_fe_badge_layout box=ssx3_fe_menu_badge(margin);
      child_x+=box.x-object->position[0]-child->position[0];
      child_y+=box.y-object->position[1]-child->position[1];
      for(const struct ssx3_ui_object *p=object->parent;p&&p!=&object->screen->root;p=p->parent){
       child_x-=p->position[0];child_y-=p->position[1];
      }
      child->scale[0]=box.width/child->parameters[0];child->scale[1]=box.height/child->parameters[1];
     }else if(id==0x06884d63)child_x+=child->position[0]>400.0f?spread:left;
     if(id==0x0122a8e5&&asset==0x08065fde){
      child_x+=left;child->scale[0]+=(ssx3_fe_menu_split(margin)-left)/300.0f;
     }
    }
    if(object->identifier==0x0b626874){
     float heading=ssx3_fe_menu_heading(margin,badge!=NULL);
     if(id==0x0a791585)child_x+=heading;
     if(id==0x00acd7a5){
      float start=header_rule_start(object->screen,heading),end=510.0f+spread;
      if(end<=start)continue;
      child_x+=start-object->position[0]-child->position[0];
      child->scale[0]*=(end-start)/241.0f;
     }
     if(id==0x0aba3a9f)child_x+=spread;
     if(id==0x0cf89245){child_x+=spread+28.0f;child->scale[0]*=0.38f;}
    }
    if(asset==0x083df9d4&&object->screen->context&&object->screen->context->identity==28){
     if(object->identifier==0x0c5b56f4){
      if(id==0x6ec){child_x+=left;child->scale[0]*=1.0f+(spread-left)/522.0f;}
      if(id==0x046fd665)child_x+=0.44f*margin;
     }
     if(object->identifier==0x05c5de78){
      float ratio=(spread-left)/522.0f;
      child_x+=left+(child->position[0]-5.0f)*ratio;child->scale[0]*=1.0f+ratio;
     }
    }
    if(asset==0x5380){
     if(object->identifier==0x076a7894&&child->definition&&child->definition->node_kind==8)
      child_x+=ssx3_fe_map_image_offset(margin);
     if((object->identifier==0x0ba2533b||object->identifier==0x0328a1dc||object->identifier==0x0a3f5134)&&
        ((child->definition&&(child->definition->node_kind==3||child->definition->node_kind==8))||
         id==0x0871e974||id==0x0c3b9934||id==0x094ba874)){
      float list=ssx3_fe_map_list_offset(margin);
      child_x+=list-ssx3_fe_map_image_offset(margin);
      if(id==0x76ec||id==0x76dec||id==0x6bec){
       float extra=ssx3_widescreen_margin(renderer->graphics->default_width,renderer->graphics->default_height)+list;
       child_x-=sx*extra*0.5f;
       child->scale[0]*=1.0f+extra/296.0f;
      }
     }
    }
    if(asset==0x5380&&object->identifier==0x006cb894&&id==SSX3_FE_MAP_TITLE){
     const struct ssx3_ui_object *header=ssx3_ui_context_find(object->screen->context,0x0b626874);
     int has_badge=header&&header->screen&&header->screen->asset_id==SSX3_FE_MAP_TEMPLATE&&ssx3_ui_screen_badge(header->screen);
     child_x+=ssx3_fe_menu_heading(margin,has_badge);
    }else if(((asset==0x067aafb3||asset==0x063496a4)&&object->identifier==0x6894)||
       (asset==0x5380&&object->identifier==0x006cb894)||
       (asset==0x0cee25e5&&object->identifier==0x687))
     child_x+=ssx3_fe_menu_offset(asset,id,margin);
    if(asset==SSX3_FE_MESSAGE_LIST&&object->identifier==0x0781a584)
     child_x+=ssx3_fe_message_column(id,margin);
    if(asset==SSX3_FE_MESSAGE_VIEW){
     float inset=ssx3_fe_message_edge(margin);
     if(object->identifier==0x077d5ae7&&(id==0x007b0b25||id==0x077e0099))child_x-=inset;
     if(object->identifier==0x007b0b25){
      if(id==0x0b0cfa42)child->scale[0]*=1.0f+2.0f*inset/522.0f;
      else{
       if(id==0x055c38c2||id==0x0004d95d||id==0x0ab90b04)child_x+=ssx3_fe_message_gap(margin);
       child_y+=child->position[1]*(4.0f/15.0f)-3.0f;
      }
     }
     if(object->identifier==0x0fb1f600||object->identifier==0x06196af3){
      if(id==0x7e82||id==0x08cd0c23)child_x-=inset;
      if(id==0x7e81||id==0x0b49fbd5)child_x+=inset;
     }
    }
    if(asset==0x0cee25e5){
     if(object->identifier==0x0bc2dfb5){
      if(id==0x6d41||id==0x072fdfb3)child_x+=edge;
      if(id==0x6d43)child_x-=edge;
      if(id==0x6d42){child_x-=edge;child->scale[0]*=1.0f+2.0f*edge/256.0f;}
     }
     if(object->identifier==0x687&&id==0x08fd646e){
      float fit=1.0f-margin*0.0018f;
      child_x-=0.78f*margin;child_y+=0.16f*margin;
      child->scale[0]*=fit;child->scale[1]*=fit;
     }
    }
    if(pause_prompts&&object->parent&&
       (object->parent->identifier==0x09cbb693||object->parent->identifier==0x09c562b3)){
     int icon=object->identifier==0x06196af3||object->identifier==0x0818b453;
     int label=object->identifier==0x0069acf4||object->identifier==0x0a79a234;
     if(icon||label){
      float step=(float)prompt++;
      child_x+=44.0f-step*(280.0f/15.0f)+(label?27.0f:0.0f)-object->position[0]-child->position[0];
      child_y+=18.0f+step*20.0f+(label?4.0f:0.0f)-object->position[1]-child->position[1];
      if(icon){child->scale[0]*=22.0f/18.0f;child->scale[1]*=22.0f/18.0f;}
     }
    }
    if(asset==0x0cee25e5&&object->identifier==0x0b5245f4){
     if(id==0x07a122e7){child_x-=margin;child->scale[0]*=1.0f+margin/456.0f;}
     if(id==0x0cbb69a7){float ratio=margin/314.0f;child_x-=345.0f*ratio;child->scale[0]*=1.0f+ratio;}
    }
    if(object->identifier==UINT32_C(0x0e75f658)&&asset==UINT32_C(0x067aafb3)){
     float ratio=margin*0.0021f;
     child_y+=(child_y+child->position[1]-80.0f)*ratio;child->scale[1]*=1.0f+ratio;
    }
    if(object->identifier==0x05c5de78&&(asset==0x08065fde||asset==0x0c23e1a2||asset==SSX3_FE_MAP_TEMPLATE)){
     float extra=asset==0x08065fde?ssx3_fe_menu_split(margin)+margin*0.0015f*309.0f:0.72f*margin;
     float ratio=(extra-left)/(asset==SSX3_FE_MAP_TEMPLATE?578.0f:518.0f);
     child_x+=(child->position[0]-5.0f)*ratio;child->scale[0]*=1.0f+ratio;
    }
   }
   child->node_ops->draw(child,renderer,banks,child_x,child_y);
   if(margin>0.0f||trim){child->scale[0]=sx;child->scale[1]=sy;}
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
