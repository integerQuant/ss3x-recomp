#define _POSIX_C_SOURCE 200809L
#include "services/process/game_scheduler.h"
#include "services/process/fixed_clock.h"
#include "platform/common/frame_profile.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <time.h>
struct ssx3_native_game_scheduler {
 struct ssx3_process_callbacks *callbacks;struct ssx3_native_timer_service *timers;
 pthread_mutex_t mutex;pthread_cond_t event;pthread_t worker_thread;
 struct ssx3_native_timer_handle timer;
 int stopping,error,ready,worker_joined,timer_live;
 uint64_t pending;unsigned callback_running[8];
 struct ssx3_native_fixed_clock clock;uint32_t frequency;
};
static void timer_fired(void *opaque);
static void scheduler_failed(struct ssx3_native_game_scheduler *s,int error)
{
 if(!s->error)s->error=error;
 int expected=0;atomic_compare_exchange_strong(&s->callbacks->error,&expected,error);
 pthread_cond_broadcast(&s->event);
}
static void timer_failed(void *opaque,int error)
{struct ssx3_native_game_scheduler *s=opaque;pthread_mutex_lock(&s->mutex);scheduler_failed(s,error);pthread_mutex_unlock(&s->mutex);}
static int arm_next(struct ssx3_native_game_scheduler *s)
{
 uint64_t now;int e=ssx3_native_fixed_clock_now(&now);if(e)return e;
 e=ssx3_native_fixed_clock_observe(&s->clock,now,&s->pending);if(e)return e;
 uint32_t delay;e=ssx3_native_fixed_clock_poll_delay_ms(&s->clock,&delay);if(e)return e;
 if(!ssx3_native_timer_arm_one_shot(s->timers,delay,timer_fired,timer_failed,s,&s->timer,&e))return e;
 s->timer_live=1;return 0;
}
static void timer_fired(void *opaque)
{
 struct ssx3_native_game_scheduler *s=opaque;pthread_mutex_lock(&s->mutex);s->timer_live=0;
 if(!s->stopping&&!s->error){int e=arm_next(s);if(e)scheduler_failed(s,e);pthread_cond_broadcast(&s->event);}
 pthread_mutex_unlock(&s->mutex);
}
static void *worker_main(void *opaque)
{
 struct ssx3_native_game_scheduler *s=opaque;int okay=ssx3_native_numeric_thread_init();pthread_mutex_lock(&s->mutex);
 s->ready=1;if(!okay)scheduler_failed(s,EINVAL);pthread_cond_broadcast(&s->event);
 while(!s->stopping){
  while(!s->pending&&!s->stopping&&!s->error){int e=pthread_cond_wait(&s->event,&s->mutex);if(e){scheduler_failed(s,e);break;}}
  if(s->stopping||s->error)break;
  atomic_fetch_add_explicit(&s->callbacks->elapsed_ticks,1,memory_order_relaxed);ssx3_process_callbacks_delivered_tick(s->callbacks);
  for(unsigned i=0;i<8;i++){struct ssx3_process_tick_slot slot=s->callbacks->tick_slots[i];s->callback_running[i]=slot.callback!=NULL;
   pthread_mutex_unlock(&s->mutex);if(slot.callback)slot.callback(slot.context);pthread_mutex_lock(&s->mutex);
   s->callback_running[i]=0;pthread_cond_broadcast(&s->event);}
  int e=ssx3_native_fixed_clock_complete(&s->clock,1);
  if(!e)e=ssx3_native_fixed_clock_pending(&s->clock,&s->pending);
  if(e)scheduler_failed(s,e);
 }
 pthread_mutex_unlock(&s->mutex);return NULL;
}
struct ssx3_process_callbacks *ssx3_native_game_scheduler_callbacks(struct ssx3_native_game_scheduler *s){return s?s->callbacks:NULL;}
int ssx3_native_game_scheduler_error(const struct ssx3_native_game_scheduler *s){int e=atomic_load(&s->callbacks->error);return e?e:ssx3_native_timer_service_status(s->timers);}
uint32_t ssx3_native_game_scheduler_elapsed_ticks(const struct ssx3_native_game_scheduler *s){return atomic_load_explicit(&s->callbacks->elapsed_ticks,memory_order_relaxed);}
uint32_t ssx3_native_game_scheduler_frequency(const struct ssx3_native_game_scheduler *s){return s?s->frequency:0;}
int ssx3_native_game_scheduler_clock_snapshot(struct ssx3_native_game_scheduler *s,struct ssx3_native_fixed_clock *out)
{
 if(!s||!out)return EINVAL;
 int e=pthread_mutex_lock(&s->mutex);if(e)return e;
 if(!s->clock.active)e=ENODATA;else *out=s->clock;
 int release=pthread_mutex_unlock(&s->mutex);return e?e:release;
}
int ssx3_native_game_scheduler_set_tick_callback(struct ssx3_native_game_scheduler *s,unsigned i,ssx3_native_tick_callback fn,void *context)
{if(!s||i>=8)return 0;pthread_mutex_lock(&s->mutex);if(s->stopping||s->callback_running[i]||(fn&&s->error)){pthread_mutex_unlock(&s->mutex);return 0;}s->callbacks->tick_slots[i]=(struct ssx3_process_tick_slot){fn,context};pthread_mutex_unlock(&s->mutex);return 1;}
int ssx3_native_game_scheduler_tick_callbacks_empty(struct ssx3_native_game_scheduler *s)
{if(!s)return 0;int empty=1;pthread_mutex_lock(&s->mutex);for(unsigned i=0;i<8;i++)if(s->callbacks->tick_slots[i].callback||s->callback_running[i]){empty=0;break;}pthread_mutex_unlock(&s->mutex);return empty;}
int ssx3_native_game_scheduler_open(struct ssx3_native_game_scheduler **out,struct ssx3_process_callbacks *callbacks,struct ssx3_native_timer_service *timers,int *error)
{
 if(!out||*out||!callbacks||!timers||!error)return 0;*error=0;struct ssx3_native_game_scheduler *s=calloc(1,sizeof *s);if(!s){*error=ENOMEM;return 0;}
 s->timers=timers;s->callbacks=callbacks;s->frequency=60;callbacks->timers=timers;atomic_store(&callbacks->error,0);atomic_store(&callbacks->elapsed_ticks,0);
 int e=pthread_mutex_init(&s->mutex,NULL);if(e)goto fail_alloc;e=pthread_cond_init(&s->event,NULL);if(e)goto fail_mutex;
 e=pthread_create(&s->worker_thread,NULL,worker_main,s);if(e)goto fail_cond;
 pthread_mutex_lock(&s->mutex);while(!s->ready){e=pthread_cond_wait(&s->event,&s->mutex);if(e)break;}if(!e)e=s->error;
 if(!e){uint64_t now;e=ssx3_native_fixed_clock_now(&now);if(!e)e=ssx3_native_fixed_clock_start(&s->clock,now,s->frequency,1);if(!e)e=arm_next(s);}
 if(e){s->error=e;atomic_store(&s->callbacks->error,e);s->stopping=1;pthread_cond_broadcast(&s->event);}pthread_mutex_unlock(&s->mutex);
 if(e){int join=pthread_join(s->worker_thread,NULL);if(join){*out=s;*error=join;return 0;}s->worker_joined=1;goto fail_cond;}*out=s;return 1;
fail_cond:pthread_cond_destroy(&s->event);
fail_mutex:pthread_mutex_destroy(&s->mutex);
fail_alloc:if(callbacks->timers==timers)callbacks->timers=NULL;free(s);*error=e;return 0;
}
int ssx3_native_game_scheduler_close(struct ssx3_native_game_scheduler **owner,int *error)
{
 if(!owner||!*owner||!error)return 0;struct ssx3_native_game_scheduler *s=*owner;*error=0;
 if(pthread_equal(pthread_self(),s->worker_thread)){*error=EDEADLK;return 0;}
 pthread_mutex_lock(&s->mutex);
 for(unsigned i=0;i<8;i++)if(s->callbacks->tick_slots[i].callback||s->callback_running[i]){pthread_mutex_unlock(&s->mutex);*error=EBUSY;return 0;}
 s->stopping=1;int live=s->timer_live;struct ssx3_native_timer_handle timer=s->timer;pthread_cond_broadcast(&s->event);pthread_mutex_unlock(&s->mutex);
 int e=0;if(live&&!ssx3_native_timer_cancel(s->timers,timer,&e)&&e!=ENOENT){*error=e;return 0;}
 pthread_mutex_lock(&s->mutex);s->timer_live=0;pthread_mutex_unlock(&s->mutex);
 if(!ssx3_native_timer_service_wait_context(s->timers,s,&e)){*error=e;return 0;}
 if(!s->worker_joined){e=pthread_join(s->worker_thread,NULL);if(e){*error=e;return 0;}s->worker_joined=1;}
 if(s->error)*error=s->error;else *error=ssx3_native_timer_service_status(s->timers);
 if(ssx3_frame_profile_enabled()&&s->clock.active){uint64_t pending=0;int e=ssx3_native_fixed_clock_pending(&s->clock,&pending);
  ssx3_frame_profile_log("NATIVE_FIXED_CLOCK owner=callbacks numerator=%u denominator=%u completed=%llu cancelled=%llu pending=%llu state_error=%d error=%d\n",s->clock.numerator,s->clock.denominator,(unsigned long long)s->clock.completed,(unsigned long long)s->clock.cancelled,(unsigned long long)pending,e,*error);}
 if(s->callbacks->timers==s->timers)s->callbacks->timers=NULL;pthread_cond_destroy(&s->event);pthread_mutex_destroy(&s->mutex);free(s);*owner=NULL;return !*error;
}
