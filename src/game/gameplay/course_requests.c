#include "gameplay/course_requests.h"
#include "gameplay/gameplay_owner.h"
#include "gameplay/gameplay_course.h"
#include "gameplay/gameplay_world.h"
#include "gameplay/gameplay_sky.h"
#include "gameplay/gameplay_state_transition.h"
#include "player/player_effect_course.h"
#include "grid/grid_sections.h"
#include "scene/scene_light_palette.h"
#include <errno.h>
#include <stddef.h>
#include <string.h>

#define NIL UINT8_MAX
/* 2FD104: count, sky descriptor, additional descriptor, then six members.
 * The count includes the first descriptor 49 for course 22. */
struct course_row { uint8_t count,sky,extra,member[6]; };
static const struct course_row rows[23]={
 {3,44,43,{0,37,40}}, {2,45,43,{1,41}},
 {3,46,43,{2,28,31}}, {3,47,43,{3,33,35}},
 {3,48,43,{4,23,27}}, {2,44,43,{5,38}},
 {2,47,43,{6,34}}, {2,48,43,{7,24}},
 {2,44,43,{8,39}}, {2,46,43,{9,30}},
 {2,48,43,{10,26}}, {2,45,43,{11,42}},
 {2,46,43,{12,29}}, {2,48,43,{13,25}},
 {2,44,43,{14,36}}, {2,47,43,{15,32}},
 {2,48,43,{16,22}}, {6,44,43,{17,37,38,39,35,36}},
 {4,45,43,{18,41,42,40}}, {5,46,43,{19,28,29,30,27}},
 {5,47,43,{20,33,34,31,32}}, {6,48,43,{21,23,24,25,26,22}},
 {1,49,49,{49}}
};

static struct ssx3_grid_sections *sections(struct ssx3_course_requests *r)
{return &r->game->world->parent.grid.sections;}
static void remove_node(struct ssx3_course_requests *r,uint8_t prev,uint8_t n)
{
 uint8_t next=r->next[n];
 if(prev==NIL)r->head=next;else r->next[prev]=next;
 if(r->tail==n)r->tail=prev;
 r->next[n]=NIL;r->queued[n]=0;--r->count;
}
/* DFE60 removes every matching node and appends. Nodes are unique by
 * construction, and their fixed native storage outlives every queued request. */
static void enqueue(struct ssx3_course_requests *r,uint8_t n)
{
 if(r->queued[n]){
  uint8_t prev=NIL,at=r->head;
  while(at!=n){prev=at;at=r->next[at];}
  remove_node(r,prev,n);
 }
 if(r->tail==NIL)r->head=n;else r->next[r->tail]=n;
 r->tail=n;r->next[n]=NIL;r->queued[n]=1;++r->count;
}
/* E0010: no descriptor/category means no action. */
static void request_release(struct ssx3_course_requests *r,uint8_t n)
{
 if(r->course->section_by_name[n]<0)return;
 switch(r->state[n]){
 case 1:case 2:case 6:r->state[n]=5;enqueue(r,n);break;
 case 3:r->state[n]=0;enqueue(r,n);break;
 default:break;
 }
}
/* DFEF0: E01A0 requests non-activated section loading. */
static void request_load(struct ssx3_course_requests *r,uint8_t n)
{
 if(r->course->section_by_name[n]<0)return;
 switch(r->state[n]){
 case 0:case 7:r->state[n]=3;enqueue(r,n);break;
 case 5:r->state[n]=1;enqueue(r,n);break;
 default:break;
 }
}
/* DFF50, including its 1A2F40 call before queue append. */
static int request_active(struct ssx3_course_requests *r,uint8_t n)
{
 if(r->producer_pending){
  if(r->producer_index!=n)return EBUSY;
  int active=0,e=ssx3_grid_sections_activate(sections(r),
   (size_t)r->course->section_by_name[n],&active);
  if(e)return e;
  r->producer_pending=0;enqueue(r,n);return 0;
 }
 if(r->course->section_by_name[n]<0)return 0;
 switch(r->state[n]){
 case 0:case 3:case 7:r->state[n]=4;enqueue(r,n);break;
 case 1:case 5:{
  r->state[n]=2;r->producer_pending=1;r->producer_index=n;
  return request_active(r,n);
 }
 case 6:r->state[n]=8;enqueue(r,n);break;
 default:break;
 }
 return 0;
}
/* DFDA0/1B4FF0 updates the live palette index; absent authored name yields 0. */
static int set_course_light(struct ssx3_course_requests *r,unsigned course)
{
 static const uint8_t group[23]={0,1,2,3,4,0,3,4,0,2,4,1,2,4,0,3,4,0,1,2,3,4,0};
 static const char *const names[5]={"APBR1","BPBR1","CPBR1","DPBR1","EPBR1"};
 struct ssx3_scene_setting_world *world=r->game->world->light_settings;
 if(!world||!world->palette||world->palette->count<0||
    (world->palette->count&&!world->palette->names))return ENODATA;
 int32_t index=0;
 for(int32_t i=0;i<world->palette->count;i++){
  if(!world->palette->names[i])return ENODATA;
  if(!strcmp(names[group[course]],world->palette->names[i])){index=i;break;}
 }
 world->default_palette_index=index;return 0;
}
int ssx3_course_requests_open(struct ssx3_course_requests *r,struct ssx3_native_gameplay_state *g,struct ssx3_player_effect_course *c)
{
 if(!r||!g||!g->constructed||!g->world||!c||r->game)return EINVAL;
 struct ssx3_grid_sections *s=&g->world->parent.grid.sections;
 if(!s->scheduler||!s->scheduler->descriptor||!s->sections||!s->scheduler->world->stream_pacing)return EINVAL;
 for(unsigned i=0;i<50;i++)if(c->section_by_name[i]>=0&&
    (size_t)c->section_by_name[i]>=s->scheduler->descriptor->section_count)return EINVAL;
 memset(r,0,sizeof *r);r->game=g;r->course=c;r->head=r->tail=NIL;
 memset(r->next,NIL,sizeof r->next);r->requested_sky=-1;
 c->selection=22;r->ready_for_frame=1;return 0;
}
int ssx3_course_requests_select(struct ssx3_course_requests *r,unsigned course,int activate,int transition)
{
 if(!r||!r->game||!r->course)return EINVAL;
 if(course>=23||(activate!=0&&activate!=1))return ENOTSUP;
 if(r->active_pass||r->budget_pending||r->release_pending||r->completion_stage)return EBUSY;
 if(r->select_phase){
  if(r->select_course!=course||r->select_activate!=activate||r->select_transition!=transition)return EBUSY;
 }else{r->select_course=(uint8_t)course;r->select_activate=(uint8_t)activate;r->select_phase=1;r->select_index=0;r->select_transition=transition;}
 const struct course_row *row=&rows[course];
 if(r->select_phase==1){
  for(unsigned n=r->select_index;n<50;n++){
   int keep=(n==43||(n>=44&&n<=48));
   for(unsigned j=0;j<row->count;j++)if(n==row->member[j])keep=1;
   if(!keep)request_release(r,(uint8_t)n);
   r->select_index=(uint8_t)(n+1);
  }
  r->course->selection=(int32_t)course;r->active_mode=(uint8_t)activate;
  r->select_phase=2;r->select_index=0;
 }
 if(r->select_phase==2){
  while(r->select_index<row->count){
   uint8_t n=row->member[r->select_index];int e=0;
   if(activate)e=request_active(r,n);else request_load(r,n);
   if(e)return e;++r->select_index;
  }
  r->select_phase=3;
 }
 if(r->select_phase==3){
  if(activate){int e=set_course_light(r,course);if(e)return e;}
  r->select_phase=4;
 }
 if(r->select_phase==4){
  if(row->sky!=49){
   int e=0;if(activate)e=request_active(r,row->sky);
   else{r->sky_allowed=0;request_load(r,row->sky);}
   if(e)return e;
  }
  r->select_phase=5;
 }
 if(r->select_phase==5){
  if(row->extra!=49){int e=0;if(activate)e=request_active(r,row->extra);else request_load(r,row->extra);if(e)return e;}
  /* DF620/DF650 consume the first dword of the course pair for 7. */
  static const int32_t course_transition[23]={2,2,2,2,2,3,3,3,4,4,4,5,5,5,6,6,6,1,1,1,1,1,1};
  int32_t t=transition==7?course_transition[course]:transition;
  if(t){
   if(!activate){if(!r->transition_state){r->transition_state=1;r->transition_argument=t;}}
   else switch(r->transition_state){
    case 0:r->transition_argument=t; /* fall through */
    case 1:r->transition_state=3;break;
    case 2:r->transition_state=4;break;
    default:break;
   }
  }
  r->select_phase=0;
 }
 return 0;
}
int ssx3_course_requests_allow_sky(struct ssx3_course_requests *r)
{if(!r||!r->game)return EINVAL;if(r->select_phase)return EBUSY;r->sky_allowed=1;return 0;}
int ssx3_course_requests_ready(const struct ssx3_course_requests *r,unsigned course,int *ready)
{
 if(!r||!r->game||!ready||course>=23)return EINVAL;
 if(r->select_phase||r->active_pass||r->completion_stage||r->release_pending)return EBUSY;
 const struct course_row *row=&rows[course];*ready=1;
 for(unsigned j=0;j<row->count;j++)if(r->state[row->member[j]]!=1&&r->state[row->member[j]]!=2)*ready=0;
 if(row->sky!=49&&r->course->section_by_name[row->sky]>=0&&r->state[row->sky]!=1&&r->state[row->sky]!=2)*ready=0;
 if(row->extra!=49&&r->course->section_by_name[row->extra]>=0&&r->state[row->extra]!=1&&r->state[row->extra]!=2)*ready=0;
 return 0;
}
static float request_priority(uint8_t n)
{
 static const uint32_t bits[3]={0x3f666666,0x3f68f5c3,0x3f6b851f};
 unsigned which=n==43?1:(n>=44&&n<=48?2:0);float value;
 memcpy(&value,&bits[which],sizeof value);return value;
}
/* E00B0: release the other sky descriptors before changing the real Sky. */
static int commit_sky(struct ssx3_course_requests *r)
{
 if(!r->sky_pending||!r->sky_allowed)return 0;
 if(r->active_pass&&r->previous!=NIL){
  uint8_t n=r->previous;
  if(n>=44&&n<=48&&(int32_t)n!=r->requested_sky&&r->queued[n]&&
     (r->state[n]==1||r->state[n]==2||r->state[n]==3||r->state[n]==6))++r->sky_previous_aliases;
 }
 for(unsigned n=44;n<=48;n++)if((int32_t)n!=r->requested_sky)request_release(r,(uint8_t)n);
 int32_t category=r->course->section_by_name[r->requested_sky];
 int e=ssx3_native_gameplay_select_sky(r->game,category);if(e)return e;
 r->requested_sky=-1;r->sky_pending=r->sky_allowed=0;return 0;
}
/* E0080: only a new sky descriptor triggers its activated request. */
static int update_sky(struct ssx3_course_requests *r,uint8_t n)
{
 if(r->requested_sky==(int32_t)n&&!r->producer_pending)return 0;
 r->requested_sky=n;
 int e=request_active(r,n);if(e)return e;
 r->sky_pending=1;return 0;
}
static int finish_release(struct ssx3_course_requests *r)
{
 uint8_t n=r->scan;int accepted=0;struct ssx3_sound_cancel_outcome child={0};
 int e=ssx3_native_gameplay_release_course_section_continue(r->game,
  (uint32_t)r->course->section_by_name[n],&accepted,&r->state[n],&child);
 if(child.operation_error&&!r->retirement.operation_error)r->retirement.operation_error=child.operation_error;
 if(child.cleanup_error&&!r->retirement.cleanup_error)r->retirement.cleanup_error=child.cleanup_error;
 r->release_pending=(r->release_pending||accepted)&&!child.completed;
 r->retirement.pending=child.pending&&!r->retirement.operation_error&&!r->retirement.cleanup_error;
 if(e&&!child.pending&&!child.operation_error&&!child.cleanup_error&&!r->retirement.operation_error)r->retirement.operation_error=e;
 return r->retirement.operation_error?r->retirement.operation_error:r->retirement.cleanup_error?r->retirement.cleanup_error:e;
}
static int finish_loaded(struct ssx3_course_requests *r)
{
 uint32_t category=(uint32_t)r->course->section_by_name[r->scan];
 if(r->completion_stage==1){int e=ssx3_native_gameplay_section_loaded(r->game,category);if(e)return e;r->completion_stage=2;}
 if(r->completion_stage==2&&r->completion_active){int active=0;int e=ssx3_grid_sections_activate(sections(r),category,&active);if(e)return e;}
 r->completion_stage=0;r->completion_active=0;return 0;
}
int ssx3_course_requests_tick(struct ssx3_course_requests *r)
{
 if(!r||!r->game||!r->course)return EINVAL;
 if(r->retirement.operation_error||r->retirement.cleanup_error)return r->retirement.operation_error?r->retirement.operation_error:r->retirement.cleanup_error;
 if(r->select_phase)return EBUSY;
 struct ssx3_grid_sections *s=sections(r);
 if(r->budget_pending==1)goto transition;
 if(r->budget_pending==2)goto budget;
 if(!r->active_pass){
  int e=commit_sky(r);if(e)return e;
  if(r->head==NIL&&!r->transition_state)return 0;
  r->active_pass=1;r->scan=r->head;r->previous=NIL;
  r->unloading=r->waiting_load=r->waiting_start=r->waiting_active=0;
 }
 if(r->release_pending){int e=finish_release(r);if(e)return e;r->unloading=1;goto next;}
 if(r->completion_stage){int e=finish_loaded(r);if(e)return e;goto next;}
 while(r->scan!=NIL){
  uint8_t n=r->scan;int32_t category=r->course->section_by_name[n];
  if(category<0||(size_t)category>=s->scheduler->descriptor->section_count)return EINVAL;
  struct ssx3_grid_section_state *section=&s->sections[category];
  switch(r->state[n]){
  case 0:goto remove;
  case 1:case 2:{
   int original_state=r->sky_call_state?r->sky_call_state:r->state[n];
   if(!r->sky_call_state){
    r->sky_successor=r->next[n];
    r->sky_self_requeue=(uint8_t)(n>=44&&n<=48&&r->requested_sky!=(int32_t)n&&original_state==1);
    if(r->sky_self_requeue&&r->tail!=n)++r->sky_self_aliases;
   }
   if(n>=44&&n<=48){
    r->sky_call_state=(uint8_t)original_state;
    int e=update_sky(r,n);if(e)return e;
   }
   /* E05CA tests the pending sky flag for every original state-2 node. */
   if(original_state==2){int e=commit_sky(r);if(e)return e;}
   r->sky_call_state=0;
   if(r->sky_self_requeue){
    uint8_t successor=r->sky_successor;r->sky_self_requeue=0;
    uint8_t prev=NIL,at=r->head;
    while(at!=NIL&&at!=n){prev=at;at=r->next[at];}
    if(at==NIL)return EINVAL;
    remove_node(r,prev,n);
    prev=NIL;at=r->head;
    while(at!=NIL&&at!=successor){prev=at;at=r->next[at];}
    if(at!=successor)return EINVAL;
    r->previous=prev;r->scan=successor;continue;
   }
   goto remove;
  }
  case 3:r->waiting_start=1;break;
  case 4:r->waiting_start=r->waiting_active=1;break;
  case 5:{
   int e=finish_release(r);if(e)return e;
   r->unloading=1;break;
  }
  case 6:case 8:
   if(section->state==5||section->state==6){
    r->completion_active=(r->state[n]==8);r->state[n]=r->completion_active?2:1;
    r->completion_stage=1;int e=finish_loaded(r);if(e)return e;
   }else{r->waiting_load=1;if(r->state[n]==8)r->waiting_active=1;}
   break;
  case 7:if(!section->state)r->state[n]=0;else r->unloading=1;break;
  default:return ENOTSUP;
  }
next:
  r->previous=r->scan;r->scan=r->next[r->scan];continue;
remove:{uint8_t prev=NIL,at=r->head;
  while(at!=NIL&&at!=n){prev=at;at=r->next[at];}
  if(at==NIL)return EINVAL;
  uint8_t next=r->next[n];remove_node(r,prev,n);r->previous=prev;r->scan=next;}
 }
 if(!r->unloading&&r->waiting_start){
  for(uint8_t n=r->head;n!=NIL;n=r->next[n])if(r->state[n]==3||r->state[n]==4){
   int active=(r->state[n]==4);int32_t category=r->course->section_by_name[n];
   int e=ssx3_grid_sections_request(s,(size_t)category,request_priority(n));
   if(e==EBUSY)continue;if(e)return e;
   r->state[n]=active?8:6;r->waiting_load=1;if(active)r->waiting_active=1;
  }
 }
 if(r->waiting_load)r->stream_status=2;
 else if(!r->active_mode)r->stream_status=3;
 else r->stream_status=(s->views[0].enabled&&s->views[1].enabled)?1:0;
 r->budget_pending=1;
transition:;
 /* E0769: Source enters once, waits for the phase owner, then finishes.
  * budget_pending prevents replaying a completed queue pass on native errors. */
 if(r->transition_state==1||r->transition_state==3){
  int e=ssx3_native_gameplay_course_transition_entry(r->game,r->course->selection);if(e)return e;
  r->transition_state=(r->transition_state==1)?2:4;
 }else if(r->transition_state==4&&!r->waiting_active){
  int ready=0,e=ssx3_native_gameplay_course_transition_ready(r->game,&ready);if(e)return e;
  if(ready){
   if(!r->transition_phase){
    int32_t course;e=ssx3_native_gameplay_current_course(r->game,&course);if(e)return e;
    e=set_course_light(r,(unsigned)course);if(e)return e;
    r->transition_phase=1;
   }
   e=ssx3_native_gameplay_course_transition_finish(r->game,r->transition_notify);if(e)return e;
   r->transition_notify=0;
   r->transition_phase=0;r->transition_state=0;r->transition_argument=0;
  }
 }
 r->ready_for_frame=!(r->waiting_active||r->transition_state==3||r->transition_state==4);
 if(!r->ready_for_frame)r->stream_status=4;
 r->budget_pending=2;
budget:;
 static const int32_t rates[5]={250000,460800,819200,819200,819200};
 int e=ssx3_grid_world_set_stream_rate(s->scheduler->world,rates[r->stream_status]);if(e)return e;
 r->budget_pending=r->active_pass=0;return 0;
}
int ssx3_course_requests_cancel_completed_pass(struct ssx3_course_requests *r)
{
 if(!r||!r->game||!r->course)return EINVAL;
 if(!r->game->module_stop_active)return EBUSY;
 if(r->release_pending||r->completion_stage||r->producer_pending||r->select_phase||r->sky_call_state||
    r->transition_phase||r->game->state_service.course_transition_stage||r->game->state_service.course_entry_stage||
    r->game->state_service.course_caller_stage)return EBUSY;
 if(!r->active_pass&&!r->budget_pending)return 0;
 if(!r->active_pass||r->scan!=NIL||(r->budget_pending!=1&&r->budget_pending!=2))return EBUSY;
 r->active_pass=r->budget_pending=0;return 0;
}
int ssx3_course_requests_close(struct ssx3_course_requests *r)
{
 if(!r||!r->game)return EINVAL;
 if(r->release_pending||r->completion_stage||r->producer_pending||r->select_phase||
    r->active_pass||r->budget_pending||r->transition_phase)return EBUSY;
 memset(r,0,sizeof *r);return 0;
}

int ssx3_course_requests_cancel_initial(struct ssx3_course_requests *r)
{
 if(!r||!r->game||!r->course)return EINVAL;
 /* The CC370 Source task has joined. Initial section activation and
  * CAA10 are synchronous CPU operations: even a failed activation retains
  * no separate operation loan. Abandon its cursor while all committed
  * patch/state writes remain World-owned until genuine resource retirement.
  * Release and transition continuations have distinct live owners. */
 if(r->release_pending||r->transition_phase||r->transition_state||
    r->transition_caller_active||r->select_transition)return EBUSY;
 memset(r,0,sizeof *r);return 0;
}

int ssx3_course_requests_cancel_selection_continue(struct ssx3_course_requests *r,unsigned course,int activate,int transition,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!r||!r->game||!r->course)return EINVAL;
 if(!r->game->module_stop_active)return EBUSY;
 if(r->select_phase){if(r->select_course!=course||r->select_activate!=activate||r->select_transition!=transition)return EBUSY;
  if(r->active_pass||r->release_pending||r->completion_stage)return EBUSY;
  r->select_phase=r->select_index=r->producer_pending=0;r->select_transition=0;
 }
 out->completed=1;return 0;
}
int ssx3_course_requests_cancel_pass_continue(struct ssx3_course_requests *r,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!r||!r->game||!r->course)return EINVAL;
 *out=r->retirement;out->pending=0;
 if(!r->game->module_stop_active||r->select_phase||r->transition_phase||r->game->state_service.course_transition_stage||r->game->state_service.course_entry_stage||r->game->state_service.course_caller_stage)return EBUSY;
 if(r->release_pending){int e=finish_release(r);*out=r->retirement;if(r->release_pending)return e?e:EBUSY;}
 r->completion_stage=r->completion_active=r->producer_pending=r->sky_call_state=0;
 r->active_pass=r->budget_pending=0;r->scan=r->previous=NIL;
 *out=r->retirement;out->completed=1;out->pending=0;r->retirement=(struct ssx3_sound_cancel_outcome){0};return out->cleanup_error;
}
