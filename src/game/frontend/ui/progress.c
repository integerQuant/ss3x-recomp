#include "frontend/ui/progress.h"
#include "frontend/ui/screen.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/renderer.h"
#include <stdlib.h>
#include <string.h>
static void draw(struct ssx3_ui_object *object,struct ssx3_renderer *renderer,
 struct ssx3_command_banks *banks,float x,float y)
{
 struct ssx3_ui_progress *progress=(struct ssx3_ui_progress *)object;
 if(!progress->background||!progress->fill)return;
 float translated_x=ssx3_native_original_add_f32(x,object->position[0]);
 float translated_y=ssx3_native_original_add_f32(y,object->position[1]);
 progress->background->node_ops->draw(progress->background,renderer,banks,translated_x,translated_y);
 if(ssx3_renderer_has_error(renderer))return;
 progress->fill->node_ops->draw(progress->fill,renderer,banks,translated_x,translated_y);
}
static void destroy(struct ssx3_ui_object *object)
{
 struct ssx3_ui_progress *progress=(struct ssx3_ui_progress *)object;
 if(progress->background){progress->background->node_ops->destroy(progress->background);free(progress->background);progress->background=NULL;}
 if(progress->fill){progress->fill->node_ops->destroy(progress->fill);free(progress->fill);progress->fill=NULL;}
 ssx3_ui_object_destroy_base(object);
}
static void update(struct ssx3_ui_object *object,uint32_t frame)
{
 struct ssx3_ui_progress *progress=(struct ssx3_ui_progress *)object;
 ssx3_ui_object_update(object,frame);
 if(progress->fill)ssx3_ui_node_update(progress->fill,frame);
 if(progress->background)ssx3_ui_node_update(progress->background,frame);
}
static void extent(const struct ssx3_ui_object *object,float out[3])
{out[0]=object->parameters[0];out[1]=object->parameters[1];out[2]=object->parameters[2];}
static const struct ssx3_ui_node_ops ops={.draw=draw,.destroy=destroy,.update=update,.extent=extent};
void ssx3_ui_progress_construct(struct ssx3_ui_progress *progress,struct ssx3_ui_screen *screen,const float initial[3])
{
 ssx3_ui_object_construct(&progress->object,initial);progress->object.screen=screen;progress->object.node_ops=&ops;
 progress->background=progress->fill=NULL;progress->value=progress->extent_divisor=progress->limit=0;
 memcpy(progress->default_extent,initial,sizeof progress->default_extent);
}
void ssx3_ui_progress_load(struct ssx3_ui_progress *progress,const struct ssx3_ui_node_definition *definition)
{
 ssx3_ui_object_load_mesh_header(&progress->object,definition->identifier,definition->source_flags,definition);
 progress->extent_divisor=10;progress->limit=100;
}
void ssx3_ui_progress_adopt(struct ssx3_ui_progress *progress,unsigned slot,struct ssx3_ui_object *child)
{
 struct ssx3_ui_object **destination=slot?&progress->fill:&progress->background;
 if(*destination){(*destination)->node_ops->destroy(*destination);free(*destination);}
 *destination=child;if(child)child->parent=&progress->object;
}
void ssx3_ui_progress_set_value(struct ssx3_ui_progress *progress,int32_t value)
{
 progress->value=value;float extent_value[3];memcpy(extent_value,progress->default_extent,sizeof extent_value);
 if(progress->background){
  if(progress->background->node_ops->extent)progress->background->node_ops->extent(progress->background,extent_value);
  else {extent_value[0]=progress->background->parameters[0];extent_value[1]=progress->background->parameters[1];extent_value[2]=progress->background->parameters[2];}
 }
 if(!progress->fill||!progress->extent_divisor)return;
 unsigned axis=(progress->object.flags&1u)?1u:0u;
 float numerator=ssx3_native_original_i32_f32(progress->value);
 float denominator=ssx3_native_original_i32_f32(progress->extent_divisor);
 extent_value[axis]=ssx3_native_original_div_mul_f32(numerator,denominator,extent_value[axis]);
 ssx3_ui_node_set_extent(progress->fill,extent_value);
}
