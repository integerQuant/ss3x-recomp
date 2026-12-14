#include "frontend/ui/actions.h"
#include "frontend/ui/engine.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static uint16_t u16(const unsigned char *p){return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static uint32_t u32(const unsigned char *p){return (uint32_t)u16(p)|(uint32_t)u16(p+2)<<16;}
void ssx3_ui_actions_close(struct ssx3_ui_actions *o)
{if(!o)return;for(size_t i=0;i<o->count;i++){for(size_t j=0;j<o->actions[i].count;j++)free(o->actions[i].commands[j].properties);free(o->actions[i].commands);}free(o->actions);memset(o,0,sizeof *o);}
enum ssx3_ui_action_status ssx3_ui_actions_decode(struct ssx3_ui_actions *o,const void *data,size_t bytes)
{
 if(!o||o->actions||!data||bytes<4)return SSX3_UI_ACTION_INVALID;
 const unsigned char *p=data;size_t count=u32(p),at=4;
 if(count>(bytes-4)/12)return SSX3_UI_ACTION_INVALID;
 o->actions=count?calloc(count,sizeof *o->actions):NULL;if(count&&!o->actions)return SSX3_UI_ACTION_NOMEM;o->count=count;
 for(size_t i=0;i<count;i++){
  if(at>bytes||bytes-at<12)goto invalid;
  const unsigned char *a=p+at;size_t length=u32(a+4),n=u16(a+10);
  if(length<12||length>bytes-at||n>(length-12)/4)goto invalid;
  struct ssx3_ui_action *out=&o->actions[i];out->id=u32(a);out->number=u16(a+8);
  out->commands=n?calloc(n,sizeof *out->commands):NULL;if(n&&!out->commands){ssx3_ui_actions_close(o);return SSX3_UI_ACTION_NOMEM;}
  out->count=n;size_t cursor=12;
  for(size_t j=0;j<n;j++){
   if(cursor>length||length-cursor<4)goto invalid;
   const unsigned char *c=a+cursor;size_t step=u16(c+2);if(step<4||step>length-cursor)goto invalid;
   unsigned op=c[0];
   if(op==0x10)out->commands[j].kind=SSX3_UI_ACTION_STOP;
   else if(op==0x11){if(step<8)goto invalid;out->commands[j].kind=SSX3_UI_ACTION_JUMP;out->commands[j].target_action_id=u32(c+4);}
   else if(op==0x12){if(step<8)goto invalid;out->commands[j].kind=SSX3_UI_ACTION_ENQUEUE;out->commands[j].target_action_id=u32(c+4);}
   else if(op==0x21){if(step<12)goto invalid;size_t fields=u32(c+8);if(fields>(step-12)/4)goto invalid;
    struct ssx3_ui_action_command *cmd=&out->commands[j];cmd->kind=SSX3_UI_ACTION_SET_PROPERTIES;
    cmd->object_id=u32(c+4);cmd->property_count=fields;cmd->properties=fields?calloc(fields,sizeof *cmd->properties):NULL;
    if(fields&&!cmd->properties){ssx3_ui_actions_close(o);return SSX3_UI_ACTION_NOMEM;}
    for(size_t k=0;k<fields;k++){uint16_t a=u16(c+12+4*k),b=u16(c+14+4*k);
     memcpy(&cmd->properties[k].property,&a,2);memcpy(&cmd->properties[k].value,&b,2);}}
   else if(op==0x30){if(step<8)goto invalid;out->commands[j].kind=SSX3_UI_ACTION_CONTEXT_COMMAND;out->commands[j].context_command=u32(c+4);}
   else if(op==0x41)out->commands[j].kind=SSX3_UI_ACTION_STOP_AND_MODE7;
   else if(op==0x42)out->commands[j].kind=SSX3_UI_ACTION_CONTEXT_MODE3;
   else if(op==0x43)out->commands[j].kind=SSX3_UI_ACTION_HIDE_AND_MODE6;
   else if(op==0x20){if(step<13)goto invalid;out->commands[j].kind=SSX3_UI_ACTION_BIND_ANIMATION;
    out->commands[j].animation_id=u32(c+4);out->commands[j].object_id=u32(c+8);out->commands[j].animation_mode=c[12];}
   cursor+=step;
  }
  at+=length;
 }
 return SSX3_UI_ACTION_OK;
invalid:ssx3_ui_actions_close(o);return SSX3_UI_ACTION_INVALID;
}
const struct ssx3_ui_action *ssx3_ui_action_by_number(const struct ssx3_ui_actions *o,uint16_t n)
{for(size_t i=0;i<o->count;i++)if(o->actions[i].number==n)return &o->actions[i];return NULL;}
const struct ssx3_ui_action *ssx3_ui_action_by_id(const struct ssx3_ui_actions *o,uint32_t id)
{for(size_t i=0;i<o->count;i++)if(o->actions[i].id==id)return &o->actions[i];return NULL;}
enum ssx3_ui_action_status ssx3_ui_action_run(const struct ssx3_ui_action *action,struct ssx3_ui_graph *graph,const struct ssx3_ui_actions *all,struct ssx3_ui_events *events,struct ssx3_ui_screen *screen,struct ssx3_ui_event *event,size_t *next)
{
 if(!action||!graph||!all||!events||!screen||!event||!next||*next>action->count)return SSX3_UI_ACTION_INVALID;
 while(*next<action->count){const struct ssx3_ui_action_command *c=&action->commands[*next];
  if(c->kind==SSX3_UI_ACTION_STOP)event->flags&=(uint8_t)~1u;
  else if(c->kind==SSX3_UI_ACTION_JUMP){const struct ssx3_ui_action *target=ssx3_ui_action_by_id(all,c->target_action_id);
   if(target)event->current=target->number;}
  else if(c->kind==SSX3_UI_ACTION_ENQUEUE){const struct ssx3_ui_action *target=ssx3_ui_action_by_id(all,c->target_action_id);
   if(target){enum ssx3_ui_action_status status=ssx3_ui_event_enqueue(events,target->number,1);if(status!=SSX3_UI_ACTION_OK)return status;}}
  else if(c->kind==SSX3_UI_ACTION_CONTEXT_COMMAND){struct ssx3_ui_context *ctx=screen->context;
   if(!ctx||!ctx->ops||!ctx->ops->handle_command)return SSX3_UI_ACTION_UNSUPPORTED;
   int handled=ctx->ops->handle_command(ctx,screen,c->context_command);
   if(!(uint8_t)handled)ctx=screen->context;
   if(!(uint8_t)handled&&(!ctx||!ctx->engine))return SSX3_UI_ACTION_UNSUPPORTED;
   if(!(uint8_t)handled&&ctx->engine->delegate){struct ssx3_ui_engine_delegate *d=ctx->engine->delegate;
    if(!d->ops||!d->ops->handle_command)return SSX3_UI_ACTION_UNSUPPORTED;
    if(!d->ops->handle_command(d,screen,c->context_command))return SSX3_UI_ACTION_NOMEM;}}
  else if(c->kind==SSX3_UI_ACTION_CONTEXT_MODE3){if(screen->context)screen->context->state_flags=(uint16_t)((screen->context->state_flags&0xc3ffu)|0x300u);}
  else if(c->kind==SSX3_UI_ACTION_HIDE_AND_MODE6){
   int error=0;
   if(!ssx3_ui_screen_set_active(screen,0,&error)){
    if(screen->context&&screen->context->engine&&!screen->context->engine->native_error)
     screen->context->engine->native_error=error?error:EIO;
    return SSX3_UI_ACTION_INVALID;
   }
   if(screen->context)screen->context->state_flags=(uint16_t)((screen->context->state_flags&0xc6ffu)|0x600u);}
  else if(c->kind==SSX3_UI_ACTION_STOP_AND_MODE7){event->flags&=(uint8_t)~1u;
   if(screen->context)screen->context->state_flags=(uint16_t)((screen->context->state_flags&0xc7ffu)|0x700u);}
  else if(c->kind==SSX3_UI_ACTION_SET_PROPERTIES){struct ssx3_ui_object *o=ssx3_ui_graph_find(graph,c->object_id);
   if(o){ssx3_ui_object_clear_animation(o);o->property_target.ops->set_batch(&o->property_target,c->properties,c->property_count);}}
  else if(c->kind==SSX3_UI_ACTION_BIND_ANIMATION){enum ssx3_ui_bind_result r=ssx3_ui_graph_bind_animation(graph,c->object_id,c->animation_id,c->animation_mode,action->number);
   if(r==SSX3_UI_BIND_NOMEM)return SSX3_UI_ACTION_NOMEM;
   if(r==SSX3_UI_BIND_INVALID)return SSX3_UI_ACTION_INVALID;
  }
  ++*next;
 }
 return SSX3_UI_ACTION_OK;
}

enum ssx3_ui_action_status ssx3_ui_action_tick(const struct ssx3_ui_actions *all,struct ssx3_ui_graph *graph,struct ssx3_ui_events *events,struct ssx3_ui_screen *screen,struct ssx3_ui_event *event,size_t *next)
{
 if(!all||!graph||!events||!screen||!event||!next||*next)return SSX3_UI_ACTION_INVALID;
 uint16_t old=event->current;event->previous=old;
 if(event->end==UINT16_MAX || (event->step>0&&old<event->end) || (event->step<0&&old>event->end))
  event->current=(uint16_t)((uint32_t)old+(int32_t)event->step);
 const struct ssx3_ui_action *action=ssx3_ui_action_by_number(all,old);
 if(!action)return SSX3_UI_ACTION_OK;
 return ssx3_ui_action_run(action,graph,all,events,screen,event,next);
}

void ssx3_ui_event_remove(struct ssx3_ui_events *events,struct ssx3_ui_event *e)
{
 if(e->previous_event)e->previous_event->next=e->next;else events->first=e->next;
 if(e->next)e->next->previous_event=e->previous_event;else events->last=e->previous_event;
 free(e);
}
enum ssx3_ui_action_status ssx3_ui_event_enqueue(struct ssx3_ui_events *events,uint16_t number,int secondary)
{
 if(!events)return SSX3_UI_ACTION_INVALID;
 if(!secondary){for(struct ssx3_ui_event *e=events->first;e;e=e->next)if(e->flags&2u){ssx3_ui_event_remove(events,e);break;}}
 struct ssx3_ui_event *e=malloc(sizeof *e);if(!e)return SSX3_UI_ACTION_NOMEM;
 *e=(struct ssx3_ui_event){.previous_event=events->last,.current=number,.previous=UINT16_MAX,.end=UINT16_MAX,
  .step=1,.flags=(uint8_t)(secondary?1u:3u)};
 if(events->last)events->last->next=e;else events->first=e;events->last=e;return SSX3_UI_ACTION_OK;
}
void ssx3_ui_events_close(struct ssx3_ui_events *events)
{if(!events)return;while(events->first)ssx3_ui_event_remove(events,events->first);}
