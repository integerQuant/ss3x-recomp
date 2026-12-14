#include "frontend/ui/object.h"
#include "frontend/ui/screen.h"
#include "services/numeric/renderer_numeric.h"
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
void ssx3_ui_object_set_property(struct ssx3_ui_property_target *target,uint16_t id,float value)
{
 struct ssx3_ui_object *o=(struct ssx3_ui_object *)((char *)target - offsetof(struct ssx3_ui_object,property_target));
 switch(id){
 case 0:case 1:o->position[id]=value;break;
 case 3:case 4:case 5:o->rotation[id-3]=ssx3_native_original_mul_div_f32(value,3.14f,180.0f);break;
 case 6:case 7:o->parameters[id-6]=value;break;
 case 9:case 10:o->scale[id-9]=ssx3_native_original_div_f32(value,100.0f);break;
 case 12:{uint32_t bits=(uint32_t)ssx3_float_to_game_int(value)&255u;
  o->flags=(o->flags&~UINT32_C(0x7e000))|((bits<<13)&UINT32_C(0x7e000));break;}
 case 13:case 14:case 15:case 16:o->color[id-13]=ssx3_native_original_div_f32(value,255.0f);break;
 default:break;
 }
}
static void set_batch(struct ssx3_ui_property_target *target,const struct ssx3_ui_property_value *values,size_t count)
{
 for(size_t i=0;i<count;i++)ssx3_ui_object_set_property(target,(uint16_t)values[i].property,
  ssx3_native_original_i32_f32(values[i].value));
}
static const struct ssx3_ui_property_ops property_ops={.set=ssx3_ui_object_set_property,.set_batch=set_batch};
void ssx3_ui_object_construct(struct ssx3_ui_object *o,const float initial_vector[3])
{
 o->property_target.ops=&property_ops;o->next=o->previous=o->parent=NULL;o->list_group=NULL;o->list_screen=NULL;o->screen=NULL;o->node_ops=NULL;o->animation=NULL;o->identifier=0;o->command=0;o->definition=NULL;o->animation_mode=0;
 /* Bits 19–31 have no consumer in the admitted type-8/type-17 graph. */
 o->flags=UINT32_C(0x1204b);
 o->navigation_action[0]=4;o->navigation_action[1]=6;
 memcpy(o->position,initial_vector,sizeof o->position);
 memcpy(o->rotation,initial_vector,sizeof o->rotation);
 memcpy(o->parameters,initial_vector,sizeof o->parameters);
 for(unsigned i=0;i<3;i++)o->scale[i]=1.0f;
 for(unsigned i=0;i<4;i++)o->color[i]=1.0f;
}
void ssx3_ui_object_load_mesh_header(struct ssx3_ui_object *o,uint32_t id,uint32_t source_flags,
 const struct ssx3_ui_node_definition *definition)
{
 o->identifier=id;
 o->flags=(o->flags&~UINT32_C(0x1f00))|((source_flags&31u)<<8);
 o->flags=(o->flags&~UINT32_C(1))|((source_flags>>6)&1u);
 /* The mesh's +20 method maps the input's bit 9 to its bit 6. */
 o->flags=(o->flags&~UINT32_C(0x40))|(((source_flags>>9)&1u)<<6);
 o->flags=(o->flags&~UINT32_C(0x80))|(source_flags&UINT32_C(0x80));
 o->definition=definition;
}
void ssx3_ui_object_bind_properties(struct ssx3_ui_object *o)
{
 o->property_target.ops=&property_ops;
}
void ssx3_ui_node_update(struct ssx3_ui_object *o,uint32_t frame)
{
 if(o->node_ops&&o->node_ops->update)o->node_ops->update(o,frame);
 else ssx3_ui_object_update(o,frame);
}
void ssx3_ui_object_set_visible(struct ssx3_ui_object *o,int visible)
{o->flags=(o->flags&~UINT32_C(0x40))|(visible?UINT32_C(0x40):0);}
int ssx3_ui_node_set_active(struct ssx3_ui_object *o,int active,int *error)
{
 if(o->node_ops&&o->node_ops->set_active)return o->node_ops->set_active(o,active,error);
 o->flags=(o->flags&~UINT32_C(0x10))|(active?UINT32_C(0x10):0);return 1;
}

void ssx3_ui_object_clear_animation(struct ssx3_ui_object *o)
{free(o->animation);o->animation=NULL;}
void ssx3_ui_object_destroy_base(struct ssx3_ui_object *o)
{ssx3_ui_object_clear_animation(o);ssx3_ui_screen_detach(NULL,o);}
void ssx3_ui_object_set_animation(struct ssx3_ui_object *o,struct ssx3_ui_animation *animation,uint8_t mode,uint16_t start)
{
 if(o->animation!=animation)ssx3_ui_object_clear_animation(o);
 o->animation=animation;o->animation_mode=mode;
 ssx3_ui_animation_start(animation,mode,start);
}
void ssx3_ui_object_update(struct ssx3_ui_object *o,uint32_t frame)
{
 if(o->animation){
  ssx3_ui_animation_apply(o->animation,&o->property_target,o->animation_mode,frame);
  ssx3_ui_animation_advance(o->animation,o->animation_mode);
 }
}

/* A missing input virtual means the actual B9D40 leaf, which returns 0. */
int ssx3_ui_node_input(struct ssx3_ui_object *o,struct ssx3_native_ui_input *input,int *consumed,int *error)
{
 if(!o||!o->node_ops){if(error)*error=EINVAL;return 0;}
 *consumed=0;
 return !o->node_ops->input||o->node_ops->input(o,input,consumed,error);
}

void ssx3_ui_node_set_extent(struct ssx3_ui_object *object,const float value[3])
{
 if(object->node_ops&&object->node_ops->set_extent){object->node_ops->set_extent(object,value);return;}
 object->parameters[0]=value[0];object->parameters[1]=value[1];object->parameters[2]=value[2];
}
void ssx3_ui_node_set_color(struct ssx3_ui_object *object,const float color[4])
{
 if(object->node_ops&&object->node_ops->set_color){object->node_ops->set_color(object,color);return;}
 memcpy(object->color,color,sizeof object->color);
}
