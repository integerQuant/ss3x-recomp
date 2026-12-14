#define _POSIX_C_SOURCE 200809L
#include "platform/common/time.h"
#include "platform/common/video_settings.h"
#include "platform/common/video_capabilities.h"
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
struct ssx3_host_video_settings {
 struct ssx3_host_video_settings **owner;
 pthread_t thread;pthread_mutex_t mutex;
 struct ssx3_host_video_backend backend;
 struct ssx3_host_video_snapshot value;
 struct ssx3_host_video_preferences requested,recovery_target;
 struct ssx3_host_video_capabilities capabilities;
 uint64_t deadline,baseline,next_refresh;
 unsigned started,keep,revert,stopping,cold_restore,recovery_prepared,refresh_requested;
};
static int milliseconds(uint64_t *out)
{
 struct timespec now;int clock_error=ssx3_host_monotonic(&now);if(clock_error)return clock_error;
 if(now.tv_sec<0||(uint64_t)now.tv_sec>(UINT64_MAX-16000u)/1000u)return EOVERFLOW;
 *out=(uint64_t)now.tv_sec*1000u+(uint64_t)now.tv_nsec/1000000u;return 0;
}
static int same(const struct ssx3_host_video_preferences *a,const struct ssx3_host_video_preferences *b)
{return ssx3_host_video_preferences_equal(a,b);}
static int match(const struct ssx3_host_video_preferences *a,const struct ssx3_host_video_preferences *b)
{
 return a->physics_hz==b->physics_hz&&a->frame_limit==b->frame_limit&&ssx3_host_video_quality_equal(&a->quality,&b->quality)&&a->aspect==b->aspect&&a->render_width==b->render_width&&a->render_height==b->render_height&&a->mode==b->mode&&a->presentation==b->presentation&&a->width==b->width&&a->height==b->height&&a->refresh==b->refresh&&a->format==b->format&&
  a->display.name_hash==b->display.name_hash&&!strncmp(a->display.name,b->display.name,sizeof a->display.name)&&a->display.x==b->display.x&&a->display.y==b->display.y;
}
static int applied_match(const struct ssx3_host_video_preferences *a,const struct ssx3_host_video_preferences *b)
{
 return a->physics_hz==b->physics_hz&&a->frame_limit==b->frame_limit&&ssx3_host_video_quality_equal(&a->quality,&b->quality)&&a->aspect==b->aspect&&a->render_width==b->render_width&&a->render_height==b->render_height&&a->mode==b->mode&&a->presentation==b->presentation&&a->width==b->width&&a->height==b->height&&a->refresh==b->refresh&&a->format==b->format&&
  a->display.name_hash==b->display.name_hash&&!strncmp(a->display.name,b->display.name,sizeof a->display.name);
}
static void applied(struct ssx3_host_video_settings *s,const struct ssx3_host_video_observation *o)
{
 s->value.applied=o->current;s->value.desktop_refresh=o->desktop_refresh;
 s->value.drawable_width=o->drawable_width;s->value.drawable_height=o->drawable_height;
}
static void finish(struct ssx3_host_video_settings *s)
{s->value.phase=s->stopping?SSX3_HOST_VIDEO_CLOSING:SSX3_HOST_VIDEO_IDLE;s->deadline=0;s->started=s->keep=s->revert=s->cold_restore=s->recovery_prepared=0;}
static void revert_begin(struct ssx3_host_video_settings *s)
{s->value.phase=SSX3_HOST_VIDEO_REVERTING;s->recovery_prepared=0;s->started=0;s->keep=0;}
static int lock(struct ssx3_host_video_settings *s)
{return !s||!s->owner||*s->owner!=s?EINVAL:pthread_mutex_lock(&s->mutex);}
static int unlock(struct ssx3_host_video_settings *s,int e)
{int other=pthread_mutex_unlock(&s->mutex);return e?e:other;}
static int caps_equal(const struct ssx3_host_video_capabilities *a,const struct ssx3_host_video_capabilities *b)
{
 if(a->max_anisotropy!=b->max_anisotropy||a->max_mip_bias_quarters!=b->max_mip_bias_quarters||a->display_count!=b->display_count||a->presentation_mask!=b->presentation_mask||a->antialiasing_mask!=b->antialiasing_mask||a->render_max_width!=b->render_max_width||a->render_max_height!=b->render_max_height)return 0;
 for(size_t i=0;i<a->display_count;i++){
  const struct ssx3_host_video_display *x=&a->displays[i],*y=&b->displays[i];
  if(strcmp(x->name,y->name)||x->bounds.x!=y->bounds.x||x->bounds.y!=y->bounds.y||x->bounds.width!=y->bounds.width||x->bounds.height!=y->bounds.height||
     x->usable.x!=y->usable.x||x->usable.y!=y->usable.y||x->usable.width!=y->usable.width||x->usable.height!=y->usable.height||x->mode_count!=y->mode_count)return 0;
  const struct ssx3_host_video_mode *xm=&x->desktop,*ym=&y->desktop;
  if(xm->format!=ym->format||xm->width!=ym->width||xm->height!=ym->height||xm->refresh!=ym->refresh)return 0;
  xm=&x->current;ym=&y->current;
  if(xm->format!=ym->format||xm->width!=ym->width||xm->height!=ym->height||xm->refresh!=ym->refresh)return 0;
  for(size_t j=0;j<x->mode_count;j++){xm=&x->modes[j];ym=&y->modes[j];if(xm->format!=ym->format||xm->width!=ym->width||xm->height!=ym->height||xm->refresh!=ym->refresh)return 0;}
 }
 return 1;
}
static int refresh(struct ssx3_host_video_settings *s)
{
 struct ssx3_host_video_capabilities next={0};int result=s->backend.capabilities(s->backend.context,&next);
 int e=lock(s);if(e){ssx3_host_video_capabilities_clear(&next);return e;}
 s->value.capabilities_error=result;
 struct ssx3_host_video_capabilities old={0};
 if(!result&&!caps_equal(&s->capabilities,&next)){
  if(s->value.capabilities_generation==UINT64_MAX){result=s->value.capabilities_error=EOVERFLOW;}
  else{old=s->capabilities;s->capabilities=next;memset(&next,0,sizeof next);++s->value.capabilities_generation;}
 }
 e=unlock(s,0);ssx3_host_video_capabilities_clear(&old);ssx3_host_video_capabilities_clear(&next);return e?e:result;
}
static int prepare(struct ssx3_host_video_settings *s,struct ssx3_host_video_preferences *target,int recovering,const struct ssx3_host_video_observation *current)
{
 int e=refresh(s);if(e)return e;e=lock(s);if(e)return e;
 if(!target->display.name_hash&&current){
  size_t index=0;e=ssx3_host_video_capabilities_resolve_display(&s->capabilities,&current->current.display,&index);
  if(!e)e=ssx3_host_video_capabilities_bind_display(target,&s->capabilities,index);
 }else e=0;
 if(!e)e=ssx3_host_video_capabilities_validate_request(&s->capabilities,target);
 if(!e&&!(s->capabilities.antialiasing_mask&(UINT32_C(1)<<(unsigned)target->quality.antialiasing)))e=ENOTSUP;
 if(!e&&!(s->capabilities.presentation_mask&(UINT32_C(1)<<target->presentation)))e=ENOTSUP;
 uint32_t render_width=0,render_height=0;if(!e)e=ssx3_host_video_render_extent(target,&render_width,&render_height);
 if(!e&&(render_width>s->capabilities.render_max_width||render_height>s->capabilities.render_max_height))e=ERANGE;
 if(e&&recovering&&s->capabilities.display_count){
  size_t index=0;
  if(current)ssx3_host_video_capabilities_resolve_display(&s->capabilities,&current->current.display,&index);
  ssx3_host_video_preferences_defaults_geometry(target,640,480);target->window_positioned=0;
  const struct ssx3_host_video_display *d=&s->capabilities.displays[index];
  if(d->usable.width>0&&(uint32_t)d->usable.width<target->width)target->width=target->window_width=(uint32_t)d->usable.width;
  if(d->usable.height>0&&(uint32_t)d->usable.height<target->height)target->height=target->window_height=(uint32_t)d->usable.height;
  e=ssx3_host_video_capabilities_bind_display(target,&s->capabilities,index);
  if(!e)e=ssx3_host_video_capabilities_validate_request(&s->capabilities,target);
  if(!e&&!(s->capabilities.antialiasing_mask&(UINT32_C(1)<<(unsigned)target->quality.antialiasing)))e=ENOTSUP;
  if(!e&&!(s->capabilities.presentation_mask&(UINT32_C(1)<<target->presentation)))e=ENOTSUP;
  if(!e)e=ssx3_host_video_render_extent(target,&render_width,&render_height);
  if(!e&&(render_width>s->capabilities.render_max_width||render_height>s->capabilities.render_max_height))e=ERANGE;
  if(!e)s->value.recovery_fallback=1;
 }
 return unlock(s,e);
}
int ssx3_host_video_settings_create(struct ssx3_host_video_settings **out,const struct ssx3_host_video_backend *backend)
{
 if(!out||*out||!backend||!backend->observe||!backend->apply||!backend->cancel||!backend->capabilities)return EINVAL;
 struct ssx3_host_video_observation o={0};int e=backend->observe(backend->context,&o);if(e)return e;
 e=ssx3_host_video_preferences_validate(&o.current);if(e)return e;if(o.closing||o.resize_pending)return EBUSY;
 struct ssx3_host_video_settings *s=calloc(1,sizeof *s);if(!s)return ENOMEM;
 e=pthread_mutex_init(&s->mutex,NULL);if(e){free(s);return e;}
 s->owner=out;s->thread=pthread_self();s->backend=*backend;s->refresh_requested=1;
 s->value.edited=s->value.applied=s->value.confirmed=o.current;applied(s,&o);*out=s;return 0;
}
int ssx3_host_video_settings_edit(struct ssx3_host_video_settings *s,const struct ssx3_host_video_preferences *p)
{
 int e=ssx3_host_video_preferences_validate(p);if(e)return e;e=lock(s);if(e)return e;
 if(s->value.phase!=SSX3_HOST_VIDEO_IDLE)return unlock(s,EBUSY);s->value.edited=*p;return unlock(s,0);
}
int ssx3_host_video_settings_apply(struct ssx3_host_video_settings *s,uint64_t *generation)
{
 if(!generation)return EINVAL;int e=lock(s);if(e)return e;
 if(s->value.phase!=SSX3_HOST_VIDEO_IDLE)return unlock(s,EBUSY);if(s->value.generation==UINT64_MAX)return unlock(s,EOVERFLOW);
 s->requested=s->value.edited;s->value.phase=SSX3_HOST_VIDEO_APPLYING;
 s->value.operation_error=s->value.recovery_error=s->value.persistence_error=s->value.last_recovery_error=0;s->value.recovery_fallback=s->value.persistence_committed=0;
 s->keep=s->revert=s->started=s->recovery_prepared=s->cold_restore=0;s->deadline=0;
 *generation=++s->value.generation;return unlock(s,0);
}
int ssx3_host_video_settings_restore(struct ssx3_host_video_settings *s,const struct ssx3_host_video_preferences *p)
{
 if(!s||!pthread_equal(s->thread,pthread_self()))return EPERM;int e=ssx3_host_video_settings_edit(s,p);if(e)return e;
 uint64_t generation;e=ssx3_host_video_settings_apply(s,&generation);if(e)return e;e=lock(s);if(e)return e;s->cold_restore=1;return unlock(s,0);
}
int ssx3_host_video_settings_keep(struct ssx3_host_video_settings *s,uint64_t generation)
{
 uint64_t now;int e=milliseconds(&now);if(e)return e;e=lock(s);if(e)return e;
 if(generation!=s->value.generation)return unlock(s,ESTALE);if(s->value.phase!=SSX3_HOST_VIDEO_CONFIRM)return unlock(s,EBUSY);
 if(now>=s->deadline){s->revert=1;if(!s->value.operation_error)s->value.operation_error=ETIMEDOUT;return unlock(s,ETIMEDOUT);}
 if(s->revert)return unlock(s,ECANCELED);s->keep=1;return unlock(s,0);
}
int ssx3_host_video_settings_revert(struct ssx3_host_video_settings *s,uint64_t generation)
{
 int e=lock(s);if(e)return e;if(generation!=s->value.generation)return unlock(s,ESTALE);
 if(s->value.phase==SSX3_HOST_VIDEO_IDLE){s->value.edited=s->value.confirmed;return unlock(s,0);}
 if(s->value.phase==SSX3_HOST_VIDEO_SAVING||s->value.phase==SSX3_HOST_VIDEO_CLOSING)return unlock(s,EBUSY);
 s->revert=1;s->keep=0;return unlock(s,0);
}
int ssx3_host_video_settings_snapshot(struct ssx3_host_video_settings *s,struct ssx3_host_video_snapshot *out)
{
 if(!out)return EINVAL;uint64_t now;int e=milliseconds(&now);if(e)return e;e=lock(s);if(e)return e;*out=s->value;
 out->dirty=!same(&out->edited,&out->applied);out->remaining_ms=0;
 if((out->phase==SSX3_HOST_VIDEO_CONFIRM||out->phase==SSX3_HOST_VIDEO_WAIT_PRESENT)&&s->deadline>now)out->remaining_ms=s->deadline-now;
 return unlock(s,0);
}
int ssx3_host_video_settings_refresh_capabilities(struct ssx3_host_video_settings *s)
{int e=lock(s);if(e)return e;if(s->value.phase==SSX3_HOST_VIDEO_CLOSING)return unlock(s,ECANCELED);s->refresh_requested=1;return unlock(s,0);}
int ssx3_host_video_settings_capabilities(struct ssx3_host_video_settings *s,struct ssx3_host_video_capabilities *out,uint64_t *generation)
{
 if(!out||!generation)return EINVAL;int e=lock(s);if(e)return e;
 if(!s->capabilities.display_count)return unlock(s,s->value.capabilities_error?s->value.capabilities_error:ENODATA);
 e=ssx3_host_video_capabilities_clone(out,&s->capabilities);if(!e)*generation=s->value.capabilities_generation;return unlock(s,e);
}
int ssx3_host_video_settings_pump(struct ssx3_host_video_settings *s)
{
 if(!s||!pthread_equal(s->thread,pthread_self()))return EPERM;
 uint64_t now;int e=milliseconds(&now);if(e)return e;e=lock(s);if(e)return e;
 if(s->value.phase==SSX3_HOST_VIDEO_CLOSING)return unlock(s,0);
 int update=s->refresh_requested||((s->value.phase==SSX3_HOST_VIDEO_CONFIRM||s->value.phase==SSX3_HOST_VIDEO_WAIT_PRESENT||s->value.phase==SSX3_HOST_VIDEO_RECOVERY_PRESENT)&&now>=s->next_refresh);
 if(update){s->refresh_requested=0;s->next_refresh=now+1000u;}e=unlock(s,0);if(e)return e;if(update)(void)refresh(s);
 struct ssx3_host_video_observation o={0};int observed=s->backend.observe(s->backend.context,&o);
 e=lock(s);if(e)return e;enum ssx3_host_video_phase phase=s->value.phase;
 if(!observed&&o.closing){s->value.phase=SSX3_HOST_VIDEO_CLOSING;s->keep=0;return unlock(s,0);}
 if(observed&&(phase==SSX3_HOST_VIDEO_IDLE||phase==SSX3_HOST_VIDEO_CONFIRM||phase==SSX3_HOST_VIDEO_WAIT_PRESENT||phase==SSX3_HOST_VIDEO_RECOVERY_PRESENT)){
  if(observed==EAGAIN||observed==EBUSY)return unlock(s,0);
  if(!s->value.operation_error)s->value.operation_error=observed;
  if(phase!=SSX3_HOST_VIDEO_IDLE)revert_begin(s);return unlock(s,0);
 }
 if(phase==SSX3_HOST_VIDEO_IDLE){
  if(!o.resize_pending){unsigned dirty=!same(&s->value.edited,&s->value.applied);applied(s,&o);
   if(o.presented)s->value.confirmed=s->value.applied;if(!dirty)s->value.edited=s->value.applied;}
  return unlock(s,0);
 }
 if(phase==SSX3_HOST_VIDEO_CONFIRM){
  if(!match(&o.current,&s->requested)){s->revert=1;if(!s->value.operation_error)s->value.operation_error=ENODEV;}
  if(s->revert||now>=s->deadline){if(!s->revert&&!s->value.operation_error)s->value.operation_error=ETIMEDOUT;revert_begin(s);phase=s->value.phase;}
  else if(s->keep&&!o.minimized){
   struct ssx3_host_video_preferences kept=o.current;s->value.phase=SSX3_HOST_VIDEO_SAVING;e=unlock(s,0);if(e)return e;
   unsigned committed=0;int saved=ssx3_host_video_preferences_save(&kept,&committed);e=lock(s);if(e)return e;
   s->value.applied=s->value.confirmed=s->value.edited=kept;s->value.persistence_error=saved;s->value.persistence_committed=committed;finish(s);return unlock(s,0);
  }else{s->keep=0;return unlock(s,0);}
 }
 if(phase==SSX3_HOST_VIDEO_RECOVERY_PRESENT){
  if(!o.resize_pending&&!o.minimized&&!match(&o.current,&s->recovery_target)){
   s->value.recovery_error=ENODEV;revert_begin(s);return unlock(s,0);
  }
  if(s->deadline&&now>=s->deadline&&!s->value.recovery_error)s->value.recovery_error=ETIMEDOUT;
  if(!o.resize_pending&&!o.minimized&&o.presented&&match(&o.current,&s->recovery_target)&&o.publication>s->baseline){
   applied(s,&o);s->value.confirmed=s->value.edited=s->value.applied;
   s->value.last_recovery_error=s->value.recovery_error;s->value.recovery_error=0;finish(s);
  }
  return unlock(s,0);
 }
 if((phase==SSX3_HOST_VIDEO_APPLYING||phase==SSX3_HOST_VIDEO_WAIT_PRESENT)&&s->deadline&&now>=s->deadline){s->revert=1;if(!s->value.operation_error)s->value.operation_error=ETIMEDOUT;}
 if(phase==SSX3_HOST_VIDEO_APPLYING&&s->cold_restore&&!s->started&&!observed&&!o.render_ready&&
  (s->requested.render_width!=o.current.render_width||s->requested.render_height!=o.current.render_height||s->requested.quality.antialiasing!=o.current.quality.antialiasing))return unlock(s,0);
 if(phase==SSX3_HOST_VIDEO_APPLYING&&!s->deadline)s->deadline=now+15000u;
 if(phase==SSX3_HOST_VIDEO_WAIT_PRESENT&&s->revert){revert_begin(s);phase=s->value.phase;}
 if(!observed&&!o.resize_pending&&(s->stopping||(phase==SSX3_HOST_VIDEO_APPLYING&&s->revert))){
  e=unlock(s,0);if(e)return e;int cancelled=s->backend.cancel(s->backend.context);e=lock(s);if(e)return e;
  if(cancelled==EAGAIN||cancelled==EBUSY)return unlock(s,0);if(cancelled){s->value.recovery_error=cancelled;return unlock(s,0);}applied(s,&o);
  if(s->stopping||match(&s->value.applied,&s->value.confirmed)){if(!s->stopping)s->value.edited=s->value.confirmed;s->value.last_recovery_error=s->value.recovery_error;s->value.recovery_error=0;finish(s);}else revert_begin(s);return unlock(s,0);
 }
 if(phase==SSX3_HOST_VIDEO_WAIT_PRESENT){
  if(!match(&o.current,&s->requested)){if(!s->value.operation_error)s->value.operation_error=ENODEV;revert_begin(s);return unlock(s,0);}
  if(!o.resize_pending&&!o.minimized&&o.presented&&o.publication>s->baseline){
   applied(s,&o);if(s->cold_restore){s->value.confirmed=s->value.edited=s->value.applied;finish(s);}
   else{s->value.phase=SSX3_HOST_VIDEO_CONFIRM;s->deadline=now+15000u;}
  }
  return unlock(s,0);
 }
 if(phase!=SSX3_HOST_VIDEO_APPLYING&&phase!=SSX3_HOST_VIDEO_REVERTING)return unlock(s,0);
 if(!s->started){
  if(observed||o.resize_pending)return unlock(s,0);
  struct ssx3_host_video_preferences target=phase==SSX3_HOST_VIDEO_REVERTING?s->value.confirmed:s->requested;
  applied(s,&o);if(phase==SSX3_HOST_VIDEO_APPLYING&&o.presented)s->value.confirmed=s->value.applied;
  e=unlock(s,0);if(e)return e;int prepared=prepare(s,&target,phase==SSX3_HOST_VIDEO_REVERTING,&o);e=lock(s);if(e)return e;
  if(prepared==EAGAIN||prepared==EBUSY)return unlock(s,0);
  if(prepared){if(phase==SSX3_HOST_VIDEO_REVERTING)s->value.recovery_error=prepared;else {s->value.operation_error=prepared;finish(s);}return unlock(s,0);}
  if(s->stopping){finish(s);return unlock(s,0);}
  if(phase==SSX3_HOST_VIDEO_APPLYING&&s->revert){if(match(&s->value.applied,&s->value.confirmed)){s->value.edited=s->value.confirmed;finish(s);}else revert_begin(s);return unlock(s,0);}
  if(phase==SSX3_HOST_VIDEO_REVERTING)s->recovery_target=target;else s->requested=target;s->started=1;
 }
 struct ssx3_host_video_preferences target=phase==SSX3_HOST_VIDEO_REVERTING?s->recovery_target:s->requested;e=unlock(s,0);if(e)return e;
 unsigned restored=0;int result=s->backend.apply(s->backend.context,&target,&restored);if(result==EAGAIN||result==EBUSY)return 0;
 struct ssx3_host_video_observation after={0};int after_error=s->backend.observe(s->backend.context,&after);
 if(!after_error&&!after.resize_pending){int cancelled=s->backend.cancel(s->backend.context);if(cancelled&&!result)result=cancelled;}
 e=lock(s);if(e)return e;
 if(!after_error&&after.closing){s->value.phase=SSX3_HOST_VIDEO_CLOSING;return unlock(s,0);}
 if(s->stopping&&!after_error&&!after.resize_pending){finish(s);return unlock(s,0);}
 if(!after_error&&after.recovered_fallback&&!after.resize_pending){
  applied(s,&after);s->value.recovery_fallback=1;if(!s->value.operation_error)s->value.operation_error=ENODEV;
  s->recovery_target=after.current;s->baseline=after.publication;s->value.phase=SSX3_HOST_VIDEO_RECOVERY_PRESENT;s->deadline=now+15000u;return unlock(s,0);
 }
 if(result||restored||after_error){
  int cause=result?result:after_error?after_error:EIO;
  if(phase==SSX3_HOST_VIDEO_REVERTING){s->value.recovery_error=cause;return unlock(s,0);}
  if(!s->value.operation_error)s->value.operation_error=cause;
  if(after_error||after.resize_pending){s->revert=1;return unlock(s,0);}
  applied(s,&after);if(match(&s->value.applied,&s->value.confirmed)){if(s->revert)s->value.edited=s->value.confirmed;s->value.last_recovery_error=s->value.recovery_error;s->value.recovery_error=0;finish(s);}else revert_begin(s);return unlock(s,0);
 }
 applied(s,&after);
 if(after.resize_pending){s->value.recovery_error=EIO;return unlock(s,0);}
 if(phase==SSX3_HOST_VIDEO_REVERTING){
  if(applied_match(&after.current,&s->recovery_target)){
   s->recovery_target=after.current;
   if(s->value.recovery_fallback){s->baseline=after.publication;s->value.phase=SSX3_HOST_VIDEO_RECOVERY_PRESENT;s->deadline=now+15000u;}
   else{s->value.edited=s->value.confirmed=after.current;s->value.last_recovery_error=s->value.recovery_error;s->value.recovery_error=0;finish(s);}
  }else s->value.recovery_error=EIO;return unlock(s,0);
 }
 if(!applied_match(&after.current,&s->requested)){if(!s->value.operation_error)s->value.operation_error=EIO;revert_begin(s);return unlock(s,0);}
 s->requested=after.current;s->baseline=after.publication;
 if(s->revert)revert_begin(s);else s->value.phase=SSX3_HOST_VIDEO_WAIT_PRESENT;return unlock(s,0);
}
int ssx3_host_video_settings_stop(struct ssx3_host_video_settings *s)
{
 if(!s||!pthread_equal(s->thread,pthread_self()))return EPERM;int e=lock(s);if(e)return e;s->stopping=1;s->keep=0;
 if(s->value.phase!=SSX3_HOST_VIDEO_APPLYING&&s->value.phase!=SSX3_HOST_VIDEO_REVERTING)s->value.phase=SSX3_HOST_VIDEO_CLOSING;return unlock(s,0);
}
int ssx3_host_video_settings_destroy(struct ssx3_host_video_settings **out)
{
 if(!out||!*out||(*out)->owner!=out)return EINVAL;struct ssx3_host_video_settings *s=*out;if(!pthread_equal(s->thread,pthread_self()))return EPERM;
 int e=lock(s);if(e)return e;if(s->value.phase!=SSX3_HOST_VIDEO_IDLE&&s->value.phase!=SSX3_HOST_VIDEO_CLOSING)return unlock(s,EBUSY);
 e=unlock(s,0);if(e)return e;e=pthread_mutex_destroy(&s->mutex);if(e)return e;ssx3_host_video_capabilities_clear(&s->capabilities);free(s);*out=NULL;return 0;
}
