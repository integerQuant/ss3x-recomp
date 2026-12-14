#include "physics/triggers/course_trigger_event.h"
#include "physics/triggers/course_trigger_data.h"
#include "player/state/owner.h"
#include "player/manager/manager.h"
#include "gameplay/session/owner.h"
#include "gameplay/views/layout.h"
#include "gameplay/views/controller.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdio.h>
static int32_t selection(int32_t value)
{
 static const int8_t first[11]={0,2,1,4,7,5,6,3,8,10,9};
 if(value>=0&&value<11)return first[value];
 if(value>=11&&value<=0x20)return value;
 if(value==0x21)return 0x29;
 if(value>=0x22&&value<=0x29)return value-1;
 if(value==0x2a)return 0x4c;
 if(value>=0x2c&&value<=0x4b)return value-2;
 return 0;
}
int ssx3_course_trigger_event_dispatch(const struct ssx3_course_trigger_event *event,
 const struct ssx3_player *p,struct ssx3_native_gameplay_state *g)
{
 if(!event||!p||!g)return EINVAL;
 if(event->type==3)return 0;
 if(!g->views||!g->players||p->local_human_index<0||p->local_human_index>=2)return ENODATA;
 struct ssx3_game_view_chase_controller *controller=g->views->controllers[p->local_human_index];
 if(!controller)return ENODATA;
 if(event->type<0||event->type>2)return ENOTSUP;
 float duration=event->type==0?event->duration:event->parameters[0];
 float blend;
 if(ssx3_native_original_compare_f32(duration,0.0f)==SSX3_NUM_EQUAL)blend=1.0f;
 else {
  double ratio=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(1.0f),duration);
  blend=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ratio,0x1.111112p-6f));
 }
 int32_t camera=event->type==1?0x5b:event->type==2?0x5c:selection(event->selection);
 int e=event->type?ssx3_game_view_controller_select_event(controller,camera,event,blend,g->players->tick):
  ssx3_game_view_controller_select(controller,camera,0,blend,g->players->tick);
 if(e)fprintf(stderr,"COURSE_CAMERA_FAILURE tick=%u rider=%d type=%d camera=%d error=%d\n",g->players->tick,p->selection_index,event->type,camera,e);
 return e;
}
