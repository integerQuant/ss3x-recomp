#define _POSIX_C_SOURCE 200809L
#include "native_game_scheduler.h"
#include "native_renderer_numeric.h"
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <time.h>
struct ssx3_native_game_scheduler {
 struct ssx3_process_callbacks *callbacks;struct ssx3_native_timer_service *timers;
 pthread_mutex_t mutex;pthread_cond_t event;pthread_t worker_thread;
 struct ssx3_native_timer_handle timer;
 int stopping,pending,error,ready,worker_joined,timer_live;
 float interval;uint32_t target,frequency;
};
static int clock_ms(uint32_t *out)
{struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return errno;*out=(uint32_t)((uint64_t)t.tv_sec*1000u+(unsigned)t.tv_nsec/1000000u);return 0;}
static void timer_fired(void *opaque);
static void timer_failed(void *opaque,int error)
{struct ssx3_native_game_scheduler *s=opaque;pthread_mutex_lock(&s->mutex);s->error=error;atomic_store(&s->callbacks->error,error);pthread_cond_broadcast(&s->event);pthread_mutex_unlock(&s->mutex);}
/* 212680: F32 stored sum and fractional carry, 215812 round-down, real
 * one-shot service admission, then event signal except at startup. */
static int arm_next(struct ssx3_native_game_scheduler *s)
{
 int32_t whole=ssx3_native_original_clock_step(s->interval,&s->callbacks->timer_remainder);
 s->target+=(uint32_t)whole;uint32_t now;int e=clock_ms(&now);if(e)return e;
 int32_t delay=(int32_t)(s->target-now-1u);
 if(delay<1){if(delay< -1000){e=clock_ms(&now);if(e)return e;s->target=now+1u;}delay=1;}
 if(!ssx3_native_timer_arm_one_shot(s->timers,(uint32_t)delay,timer_fired,timer_failed,s,&s->timer,&e))return e;
 s->timer_live=1;return 0;
}
static void timer_fired(void *opaque)
{
 struct ssx3_native_game_scheduler *s=opaque;pthread_mutex_lock(&s->mutex);s->timer_live=0;
 if(!s->stopping){int e=arm_next(s);s->pending=1;if(e){s->error=e;atomic_store(&s->callbacks->error,e);}pthread_cond_broadcast(&s->event);}
 pthread_mutex_unlock(&s->mutex);
}
static void *worker_main(void *opaque)
{
 struct ssx3_native_game_scheduler *s=opaque;int okay=ssx3_native_numeric_thread_init();pthread_mutex_lock(&s->mutex);
 s->ready=1;if(!okay){s->error=EINVAL;atomic_store(&s->callbacks->error,EINVAL);}pthread_cond_broadcast(&s->event);
 while(!s->stopping){
  while(!s->pending&&!s->stopping&&!s->error){int e=pthread_cond_wait(&s->event,&s->mutex);if(e){s->error=e;atomic_store(&s->callbacks->error,e);break;}}
  if(s->stopping||(!s->pending&&s->error))break;
  s->pending=0;atomic_fetch_add_explicit(&s->callbacks->elapsed_ticks,1,memory_order_relaxed);ssx3_process_callbacks_delivered_tick(s->callbacks);
  for(unsigned i=0;i<8;i++){struct ssx3_process_tick_slot slot=s->callbacks->tick_slots[i];pthread_mutex_unlock(&s->mutex);if(slot.callback)slot.callback(slot.context);pthread_mutex_lock(&s->mutex);}
 }
 pthread_mutex_unlock(&s->mutex);return NULL;
}
struct ssx3_process_callbacks *ssx3_native_game_scheduler_callbacks(struct ssx3_native_game_scheduler *s){return s?s->callbacks:NULL;}
int ssx3_native_game_scheduler_error(const struct ssx3_native_game_scheduler *s){int e=atomic_load(&s->callbacks->error);return e?e:ssx3_native_timer_service_status(s->timers);}
uint32_t ssx3_native_game_scheduler_elapsed_ticks(const struct ssx3_native_game_scheduler *s){return atomic_load_explicit(&s->callbacks->elapsed_ticks,memory_order_relaxed);}
uint32_t ssx3_native_game_scheduler_frequency(const struct ssx3_native_game_scheduler *s){return s?s->frequency:0;}
int ssx3_native_game_scheduler_set_tick_callback(struct ssx3_native_game_scheduler *s,unsigned i,ssx3_native_tick_callback fn,void *context)
{if(!s||i>=8)return 0;pthread_mutex_lock(&s->mutex);s->callbacks->tick_slots[i]=(struct ssx3_process_tick_slot){fn,context};pthread_mutex_unlock(&s->mutex);return 1;}
int ssx3_native_game_scheduler_tick_callbacks_empty(struct ssx3_native_game_scheduler *s)
{if(!s)return 0;int empty=1;pthread_mutex_lock(&s->mutex);for(unsigned i=0;i<8;i++)if(s->callbacks->tick_slots[i].callback){empty=0;break;}pthread_mutex_unlock(&s->mutex);return empty;}
int ssx3_native_game_scheduler_open(struct ssx3_native_game_scheduler **out,struct ssx3_process_callbacks *callbacks,struct ssx3_native_timer_service *timers,int *error)
{
 if(!out||*out||!callbacks||!timers||!error)return 0;*error=0;struct ssx3_native_game_scheduler *s=calloc(1,sizeof *s);if(!s){*error=ENOMEM;return 0;}
 s->timers=timers;s->callbacks=callbacks;s->frequency=60;callbacks->timers=timers;atomic_store(&callbacks->error,0);atomic_store(&callbacks->elapsed_ticks,0);
 int e=pthread_mutex_init(&s->mutex,NULL);if(e)goto fail_alloc;e=pthread_cond_init(&s->event,NULL);if(e)goto fail_mutex;
 e=pthread_create(&s->worker_thread,NULL,worker_main,s);if(e)goto fail_cond;
 pthread_mutex_lock(&s->mutex);while(!s->ready){e=pthread_cond_wait(&s->event,&s->mutex);if(e)break;}if(!e)e=s->error;
 if(!e){s->interval=ssx3_native_original_div_f32(1000.0f,(float)s->frequency);e=clock_ms(&s->target);if(!e)e=arm_next(s);}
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
 pthread_mutex_lock(&s->mutex);s->stopping=1;int live=s->timer_live;struct ssx3_native_timer_handle timer=s->timer;pthread_cond_broadcast(&s->event);pthread_mutex_unlock(&s->mutex);
 int e=0;if(live&&!ssx3_native_timer_cancel(s->timers,timer,&e)&&e!=ENOENT){*error=e;return 0;}
 pthread_mutex_lock(&s->mutex);s->timer_live=0;pthread_mutex_unlock(&s->mutex);
 if(!ssx3_native_timer_service_wait_context(s->timers,s,&e)){*error=e;return 0;}
 if(!s->worker_joined){e=pthread_join(s->worker_thread,NULL);if(e){*error=e;return 0;}s->worker_joined=1;}
 if(s->error)*error=s->error;else *error=ssx3_native_timer_service_status(s->timers);if(s->callbacks->timers==s->timers)s->callbacks->timers=NULL;pthread_cond_destroy(&s->event);pthread_mutex_destroy(&s->mutex);free(s);*owner=NULL;return !*error;
}
