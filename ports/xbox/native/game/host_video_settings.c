#define _POSIX_C_SOURCE 200809L
#include "host_video_settings.h"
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
 struct ssx3_host_video_preferences requested;
 uint64_t deadline,baseline;
 unsigned started,keep,revert,stopping;
};
static int milliseconds(uint64_t *out)
{
 struct timespec now;if(clock_gettime(CLOCK_MONOTONIC,&now))return errno;
 if(now.tv_sec<0||(uint64_t)now.tv_sec>(UINT64_MAX-15000u)/1000u)return EOVERFLOW;
 *out=(uint64_t)now.tv_sec*1000u+(uint64_t)now.tv_nsec/1000000u;return 0;
}
static int same(const struct ssx3_host_video_preferences *a,const struct ssx3_host_video_preferences *b)
{return a->version==b->version&&a->width==b->width&&a->height==b->height;}
static void applied(struct ssx3_host_video_settings *s,const struct ssx3_host_video_observation *o)
{s->value.applied=(struct ssx3_host_video_preferences){1,o->width,o->height};}
static void finish(struct ssx3_host_video_settings *s)
{s->value.phase=s->stopping?SSX3_HOST_VIDEO_CLOSING:SSX3_HOST_VIDEO_IDLE;s->deadline=0;s->started=s->keep=s->revert=0;}
static int lock(struct ssx3_host_video_settings *s)
{return !s||!s->owner||*s->owner!=s?EINVAL:pthread_mutex_lock(&s->mutex);}
static int unlock(struct ssx3_host_video_settings *s,int e)
{int other=pthread_mutex_unlock(&s->mutex);return e?e:other;}
int ssx3_host_video_settings_create(struct ssx3_host_video_settings **out,const struct ssx3_host_video_backend *backend)
{
 if(!out||*out||!backend||!backend->observe||!backend->resize||!backend->cancel)return EINVAL;
 struct ssx3_host_video_observation o={0};int e=backend->observe(backend->context,&o);if(e)return e;
 struct ssx3_host_video_preferences p={1,o.width,o.height};e=ssx3_host_video_preferences_validate(&p);if(e)return e;
 if(o.closing||o.resize_pending)return EBUSY;
 struct ssx3_host_video_settings *s=calloc(1,sizeof *s);if(!s)return ENOMEM;
 e=pthread_mutex_init(&s->mutex,NULL);if(e){free(s);return e;}
 s->owner=out;s->thread=pthread_self();s->backend=*backend;
 s->value.edited=s->value.applied=s->value.confirmed=p;*out=s;return 0;
}
int ssx3_host_video_settings_edit(struct ssx3_host_video_settings *s,const struct ssx3_host_video_preferences *p)
{
 int e=ssx3_host_video_preferences_validate(p);if(e)return e;
 e=lock(s);if(e)return e;
 if(s->value.phase!=SSX3_HOST_VIDEO_IDLE)return unlock(s,EBUSY);
 s->value.edited=*p;return unlock(s,0);
}
int ssx3_host_video_settings_apply(struct ssx3_host_video_settings *s,uint64_t *generation)
{
 if(!generation)return EINVAL;int e=lock(s);if(e)return e;
 if(s->value.phase!=SSX3_HOST_VIDEO_IDLE)return unlock(s,EBUSY);
 if(s->value.generation==UINT64_MAX)return unlock(s,EOVERFLOW);
 s->requested=s->value.edited;s->value.phase=SSX3_HOST_VIDEO_APPLYING;
 s->value.operation_error=s->value.recovery_error=s->value.persistence_error=0;
 s->value.persistence_committed=0;s->keep=s->revert=s->started=0;s->deadline=0;
 *generation=++s->value.generation;return unlock(s,0);
}
int ssx3_host_video_settings_keep(struct ssx3_host_video_settings *s,uint64_t generation)
{
 uint64_t now;int e=milliseconds(&now);if(e)return e;e=lock(s);if(e)return e;
 if(generation!=s->value.generation)return unlock(s,ESTALE);
 if(s->value.phase!=SSX3_HOST_VIDEO_CONFIRM)return unlock(s,EBUSY);
 if(now>=s->deadline){s->revert=1;if(!s->value.operation_error)s->value.operation_error=ETIMEDOUT;return unlock(s,ETIMEDOUT);}
 if(s->revert)return unlock(s,ECANCELED);
 s->keep=1;return unlock(s,0);
}
int ssx3_host_video_settings_revert(struct ssx3_host_video_settings *s,uint64_t generation)
{
 int e=lock(s);if(e)return e;
 if(generation!=s->value.generation)return unlock(s,ESTALE);
 if(s->value.phase==SSX3_HOST_VIDEO_IDLE){s->value.edited=s->value.confirmed;return unlock(s,0);}
 if(s->value.phase==SSX3_HOST_VIDEO_SAVING||s->value.phase==SSX3_HOST_VIDEO_CLOSING)return unlock(s,EBUSY);
 s->revert=1;s->keep=0;return unlock(s,0);
}
int ssx3_host_video_settings_snapshot(struct ssx3_host_video_settings *s,struct ssx3_host_video_snapshot *out)
{
 if(!out)return EINVAL;uint64_t now;int e=milliseconds(&now);if(e)return e;
 e=lock(s);if(e)return e;*out=s->value;
 out->dirty=!same(&out->edited,&out->applied);out->remaining_ms=0;
 if((out->phase==SSX3_HOST_VIDEO_CONFIRM||out->phase==SSX3_HOST_VIDEO_WAIT_PRESENT)&&s->deadline>now)out->remaining_ms=s->deadline-now;
 return unlock(s,0);
}
int ssx3_host_video_settings_pump(struct ssx3_host_video_settings *s)
{
 if(!s||!pthread_equal(s->thread,pthread_self()))return EPERM;
 uint64_t now;int e=milliseconds(&now);if(e)return e;e=lock(s);if(e)return e;
 if(s->value.phase==SSX3_HOST_VIDEO_CLOSING)return unlock(s,0);
 if(s->value.phase==SSX3_HOST_VIDEO_CONFIRM){
  if(s->revert||now>=s->deadline){
   if(!s->revert&&!s->value.operation_error)s->value.operation_error=ETIMEDOUT;
   s->value.phase=SSX3_HOST_VIDEO_REVERTING;s->keep=0;
  }else if(s->keep){
   struct ssx3_host_video_preferences kept=s->value.applied;s->value.phase=SSX3_HOST_VIDEO_SAVING;
   e=unlock(s,0);if(e)return e;unsigned committed=0;
   int saved=ssx3_host_video_preferences_save(&kept,&committed);e=lock(s);if(e)return e;
   s->value.confirmed=kept;s->value.persistence_error=saved;s->value.persistence_committed=committed;
   finish(s);return unlock(s,0);
  }
 }
 enum ssx3_host_video_phase phase=s->value.phase;
 if((phase==SSX3_HOST_VIDEO_APPLYING||phase==SSX3_HOST_VIDEO_WAIT_PRESENT)&&s->deadline&&now>=s->deadline){
  s->revert=1;if(!s->value.operation_error)s->value.operation_error=ETIMEDOUT;
 }
 if(phase==SSX3_HOST_VIDEO_APPLYING&&!s->deadline)s->deadline=now+15000u;
 if(phase==SSX3_HOST_VIDEO_WAIT_PRESENT&&s->revert)s->value.phase=phase=SSX3_HOST_VIDEO_REVERTING;
 if(phase==SSX3_HOST_VIDEO_APPLYING&&s->revert&&!s->started){finish(s);return unlock(s,0);}
 e=unlock(s,0);if(e)return e;
 struct ssx3_host_video_observation o={0};e=s->backend.observe(s->backend.context,&o);
 if(e==EAGAIN||e==EBUSY)return 0;
 if(e){int l=lock(s);if(l)return l;if(!s->value.operation_error)s->value.operation_error=e;
  if(s->value.phase!=SSX3_HOST_VIDEO_IDLE)s->revert=1;return unlock(s,0);}
 e=lock(s);if(e)return e;
 if(o.closing){s->value.phase=SSX3_HOST_VIDEO_CLOSING;s->keep=0;return unlock(s,0);}
 phase=s->value.phase;
 if(!o.resize_pending&&(s->stopping||(phase==SSX3_HOST_VIDEO_APPLYING&&s->revert))){
  e=unlock(s,0);if(e)return e;int cancelled=s->backend.cancel(s->backend.context);
  e=lock(s);if(e)return e;
  if(cancelled==EAGAIN||cancelled==EBUSY)return unlock(s,0);
  if(cancelled){s->value.recovery_error=cancelled;return unlock(s,0);}
  applied(s,&o);
  if(s->stopping||same(&s->value.applied,&s->value.confirmed))finish(s);
  else s->value.phase=SSX3_HOST_VIDEO_REVERTING;
  return unlock(s,0);
 }
 if(phase==SSX3_HOST_VIDEO_IDLE){
  if(!o.resize_pending){unsigned dirty=!same(&s->value.edited,&s->value.applied);applied(s,&o);
   if(o.presented)s->value.confirmed=s->value.applied;if(!dirty)s->value.edited=s->value.applied;}
  return unlock(s,0);
 }
 if(phase==SSX3_HOST_VIDEO_WAIT_PRESENT){
  if(s->revert){s->value.phase=SSX3_HOST_VIDEO_REVERTING;return unlock(s,0);}
  if(o.width==s->requested.width&&o.height==s->requested.height&&!o.resize_pending&&!o.minimized&&o.presented&&o.publication>s->baseline){
   s->value.phase=SSX3_HOST_VIDEO_CONFIRM;s->deadline=now+15000u;
  }
  return unlock(s,0);
 }
 if(phase!=SSX3_HOST_VIDEO_APPLYING&&phase!=SSX3_HOST_VIDEO_REVERTING)return unlock(s,0);
 if(phase==SSX3_HOST_VIDEO_APPLYING&&!s->started){
  if(o.resize_pending)return unlock(s,0);
  applied(s,&o);if(o.presented)s->value.confirmed=s->value.applied;s->started=1;
 }
 struct ssx3_host_video_preferences target=phase==SSX3_HOST_VIDEO_REVERTING?s->value.confirmed:s->requested;
 e=unlock(s,0);if(e)return e;
 unsigned restored=0;int resized=s->backend.resize(s->backend.context,target.width,target.height,&restored);
 if(resized==EAGAIN||resized==EBUSY)return 0;
 struct ssx3_host_video_observation after={0};int observed=s->backend.observe(s->backend.context,&after);
 e=lock(s);if(e)return e;
 if(resized||restored){
  int cause=resized?resized:EIO;
  if(s->stopping&&!observed&&!after.resize_pending){finish(s);return unlock(s,0);}
  if(phase==SSX3_HOST_VIDEO_APPLYING&&!restored&&(observed||after.resize_pending)){
   if(!s->value.operation_error)s->value.operation_error=cause;s->revert=1;return unlock(s,0);
  }
  if(phase==SSX3_HOST_VIDEO_REVERTING){s->value.recovery_error=cause;return unlock(s,0);}
  if(!s->value.operation_error)s->value.operation_error=cause;
  if(!observed&&!after.resize_pending){applied(s,&after);
   if(same(&s->value.applied,&s->value.confirmed)){finish(s);return unlock(s,0);}}
  s->value.phase=SSX3_HOST_VIDEO_REVERTING;return unlock(s,0);
 }
 if(observed){
  if(phase==SSX3_HOST_VIDEO_REVERTING)s->value.recovery_error=observed;
  else if(!s->value.operation_error)s->value.operation_error=observed;
  s->value.phase=SSX3_HOST_VIDEO_REVERTING;return unlock(s,0);
 }
 applied(s,&after);
 if(s->stopping&&!after.resize_pending){finish(s);return unlock(s,0);}
 if(phase==SSX3_HOST_VIDEO_REVERTING){
  if(!after.resize_pending&&same(&s->value.applied,&s->value.confirmed)){finish(s);return unlock(s,0);}
  s->value.recovery_error=EIO;return unlock(s,0);
 }
 if(after.resize_pending||!same(&s->value.applied,&s->requested)){
  if(!s->value.operation_error)s->value.operation_error=EIO;s->value.phase=SSX3_HOST_VIDEO_REVERTING;return unlock(s,0);
 }
 s->baseline=after.publication;s->value.phase=s->revert?SSX3_HOST_VIDEO_REVERTING:SSX3_HOST_VIDEO_WAIT_PRESENT;
 return unlock(s,0);
}
int ssx3_host_video_settings_stop(struct ssx3_host_video_settings *s)
{
 if(!s||!pthread_equal(s->thread,pthread_self()))return EPERM;int e=lock(s);if(e)return e;
 s->stopping=1;s->keep=0;
 if(s->value.phase!=SSX3_HOST_VIDEO_APPLYING&&s->value.phase!=SSX3_HOST_VIDEO_REVERTING)s->value.phase=SSX3_HOST_VIDEO_CLOSING;
 return unlock(s,0);
}
int ssx3_host_video_settings_destroy(struct ssx3_host_video_settings **out)
{
 if(!out||!*out||(*out)->owner!=out)return EINVAL;
 struct ssx3_host_video_settings *s=*out;if(!pthread_equal(s->thread,pthread_self()))return EPERM;
 int e=lock(s);if(e)return e;
 if(s->value.phase!=SSX3_HOST_VIDEO_IDLE&&s->value.phase!=SSX3_HOST_VIDEO_CLOSING)return unlock(s,EBUSY);
 e=unlock(s,0);if(e)return e;e=pthread_mutex_destroy(&s->mutex);if(e)return e;
 free(s);*out=NULL;return 0;
}
