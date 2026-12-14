#include "frontend/ui/slider.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/context.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/input.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/renderer.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static void draw(struct ssx3_ui_object *object,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks,float x,float y)
{
 struct ssx3_ui_slider *slider=(void *)object;if(!slider->track||!slider->thumb)return;
 float px=ssx3_native_original_add_f32(x,object->position[0]);float py=ssx3_native_original_add_f32(y,object->position[1]);
 slider->track->node_ops->draw(slider->track,renderer,banks,px,py);if(ssx3_renderer_has_error(renderer))return;
 float track[3],thumb[3];
 if(slider->track->node_ops->extent)slider->track->node_ops->extent(slider->track,track);else memcpy(track,slider->track->parameters,sizeof track);
 if(slider->thumb->node_ops->extent)slider->thumb->node_ops->extent(slider->thumb,thumb);else memcpy(thumb,slider->thumb->parameters,sizeof thumb);
 float distance=ssx3_native_original_sub_f32(track[0],thumb[0]);
 float denominator=ssx3_native_original_sub_f32(ssx3_native_original_i32_f32(slider->count),1.0f);
 float scale=ssx3_native_original_div_f32(distance,denominator);
 slider->thumb->position[0]=ssx3_native_original_add_f32(slider->track->position[0],ssx3_native_original_mul_f32(ssx3_native_original_i32_f32(slider->value),scale));
 slider->thumb->node_ops->draw(slider->thumb,renderer,banks,px,py);
}
static void destroy(struct ssx3_ui_object *object)
{struct ssx3_ui_slider *s=(void *)object;if(s->track){s->track->node_ops->destroy(s->track);free(s->track);s->track=NULL;}if(s->thumb){s->thumb->node_ops->destroy(s->thumb);free(s->thumb);s->thumb=NULL;}ssx3_ui_object_destroy_base(object);}
static void update(struct ssx3_ui_object *object,uint32_t frame){ssx3_ui_object_update(object,frame);}
int ssx3_ui_slider_step(struct ssx3_ui_slider *s,int direction,int *changed,int *error)
{
 if(!s||!changed||!error||(direction!=-1&&direction!=1)){if(error)*error=EINVAL;return 0;}*error=0;*changed=0;
 if((direction<0&&s->value<=0)||(direction>0&&(int64_t)s->value+1>=s->count))return 1;
 struct ssx3_ui_object *object=&s->object;struct ssx3_ui_context *context=object->screen?object->screen->context:NULL;
 if(!context||!context->ops||!context->ops->menu_notify){*error=EINVAL;return 0;}
 unsigned action=direction<0?8u:9u;uint16_t number=object->definition?object->definition->action_numbers[action]:UINT16_MAX;
 if(number!=UINT16_MAX&&ssx3_ui_event_enqueue(&object->screen->events,number,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
 s->value+=direction;*changed=1;if(!context->ops->menu_notify(context,object,9,error))return 0;
 struct ssx3_ui_sound *sound=context->engine->sound;if(sound&&(!sound->play||!sound->play(sound,1,error))){if(!*error)*error=ENOTSUP;return 0;}return 1;
}
static int input(struct ssx3_ui_object *object,struct ssx3_native_ui_input *in,int *consumed,int *error)
{
 int left=0,right=0;*consumed=0;if(!ssx3_native_ui_input_action(in,0x74,&left)){*error=EIO;return 0;}
 if(!left&&!ssx3_native_ui_input_action(in,0x75,&right)){*error=EIO;return 0;}
 if(!left&&!right)return 1;int changed=0;if(!ssx3_ui_slider_step((void *)object,left?-1:1,&changed,error))return 0;*consumed=1;return 1;
}
static const struct ssx3_ui_node_ops ops={.draw=draw,.destroy=destroy,.update=update,.input=input};
void ssx3_ui_slider_construct(struct ssx3_ui_slider *s,struct ssx3_ui_screen *screen,const float initial[3])
{memset(s,0,sizeof *s);ssx3_ui_object_construct(&s->object,initial);s->object.screen=screen;s->object.node_ops=&ops;}
void ssx3_ui_slider_load(struct ssx3_ui_slider *s,const struct ssx3_ui_node_definition *d)
{ssx3_ui_object_load_mesh_header(&s->object,d->identifier,d->source_flags,d);s->count=10;s->limit=100;}
void ssx3_ui_slider_adopt(struct ssx3_ui_slider *s,unsigned slot,struct ssx3_ui_object *child)
{struct ssx3_ui_object **p=slot?&s->thumb:&s->track;if(*p){(*p)->node_ops->destroy(*p);free(*p);}*p=child;if(child)child->parent=&s->object;}
