#include "scripts/runtime/script_scope.h"
#include "audio/process/sound_cancel_outcome.h"
#include "scripts/runtime/script_curve_value.h"
#include "scripts/runtime/script_event_value.h"
#include "scripts/runtime/script_pulse_value.h"
#include "scripts/runtime/script_program_asset.h"
#include "scripts/runtime/script_observer.h"
#include "scripts/runtime/script_runtime.h"
#include <errno.h>
#include <string.h>
struct ssx3_native_script_local {
 unsigned kind;
 struct ssx3_native_script_curve_asset curve_asset;
 struct ssx3_native_script_curve_value *curve;
 struct ssx3_native_script_event_asset event_asset;
 struct ssx3_native_script_event_value *event;
 struct ssx3_native_script_pulse_asset pulse_asset;
 struct ssx3_native_script_pulse_value *pulse;
 unsigned borrowed_asset;
};
static uint16_t word(const unsigned char *p){return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static int ssx3_native_script_scope_open_curves_owner(struct ssx3_native_script_scope *scope,
 struct ssx3_native_script_arena *arena,const void *records,size_t bytes,uint8_t count,
 int has_real_observer,int *error)
{
 if(!scope||scope->arena||!arena||(!records&&count)||!error)return 0;*error=0;
 /* F2700/F3810 dispatch an actual observer; that path remains unadmitted
  * until its real owner is connected. Never report it as a successful call. */
 if(has_real_observer){*error=ENOTSUP;return 0;}
 scope->arena=arena;scope->script_id=-1;scope->count=count;
 if(count){
  if(!ssx3_native_script_arena_allocate_native(arena,(uint32_t)count*4u,
      (size_t)count*sizeof *scope->locals,&scope->locals_storage,error))return 0;
  scope->locals=scope->locals_storage.bytes;
  memset(scope->locals,0,(size_t)count*sizeof *scope->locals);
 }
 const unsigned char *source=records;size_t at=0;
 for(size_t i=0;i<count;i++){
  if(at>bytes||bytes-at<4){*error=EINVAL;return 0;}
  uint16_t kind=word(source+at),length=word(source+at+2);at+=4;
  if(length>bytes-at){*error=EINVAL;return 0;}
  if(kind>3){*error=ENOTSUP;return 0;}
  struct ssx3_native_script_local *local=&scope->locals[i];local->kind=kind;
  unsigned char animated=0;
  if(kind==0){
   if(!ssx3_native_script_curve_asset_open(&local->curve_asset,source+at,length,error))return 0;
   scope->constructed=i+1;
   if(!ssx3_native_script_curve_create(arena,&local->curve_asset,scope,&local->curve,&animated,error))return 0;
  }else if(kind<3){
   if(!ssx3_native_script_event_asset_open(&local->event_asset,source+at,length,kind,error))return 0;
   scope->constructed=i+1;
   if(!ssx3_native_script_event_create(arena,&local->event_asset,&local->event,&animated,&scope->changed,error))return 0;
  }else{
   if(!ssx3_native_script_pulse_asset_open(&local->pulse_asset,source+at,length,error))return 0;
   scope->constructed=i+1;
   if(!ssx3_native_script_pulse_create(arena,&local->pulse_asset,&local->pulse,&animated,&scope->changed,error))return 0;
  }
  scope->animated=(unsigned char)(scope->animated||animated);
  at+=length;
 }
 scope->active=1;return 1;
}
int ssx3_native_script_scope_open_curves(struct ssx3_native_script_scope *scope,struct ssx3_native_script_arena *arena,const void *records,size_t bytes,uint8_t count,int has_real_observer,int *error)
{
 if(!scope||!error)return 0;int empty=scope->arena==NULL;int ok=ssx3_native_script_scope_open_curves_owner(scope,arena,records,bytes,count,has_real_observer,error);
 if(!ok&&empty&&scope->arena){if(!*error)*error=EIO;scope->native_error=*error;}return ok;
}

static int ssx3_native_script_scope_open_program_owner(struct ssx3_native_script_scope *scope,struct ssx3_native_script_arena *arena,struct ssx3_script_program_command *command,int has_real_observer,int *error)
{
 if(!scope||scope->arena||!arena||!command||!error)return 0;*error=0;
 if(has_real_observer){*error=ENOTSUP;return 0;}
 scope->arena=arena;scope->command=command;scope->script_id=-1;scope->count=command->local_count;
 if(scope->count){
  if(!ssx3_native_script_arena_allocate_native(arena,(uint32_t)scope->count*4u,scope->count*sizeof *scope->locals,&scope->locals_storage,error))return 0;
  scope->locals=scope->locals_storage.bytes;memset(scope->locals,0,scope->count*sizeof *scope->locals);
 }
 for(size_t i=0;i<scope->count;i++){
  struct ssx3_script_program_local *source=&command->locals[i];
  if(!ssx3_script_program_local_prepare(source,error))return 0;
  struct ssx3_native_script_local *local=&scope->locals[i];local->kind=source->kind;local->borrowed_asset=1;scope->constructed=i+1;
  unsigned char animated=0;int ok;
  if(source->kind==0)ok=ssx3_native_script_curve_create(arena,&source->value.curve,scope,&local->curve,&animated,error);
  else if(source->kind<3)ok=ssx3_native_script_event_create(arena,&source->value.event,&local->event,&animated,&scope->changed,error);
  else ok=ssx3_native_script_pulse_create(arena,&source->value.pulse,&local->pulse,&animated,&scope->changed,error);
  if(!ok)return 0;scope->animated=(unsigned char)(scope->animated||animated);
 }
 scope->active=1;return 1;
}
static int fail_scope(struct ssx3_native_script_scope *scope,int *error)
{
 if(!*error)*error=EIO;
 scope->native_error=*error;return 0;
}
static int notify(struct ssx3_native_script_scope *scope,float time,float elapsed,
 uint32_t changed,int *error)
{
 scope->dispatching=1;
 for(unsigned stage=0;stage<2;stage++){
  struct ssx3_native_script_handler *h=scope->observer;
  if(!h||(!stage&&!changed))continue;
  if(h->join_busy){*error=EBUSY;goto failed;}
  if((!stage&&!h->ops->update)||(stage&&!h->ops->finish)){*error=ENOTSUP;goto failed;}
  h->join_busy=1;
  int okay=stage?h->ops->finish(h,scope,time,elapsed,changed,error):
                  h->ops->update(h,scope,time,changed,error);
  h->join_busy=0;
  if(!okay)goto failed;
 }
 scope->dispatching=0;return 1;
failed:
 scope->dispatching=0;return fail_scope(scope,error);
}
int32_t ssx3_native_script_scope_next_boundary(const struct ssx3_native_script_scope *scope)
{
 int32_t next=-1;
 for(size_t i=0;i<scope->constructed;i++){
  const struct ssx3_native_script_local *local=&scope->locals[i];
  /* Curve's F1BB0 next-boundary method always returns -1. */
  int32_t current=local->kind==0?-1:local->kind<3?
   ssx3_native_script_event_next_boundary(local->event):ssx3_native_script_pulse_next_boundary(local->pulse);
  if(current>=0&&(next<0||current<next))next=current;
 }
 return next;
}
int ssx3_native_script_scope_open_program(struct ssx3_native_script_scope *scope,struct ssx3_native_script_arena *arena,struct ssx3_script_program_command *command,int has_real_observer,int *error)
{
 if(!scope||!error)return 0;int empty=scope->arena==NULL;int ok=ssx3_native_script_scope_open_program_owner(scope,arena,command,has_real_observer,error);
 if(!ok&&empty&&scope->arena){if(!*error)*error=EIO;scope->native_error=*error;}return ok;
}

int ssx3_native_script_scope_update_values(struct ssx3_native_script_scope *scope,float time,float elapsed,unsigned char *result,uint32_t *changes,int *error)
{
 if(!scope||!scope->active||!result||!changes||!error)return 0;*error=0;*changes=0;
 if(scope->dispatching||scope->closing||(scope->task&&scope->task->retiring)){*error=EBUSY;return 0;}
 if(scope->native_error){*error=scope->native_error;return 0;}
 unsigned char animated=0;uint32_t changed=0;
 for(size_t i=0;i<scope->constructed;i++){
  struct ssx3_native_script_local *local=&scope->locals[i];unsigned char current;
  if(local->kind==0)current=ssx3_native_script_curve_update(local->curve,time);
  else if(local->kind<3){
   if(!ssx3_native_script_event_update(local->event,time,elapsed,&changed,&current,error)){
    *changes=changed;return fail_scope(scope,error);
   }
  }else if(!ssx3_native_script_pulse_update(local->pulse,time,&changed,&current,error)){
   *changes=changed;return fail_scope(scope,error);
  }
  animated=(unsigned char)(animated||current);
 }
 *changes=changed;*result=animated;
 return notify(scope,time,elapsed,changed,error);
}
static void read_value(const struct ssx3_native_script_local *local,struct ssx3_native_script_value_view *view)
{
 *view=(struct ssx3_native_script_value_view){.kind=local->kind};
 if(local->kind==0){
  view->current.scalar=*ssx3_native_script_curve_current(local->curve);
  view->extra.curve_extra=ssx3_native_script_curve_extra(local->curve);
 }else if(local->kind<3){
  view->current.count=*ssx3_native_script_event_active_count(local->event);
  view->extra.events=ssx3_native_script_event_active(local->event);
 }else{
  size_t count=0;view->extra.pulses=ssx3_native_script_pulse_items(local->pulse,&count);
  view->current.count=(uint32_t)count;
 }
}
void ssx3_native_script_scope_first_value(const struct ssx3_native_script_scope *scope,
 struct ssx3_native_script_value_view *view)
{read_value(&scope->locals[0],view);}
int ssx3_native_script_scope_read_values(const struct ssx3_native_script_scope *scope,
 struct ssx3_native_script_value_view *out,size_t count)
{
 if(!scope||(!out&&count)||!scope->active||count>scope->constructed)return EINVAL;
 for(size_t i=0;i<count;i++)read_value(&scope->locals[i],&out[i]);
 return 0;
}

/* F2180 retains the selected handler and value objects while each value
 * resets its internal backing and initializes from the same authored record. */
int ssx3_native_script_scope_reset(struct ssx3_native_script_scope *scope,unsigned char *result,int *error)
{
 if(!scope||!result||!error)return 0;*error=0;
 if(!scope->active){*result=0;return 1;}
 if(scope->dispatching||scope->closing||(scope->task&&scope->task->retiring)){*error=EBUSY;return 0;}
 if(scope->native_error){*error=scope->native_error;return 0;}
 unsigned char animated=0;uint32_t changed=0;
 for(size_t i=0;i<scope->constructed;i++){
  struct ssx3_native_script_local *local=&scope->locals[i];unsigned char current=0;int ok;
  if(local->kind==0)ok=ssx3_native_script_curve_reset(local->curve,&current,error);
  else if(local->kind<3)ok=ssx3_native_script_event_reset(local->event,&current,&changed,error);
  else ok=ssx3_native_script_pulse_reset(local->pulse,&current,&changed,error);
  if(!ok)return fail_scope(scope,error);animated=(unsigned char)(animated||current);
 }
 *result=animated;return notify(scope,0.0f,0.0f,changed,error);
}
int ssx3_native_script_scope_flush(struct ssx3_native_script_scope *scope,unsigned char *animated,int *error)
{
 if(!scope||!animated||!error)return 0;*error=0;
 if(scope->dispatching||scope->closing||(scope->task&&scope->task->retiring)){*error=EBUSY;return 0;}
 if(scope->native_error){*error=scope->native_error;return 0;}
 /* F1CA0 sends literal zero time and elapsed, before clearing its mask. */
 if(!notify(scope,0.0f,0.0f,scope->changed,error))return 0;
 *animated=scope->animated;
 scope->animated=0;scope->changed=0;scope->pending_notification=0;return 1;
}
static int close_curves(struct ssx3_native_script_scope *scope,int retiring,int *error,struct ssx3_sound_cancel_outcome *out)
{
 if(!scope||!error)return 0;*error=0;
 if(!scope->arena){if(scope->observer||scope->locals||scope->locals_storage.chunk||scope->constructed){*error=EINVAL;return 0;}
  *out=(struct ssx3_sound_cancel_outcome){1,scope->native_error?scope->native_error:scope->close_operation_error,scope->close_cleanup_error};memset(scope,0,sizeof *scope);return 1;}
 if(scope->dispatching){*error=EBUSY;return 0;}
 if(retiring){if(!scope->task||!scope->task->retiring){*error=EINVAL;return 0;}}
 else if(scope->task&&scope->task->retiring){*error=EBUSY;return 0;}
 scope->closing=1;if(scope->native_error&&!scope->close_operation_error)scope->close_operation_error=scope->native_error;
 if(scope->observer){struct ssx3_sound_cancel_outcome child={0};
  *error=retiring?ssx3_native_script_observer_detach_retiring_continue(scope->observer_registry,scope->observer,&child):
   ssx3_native_script_observer_detach_continue(scope->observer_registry,scope->observer,&child);
  if(child.operation_error&&!scope->close_operation_error)scope->close_operation_error=child.operation_error;
  if(child.cleanup_error&&!scope->close_cleanup_error)scope->close_cleanup_error=child.cleanup_error;
  if(!child.completed)return 0;*error=0;
 }
 /* F20A0 resets/releases each live value in source order. The constructed
  * count retains successful partial work on a native failure. */
 for(size_t i=0;i<scope->constructed;i++){
  struct ssx3_native_script_local *local=&scope->locals[i];
  if(local->kind==0){
   if(local->curve&&!ssx3_native_script_curve_destroy(&local->curve)){*error=EBUSY;return 0;}
   if(!local->borrowed_asset&&!ssx3_native_script_curve_asset_close(&local->curve_asset)){*error=EBUSY;return 0;}
  }else if(local->kind<3){
   if(local->event&&!ssx3_native_script_event_destroy(&local->event)){*error=EBUSY;return 0;}
   if(!local->borrowed_asset&&!ssx3_native_script_event_asset_close(&local->event_asset)){*error=EBUSY;return 0;}
  }else{
   if(local->pulse&&!ssx3_native_script_pulse_destroy(&local->pulse)){*error=EBUSY;return 0;}
   if(!local->borrowed_asset&&!ssx3_native_script_pulse_asset_close(&local->pulse_asset)){*error=EBUSY;return 0;}
  }
 }
 if(scope->locals_storage.chunk&&!ssx3_native_script_arena_release(scope->arena,&scope->locals_storage)){*error=EBUSY;return 0;}
 *out=(struct ssx3_sound_cancel_outcome){1,scope->close_operation_error,scope->close_cleanup_error};
 *scope=(struct ssx3_native_script_scope){0};return 1;
}

static int scope_close_continue(struct ssx3_native_script_scope *scope,int retiring,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;memset(out,0,sizeof *out);int e=0,done=close_curves(scope,retiring,&e,out);
 if(done)return out->cleanup_error;
 if(scope){out->operation_error=scope->close_operation_error?scope->close_operation_error:scope->native_error;out->cleanup_error=scope->close_cleanup_error;}
 return e?e:EBUSY;
}
int ssx3_native_script_scope_close_retiring_continue(struct ssx3_native_script_scope *scope,struct ssx3_sound_cancel_outcome *out)
{return scope_close_continue(scope,1,out);}
int ssx3_native_script_scope_close_curves_continue(struct ssx3_native_script_scope *scope,struct ssx3_sound_cancel_outcome *out)
{return scope_close_continue(scope,0,out);}
int ssx3_native_script_scope_close_retiring(struct ssx3_native_script_scope *scope,int *error)
{
 if(!error)return 0;struct ssx3_sound_cancel_outcome out={0};int e=scope_close_continue(scope,1,&out);
 *error=out.completed&&out.operation_error?out.operation_error:e;return out.completed&&!*error;
}
int ssx3_native_script_scope_close_curves(struct ssx3_native_script_scope *scope,int *error)
{
 if(!error)return 0;struct ssx3_sound_cancel_outcome out={0};int e=scope_close_continue(scope,0,&out);
 *error=out.completed&&out.operation_error?out.operation_error:e;return out.completed&&!*error;
}
