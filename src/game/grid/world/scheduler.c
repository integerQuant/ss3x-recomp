#include "grid/world/scheduler.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static int32_t subtract32(int32_t a,int32_t b)
{uint32_t x,y,z;int32_t out;memcpy(&x,&a,4);memcpy(&y,&b,4);z=x-y;memcpy(&out,&z,4);return out;}
int ssx3_grid_scheduler_open(struct ssx3_grid_scheduler *s,struct ssx3_grid_world *w,
 const struct ssx3_grid_descriptor *d,const char *path,int32_t timeout,uint16_t texture_base)
{
 if(!s||!w||!d||!path||s->world||d->group_count!=w->group_count)return EINVAL;
 size_t n=strlen(path)+1;char *copy=malloc(n);if(!copy)return ENOMEM;memcpy(copy,path,n);
 struct ssx3_grid_group_state *groups=d->group_count?calloc(d->group_count,sizeof *groups):NULL;
 if(d->group_count&&!groups){free(copy);return ENOMEM;}
 s->world=w;s->descriptor=d;s->groups=groups;s->stream_path=copy;
 s->expiration_ticks=timeout;s->texture_base=texture_base;return 0;
}
int ssx3_grid_scheduler_close(struct ssx3_grid_scheduler *s)
{
 if(!s)return EINVAL;
 if(s->world&&s->world->stream_request)return EBUSY;
 if(s->world&&s->world->world)for(size_t i=0;i<s->descriptor->group_count;i++)
  if(s->world->groups[i].entries||s->world->groups[i].pending)return EBUSY;
 free(s->groups);free(s->stream_path);memset(s,0,sizeof *s);return 0;
}
/* 1A4800 refreshes the real process tick and priority before its state edit. */
int ssx3_grid_scheduler_request(struct ssx3_grid_scheduler *s,size_t group,float priority,int32_t tick)
{
 if(!s||!s->world||group>=s->descriptor->group_count)return EINVAL;
 struct ssx3_grid_group_state *g=&s->groups[group];
 g->last_request=tick;g->pinned=0;g->priority=priority;
 if(g->state==0)g->state=1;
 else if(g->state==4){if(s->world->groups[group].retiring)g->reload_requested=1;else g->state=3;}
 return 0;
}
int ssx3_grid_scheduler_pin(struct ssx3_grid_scheduler *s,size_t group,int pinned)
{if(!s||!s->world||group>=s->descriptor->group_count)return EINVAL;s->groups[group].pinned=(uint8_t)pinned;return 0;}
/* 1A4860 forces this group to become eligible for expiration. */
int ssx3_grid_scheduler_unpin(struct ssx3_grid_scheduler *s,size_t group,int32_t tick)
{
 if(!s||!s->world||group>=s->descriptor->group_count)return EINVAL;
 struct ssx3_grid_group_state *g=&s->groups[group];g->pinned=0;
 g->last_request=subtract32(tick,s->expiration_ticks);return 0;
}
int ssx3_grid_scheduler_tick(struct ssx3_grid_scheduler *s,int32_t tick)
{
 if(!s||!s->world||!s->descriptor||!s->world->world||!s->world->world->renderer)return EINVAL;
 if(s->world->operation_error)return s->world->operation_error;
 if(s->world->consumed_retirement_error)return s->world->consumed_retirement_error;
 size_t selected=SIZE_MAX;float best=-1.0f;
 for(size_t i=0;i<s->descriptor->group_count;i++){
  struct ssx3_grid_group_state *g=&s->groups[i];if(!g->state)continue;
  int expired=!g->pinned&&subtract32(tick,g->last_request)>=s->expiration_ticks;
  if(g->state==1){
   if(expired)g->state=0;
   else if(ssx3_native_original_compare_f32(g->priority,best)==SSX3_NUM_GREATER){best=g->priority;selected=i;}
  }else if(g->state==3&&expired){g->state=4;g->retire_frame=s->world->world->renderer->source_frame_number;}
  else if(g->state==4&&subtract32(s->world->world->renderer->source_frame_number,g->retire_frame)>4){
   int completed=0,error=ssx3_grid_world_retire_group_continue(s->world,i,&completed);if(error)return error;
   if(!completed)continue;g->state=g->reload_requested&&!expired?1:0;g->reload_requested=0;
  }
 }
 if(selected!=SIZE_MAX&&!s->world->stream_request){
  const struct ssx3_grid_descriptor_group *d=&s->descriptor->groups[selected];
  if(!ssx3_grid_world_open_group(s->world,selected,d->records))return ENOMEM;
  int error=ssx3_grid_world_stream_begin(s->world,selected,s->stream_path,d->offset,d->records,s->texture_base);
  s->groups[selected].state=2; /* source stores this even if enqueue declines */
  if(error)return error;
 }
 return 0;
}

int ssx3_grid_scheduler_refresh(struct ssx3_grid_scheduler *s,int32_t tick)
{
 if(!s||!s->world||!s->descriptor||s->world->closing)return EINVAL;
 if(s->world->operation_error)return s->world->operation_error;
 if(s->world->consumed_retirement_error)return s->world->consumed_retirement_error;
 if(s->descriptor->group_count&&!s->groups)return ENODATA;
 for(size_t i=0;i<s->descriptor->group_count;i++){
  struct ssx3_grid_group_state *g=&s->groups[i];if(!g->state)continue;
  int expired=!g->pinned&&tick>g->last_request;
  if(g->state==1){if(expired)g->state=0;}
  else if(g->state==4||(g->state==3&&expired)){
   g->state=4;
   int completed=0,error=ssx3_grid_world_retire_group_continue(s->world,i,&completed);if(error)return error;
   if(!completed)continue;
   g->state=g->reload_requested&&(!expired||g->pinned)?1:0;g->reload_requested=0;
  }
 }
 return 0;
}
/* 1A5790 completes the current group only after its real STRM output and
 * all required resource records have been consumed. */
int ssx3_grid_scheduler_pump(struct ssx3_grid_scheduler *s)
{
 if(!s||!s->world)return EINVAL;
 if(s->world->operation_error)return s->world->operation_error;
 if(s->world->consumed_retirement_error)return s->world->consumed_retirement_error;
 if(!s->world->stream_request)return 0;
 size_t group=s->world->stream_group;
 int error=ssx3_grid_world_stream_pump(s->world);
 if(error==EAGAIN&&!s->world->stream_error)return 0; /* real request remains live */
 if(error)return error;
 if(group>=s->descriptor->group_count)return EINVAL;
 s->groups[group].state=3;return 0;
}
