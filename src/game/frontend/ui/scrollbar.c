#include "frontend/ui/scrollbar.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/renderer.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/first_state_context.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static void draw(struct ssx3_ui_object *object,struct ssx3_renderer *renderer,
 struct ssx3_command_banks *banks,float x,float y)
{
 struct ssx3_ui_scrollbar *bar=(struct ssx3_ui_scrollbar *)object;
 if(!bar->track||!bar->thumb)return;
 float translated_x=ssx3_native_original_add_f32(x,object->position[0]);
 float translated_y=ssx3_native_original_add_f32(y,object->position[1]);
 if(bar->track->flags&0x40u){
  bar->track->node_ops->draw(bar->track,renderer,banks,translated_x,translated_y);
  if(ssx3_renderer_has_error(renderer))return;
 }
 if(bar->thumb->flags&0x40u)bar->thumb->node_ops->draw(bar->thumb,renderer,banks,translated_x,translated_y);
}
void ssx3_ui_scrollbar_close(struct ssx3_ui_scrollbar *bar)
{
 struct ssx3_ui_object *child=bar->track;
 if(child){child->node_ops->destroy(child);free(child);}
 child=bar->thumb;
 if(child){child->node_ops->destroy(child);free(child);}
 ssx3_ui_object_destroy_base(&bar->object);
}
static void destroy(struct ssx3_ui_object *object)
{ssx3_ui_scrollbar_close((struct ssx3_ui_scrollbar *)object);}
static const struct ssx3_ui_node_ops ops={.draw=draw,.destroy=destroy};
void ssx3_ui_scrollbar_construct(struct ssx3_ui_scrollbar *bar,struct ssx3_ui_screen *screen,const float initial[3])
{
 ssx3_ui_object_construct(&bar->object,initial);bar->object.screen=screen;bar->object.node_ops=&ops;
 bar->track=bar->thumb=bar->previous_arrow=bar->next_arrow=bar->extra=NULL;bar->full_track_mode=0;
 bar->previous_event[0]=bar->next_event[0]=0;bar->first=bar->visible=bar->total=0;
}

static void set_visible(struct ssx3_ui_object *o,int visible)
{if(o)o->flags=(o->flags&~UINT32_C(0x40))|(visible?UINT32_C(0x40):0);}
static void show_all(struct ssx3_ui_scrollbar *bar,int visible)
{
 set_visible(bar->previous_arrow,visible);set_visible(bar->next_arrow,visible);
 set_visible(bar->extra,visible);set_visible(bar->thumb,visible);set_visible(bar->track,visible);
}
static int enqueue_named(struct ssx3_ui_scrollbar *bar,const char *name,int *error)
{
 if(!*name||!bar->object.screen)return 1;
 struct ssx3_ui_screen *screen=bar->object.screen;
 const struct ssx3_ui_action *action=ssx3_ui_action_by_id(&screen->actions,ssx3_ui_name_id(name));
 if(!action)return 1;
 if(ssx3_ui_event_enqueue(&screen->events,action->number,1)==SSX3_UI_ACTION_OK)return 1;
 *error=ENOMEM;return 0;
}
int ssx3_ui_scrollbar_update_checked(struct ssx3_ui_scrollbar *bar,int32_t first,int32_t visible,int32_t total,int *error)
{
 if(first<bar->first&&!enqueue_named(bar,bar->previous_event,error))return 0;
 if(first>bar->first&&!enqueue_named(bar,bar->next_event,error))return 0;
 bar->total=total;bar->visible=visible;bar->first=first;
 if(!bar->track||!bar->thumb)return 1;
 float track_position[3],thumb_position[3],track_size[3],thumb_size[3];
 memcpy(track_position,bar->track->position,sizeof track_position);
 memcpy(thumb_position,bar->thumb->position,sizeof thumb_position);
 memcpy(track_size,bar->track->parameters,sizeof track_size);
 memcpy(thumb_size,bar->thumb->parameters,sizeof thumb_size);
 show_all(bar,1);
 if(total){
  if(bar->object.flags&1u){
   float denominator=ssx3_native_original_i32_f32(total);
   float start=ssx3_native_original_i32_f32(first);
   float length=ssx3_native_original_i32_f32(visible);
   float offset=ssx3_native_original_div_mul_f32(start,denominator,track_size[1]);
   float extent=ssx3_native_original_div_mul_f32(length,denominator,track_size[1]);
   thumb_position[0]=track_position[0];
   thumb_position[1]=ssx3_native_original_add_f32(track_position[1],offset);
   thumb_size[0]=track_size[0];thumb_size[1]=extent;
   if(ssx3_native_original_compare_f32(extent,track_size[1])==SSX3_NUM_GREATER)thumb_size[1]=track_size[1];
  }
  set_visible(bar->previous_arrow,first!=0);
  uint32_t sum_bits=(uint32_t)first+(uint32_t)visible;int32_t sum;
  memcpy(&sum,&sum_bits,sizeof sum);
  set_visible(bar->next_arrow,sum<total);
 }else {
  thumb_position[0]=track_position[0];thumb_position[1]=track_position[1];
  thumb_size[0]=track_size[0];thumb_size[1]=track_size[1];
 }
 if(ssx3_native_float_equal(thumb_size[1],track_size[1])){
  if(bar->full_track_mode==0)show_all(bar,0);
  else if(bar->full_track_mode==1){
   set_visible(bar->previous_arrow,0);set_visible(bar->next_arrow,0);set_visible(bar->thumb,0);
  }else if(bar->full_track_mode==2){
   set_visible(bar->previous_arrow,1);set_visible(bar->next_arrow,1);set_visible(bar->thumb,0);
  }
 }else {set_visible(bar->extra,1);set_visible(bar->thumb,1);set_visible(bar->track,1);}
 memcpy(bar->thumb->position,thumb_position,sizeof thumb_position);
 memcpy(bar->thumb->parameters,thumb_size,sizeof thumb_size);return 1;
}
