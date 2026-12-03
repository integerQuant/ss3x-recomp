#define _POSIX_C_SOURCE 200809L
#include "native_timer_service.h"
#include "native_renderer_numeric.h"
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <time.h>
struct slot {struct timespec deadline;ssx3_native_timer_callback callback;ssx3_native_timer_failure failure;void *context;uint16_t generation;int used;};
struct ssx3_native_timer_service {pthread_mutex_t lock;pthread_cond_t changed;pthread_t thread;struct slot slots[63];unsigned active;void *active_context;int stopping,ready,error;};
static int before(struct timespec a,struct timespec b)
{return a.tv_sec<b.tv_sec||(a.tv_sec==b.tv_sec&&a.tv_nsec<b.tv_nsec);}
static void *timer_thread(void *opaque)
{
 struct ssx3_native_timer_service *s=opaque;int okay=ssx3_native_numeric_thread_init();
 pthread_mutex_lock(&s->lock);s->ready=1;if(!okay)s->error=EINVAL;pthread_cond_broadcast(&s->changed);
 while(!s->stopping&&!s->error) {
  struct timespec now;if(clock_gettime(CLOCK_MONOTONIC,&now)){s->error=errno;break;}
  unsigned index=63,next=63;
  for(unsigned i=0;i<63;i++)if(s->slots[i].used){
   if(!before(now,s->slots[i].deadline)){index=i;break;}
   if(next==63||before(s->slots[i].deadline,s->slots[next].deadline))next=i;
  }
  if(index==63){int e;if(next==63)e=pthread_cond_wait(&s->changed,&s->lock);else {struct timespec deadline=s->slots[next].deadline;e=pthread_cond_timedwait(&s->changed,&s->lock,&deadline);}if(e&&e!=ETIMEDOUT){s->error=e;break;}continue;}
  struct slot *p=&s->slots[index];uint16_t generation=p->generation;ssx3_native_timer_callback fn=p->callback;void *context=p->context;
  ++s->active;s->active_context=context;pthread_mutex_unlock(&s->lock);fn(context);pthread_mutex_lock(&s->lock);--s->active;s->active_context=NULL;
  if(p->used&&p->generation==generation)p->used=0;pthread_cond_broadcast(&s->changed);
 }
 if(s->error)for(unsigned i=0;i<63;i++)if(s->slots[i].used&&s->slots[i].failure){
  ssx3_native_timer_failure fail=s->slots[i].failure;void *context=s->slots[i].context;int error=s->error;
  ++s->active;s->active_context=context;pthread_mutex_unlock(&s->lock);fail(context,error);pthread_mutex_lock(&s->lock);--s->active;s->active_context=NULL;pthread_cond_broadcast(&s->changed);
 }
 pthread_cond_broadcast(&s->changed);pthread_mutex_unlock(&s->lock);return NULL;
}
int ssx3_native_timer_service_open(struct ssx3_native_timer_service **out,int *error)
{
 if(!out||*out||!error)return 0;*error=0;struct ssx3_native_timer_service *s=calloc(1,sizeof *s);if(!s){*error=ENOMEM;return 0;}
 int e=pthread_mutex_init(&s->lock,NULL);if(e)goto fail_alloc;pthread_condattr_t a;e=pthread_condattr_init(&a);if(e)goto fail_mutex;
 e=pthread_condattr_setclock(&a,CLOCK_MONOTONIC);if(!e)e=pthread_cond_init(&s->changed,&a);pthread_condattr_destroy(&a);if(e)goto fail_mutex;
 e=pthread_create(&s->thread,NULL,timer_thread,s);if(e)goto fail_cond;
 pthread_mutex_lock(&s->lock);while(!s->ready){e=pthread_cond_wait(&s->changed,&s->lock);if(e)break;}if(!e)e=s->error;if(e){s->stopping=1;pthread_cond_broadcast(&s->changed);}pthread_mutex_unlock(&s->lock);
 if(e){int join=pthread_join(s->thread,NULL);if(join){*out=s;*error=join;return 0;}goto fail_cond;}*out=s;return 1;
fail_cond:pthread_cond_destroy(&s->changed);
fail_mutex:pthread_mutex_destroy(&s->lock);
fail_alloc:free(s);*error=e;return 0;
}
int ssx3_native_timer_arm_one_shot(struct ssx3_native_timer_service *s,uint32_t ms,ssx3_native_timer_callback fn,ssx3_native_timer_failure failure,void *context,struct ssx3_native_timer_handle *out,int *error)
{
 if(!s||!fn||!out||!error)return 0;*error=0;
 pthread_mutex_lock(&s->lock);if(s->stopping||s->error){*error=s->error?s->error:ECANCELED;pthread_mutex_unlock(&s->lock);return 0;}
 unsigned i;for(i=0;i<63&&s->slots[i].used;i++);if(i==63){*error=ENOSPC;pthread_mutex_unlock(&s->lock);return 0;}
 struct timespec deadline;if(clock_gettime(CLOCK_MONOTONIC,&deadline)){*error=errno;pthread_mutex_unlock(&s->lock);return 0;}
 deadline.tv_sec+=ms/1000;deadline.tv_nsec+=(long)(ms%1000)*1000000L;if(deadline.tv_nsec>=1000000000){++deadline.tv_sec;deadline.tv_nsec-=1000000000;}
 struct slot *p=&s->slots[i];++p->generation;p->deadline=deadline;p->callback=fn;p->failure=failure;p->context=context;p->used=1;
 *out=(struct ssx3_native_timer_handle){(uint16_t)i,p->generation};pthread_cond_broadcast(&s->changed);pthread_mutex_unlock(&s->lock);return 1;
}
int ssx3_native_timer_cancel(struct ssx3_native_timer_service *s,struct ssx3_native_timer_handle h,int *error)
{
 if(!s||!error)return 0;*error=0;pthread_mutex_lock(&s->lock);
 if(h.slot>=63||!s->slots[h.slot].used||s->slots[h.slot].generation!=h.generation){pthread_mutex_unlock(&s->lock);*error=ENOENT;return 0;}
 s->slots[h.slot].used=0;pthread_cond_broadcast(&s->changed);pthread_mutex_unlock(&s->lock);return 1;
}
int ssx3_native_timer_service_status(struct ssx3_native_timer_service *s)
{if(!s)return EINVAL;pthread_mutex_lock(&s->lock);int e=s->error;pthread_mutex_unlock(&s->lock);return e;}
int ssx3_native_timer_service_wait_context(struct ssx3_native_timer_service *s,void *context,int *error)
{
 if(!s||!error)return 0;*error=0;if(pthread_equal(pthread_self(),s->thread)){*error=EDEADLK;return 0;}
 pthread_mutex_lock(&s->lock);while(s->active&&s->active_context==context){int e=pthread_cond_wait(&s->changed,&s->lock);if(e){*error=e;pthread_mutex_unlock(&s->lock);return 0;}}pthread_mutex_unlock(&s->lock);return 1;
}
int ssx3_native_timer_service_close(struct ssx3_native_timer_service **owner,int *error)
{
 if(!owner||!*owner||!error)return 0;struct ssx3_native_timer_service *s=*owner;*error=0;pthread_mutex_lock(&s->lock);
 for(unsigned i=0;i<63;i++)if(s->slots[i].used){pthread_mutex_unlock(&s->lock);*error=EBUSY;return 0;}
 if(s->active){pthread_mutex_unlock(&s->lock);*error=EBUSY;return 0;}
 s->stopping=1;pthread_cond_broadcast(&s->changed);pthread_mutex_unlock(&s->lock);int e=pthread_join(s->thread,NULL);if(e){*error=e;return 0;}
 int failure=s->error;pthread_cond_destroy(&s->changed);pthread_mutex_destroy(&s->lock);free(s);*owner=NULL;*error=failure;return !failure;
}
