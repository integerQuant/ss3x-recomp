#include "frontend/ui/pair.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/context.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/input.h"
#include "rendering/renderer/renderer.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
static struct ssx3_ui_context *context(struct ssx3_ui_object *object)
{return object->screen?object->screen->context:NULL;}
static int notify(struct ssx3_ui_pair *pair,struct ssx3_ui_object *child,unsigned notice,int *error)
{
 struct ssx3_ui_context *owner=context(&pair->object);
 if(!owner||!owner->ops||!owner->ops->menu_notify){*error=ENOTSUP;return 0;}
 return owner->ops->menu_notify(owner,child,notice,error);
}
static int enqueue(struct ssx3_ui_object *object,unsigned slot,int *error)
{
 uint16_t action=object->definition?object->definition->action_numbers[slot]:UINT16_MAX;
 if(action==UINT16_MAX||!object->screen)return 1;
 if(ssx3_ui_event_enqueue(&object->screen->events,action,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
 return 1;
}
static void draw(struct ssx3_ui_object *object,struct ssx3_renderer *renderer,
 struct ssx3_command_banks *banks,float x,float y)
{
 struct ssx3_ui_pair *pair=(struct ssx3_ui_pair *)object;
 /* 1AFFF0 reloads each child and adds parent Y before X independently. */
 for(unsigned i=0;i<2;i++){
  struct ssx3_ui_object *child=i?pair->second:pair->first;
  if(child){float translated_y=ssx3_native_original_add_f32(y,object->position[1]);
   float translated_x=ssx3_native_original_add_f32(x,object->position[0]);
   if(object->screen&&object->screen->asset_id==0x083df9d4)
    translated_x+=(i?0.44f:-0.26f)*ssx3_fe_menu_margin(renderer);
   if(object->screen&&object->screen->asset_id==0x061777d3)
    translated_x+=(i?0.52f:-0.52f)*ssx3_fe_menu_margin(renderer);
   child->node_ops->draw(child,renderer,banks,translated_x,translated_y);
   if(ssx3_renderer_has_error(renderer))return;
  }
 }
}
static void destroy(struct ssx3_ui_object *object)
{
 struct ssx3_ui_pair *pair=(struct ssx3_ui_pair *)object;
 if(pair->first){pair->first->node_ops->destroy(pair->first);free(pair->first);pair->first=NULL;}
 if(pair->second){pair->second->node_ops->destroy(pair->second);free(pair->second);pair->second=NULL;}
 ssx3_ui_object_destroy_base(object);
}
static void update(struct ssx3_ui_object *object,uint32_t frame)
{
 struct ssx3_ui_pair *pair=(struct ssx3_ui_pair *)object;
 ssx3_ui_object_update(object,frame);
 if(pair->first)ssx3_ui_node_update(pair->first,frame);
 if(pair->second)ssx3_ui_node_update(pair->second,frame);
}
static int set_active(struct ssx3_ui_object *object,int active,int *error)
{
 struct ssx3_ui_pair *pair=(struct ssx3_ui_pair *)object;
 object->flags=(object->flags&~UINT32_C(0x10))|(active?UINT32_C(0x10):0);
 if(pair->first&&!ssx3_ui_node_set_active(pair->first,active,error))return 0;
 if(pair->second){
  if(!enqueue(pair->second,active?0u:1u,error))return 0;
  if(!ssx3_ui_node_set_active(pair->second,active,error))return 0;
  if(!notify(pair,pair->second,active?1u:2u,error))return 0;
 }
 return 1;
}
int ssx3_ui_pair_action(struct ssx3_ui_pair *pair,unsigned choice,int *error)
{
 if(!error)return 0;*error=0;
 if(!pair||choice>1){*error=EINVAL;return 0;}
 struct ssx3_ui_object *object=&pair->object;
 struct ssx3_ui_context *owner=context(object);
 if(!owner||!owner->engine){*error=EINVAL;return 0;}
 struct ssx3_ui_sound *sound=owner->engine->sound;
  if(!notify(pair,object,choice?6u:5u,error))return 0;
  owner=context(object);uint32_t answer=0;
  if(!owner||!owner->ops||!owner->ops->pair_query){*error=ENOTSUP;return 0;}
  if(!owner->ops->pair_query(owner,object,choice,&answer,error))return 0;
  if((answer&0x100u)&&!enqueue(object,choice?3u:2u,error))return 0;
  unsigned selected_sound=0;
  if(answer&1u)selected_sound=object->navigation_action[1];
  else if(answer&0x10u)selected_sound=object->navigation_action[0];
  if(sound){if(!sound->play){*error=ENOTSUP;return 0;}
   if(!sound->play(sound,selected_sound,error))return 0;}
 return 1;
}
static int input(struct ssx3_ui_object *object,struct ssx3_native_ui_input *input,int *consumed,int *error)
{
 struct ssx3_ui_pair *pair=(struct ssx3_ui_pair *)object;*consumed=0;
 struct ssx3_ui_context *owner=context(object);
 if(!owner||!owner->engine){*error=EINVAL;return 0;}
 int value=0;
 if(!ssx3_native_ui_input_action(input,0x7a,&value)){*error=EIO;return 0;}
 unsigned choice=0;
 if(!value){
  if(!ssx3_native_ui_input_action(input,0x7b,&value)){*error=EIO;return 0;}
  choice=1;
 }
 if(value){
  if(!ssx3_ui_pair_action(pair,choice,error))return 0;
  *consumed=1;return 1;
 }
 if(!ssx3_native_ui_input_action(input,0x71,&value)){*error=EIO;return 0;}
 if(value){if(!notify(pair,object,4,error))return 0;*consumed=1;return 1;}
 return !pair->second||ssx3_ui_node_input(pair->second,input,consumed,error);
}
static void extent(const struct ssx3_ui_object *object,float out[3])
{/* Actual B9D70 inherited virtual: source-order copies also preserve aliasing. */
 out[0]=object->parameters[0];out[1]=object->parameters[1];out[2]=object->parameters[2];
}
static const struct ssx3_ui_node_ops ops={.draw=draw,.destroy=destroy,.update=update,.set_active=set_active,.input=input,.extent=extent};
void ssx3_ui_pair_construct(struct ssx3_ui_pair *pair,struct ssx3_ui_screen *screen,const float initial[3])
{
 ssx3_ui_object_construct(&pair->object,initial);pair->object.screen=screen;pair->object.node_ops=&ops;
 pair->object.flags|=2u;pair->first=pair->second=NULL;
}
void ssx3_ui_pair_adopt(struct ssx3_ui_pair *pair,unsigned slot,struct ssx3_ui_object *child)
{
 struct ssx3_ui_object **destination=slot?&pair->second:&pair->first;
 if(*destination){(*destination)->node_ops->destroy(*destination);free(*destination);}
 *destination=child;if(child)child->parent=&pair->object;
}
