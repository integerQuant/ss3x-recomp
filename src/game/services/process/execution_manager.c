#define _GNU_SOURCE
#include "platform/common/condition.h"
#include "services/process/execution_manager.h"
#include "services/process/fixed_clock.h"
#include "platform/common/frame_profile.h"
#include "services/numeric/renderer_numeric.h"
#include "services/process/actor.h"
#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <sched.h>
#include <stdio.h>
#include <time.h>
#ifdef _WIN32
#include <xmmintrin.h>
#endif
struct ssx3_native_execution_manager {
 struct ssx3_native_timer_service *timers;struct ssx3_native_engine_tick *engine;
 pthread_mutex_t mutex;pthread_cond_t work,ack;pthread_t thread,source_thread;
 struct ssx3_native_actor *worker_actor;
 struct ssx3_native_execution_task *task;void (*source_callback)(void *);void *source_context;struct ssx3_native_timer_handle timer;
 atomic_int stop_timer,stop_worker;int work_signal,ack_signal,timer_live,ready,error,joined,worker_exited,timer_stopped;
 int cleanup_request,cleanup_done,cleanup_error,operation_error,retirement_error,ack_destroyed,work_destroyed;
 struct ssx3_native_fixed_clock clock;int source_running;
#ifdef _WIN32
 atomic_uint ack_generation;
#endif
};
/* Once a real task stack is borrowed, broken mutex ownership cannot be
 * unwound safely by releasing that stack or inventing request completion. */
static void source_sync_failure(const char *operation,int error)
{fprintf(stderr,"native Source synchronization failed: %s errno=%d\n",operation,error);abort();}
static void source_lock(struct ssx3_native_execution_manager *m)
{int e=pthread_mutex_lock(&m->mutex);if(e)source_sync_failure("lock",e);}
static void source_unlock(struct ssx3_native_execution_manager *m)
{int e=pthread_mutex_unlock(&m->mutex);if(e)source_sync_failure("unlock",e);}
static void source_ack_broadcast(struct ssx3_native_execution_manager *m)
{
#ifdef _WIN32
 atomic_fetch_add_explicit(&m->ack_generation,1,memory_order_release);
#endif
 int e=pthread_cond_broadcast(&m->ack);if(e)source_sync_failure("acknowledgement",e);
}
static void source_work_signal(struct ssx3_native_execution_manager *m)
{int e=pthread_cond_signal(&m->work);if(e)source_sync_failure("worker wake",e);}
static int source_wait(struct ssx3_native_execution_manager *m,pthread_cond_t *condition)
{
 if(!pthread_equal(m->source_thread,pthread_self()))return pthread_cond_wait(condition,&m->mutex);
 struct timespec deadline;int clock_error=ssx3_host_monotonic(&deadline);if(clock_error)return clock_error;
 deadline.tv_nsec+=1000000;if(deadline.tv_nsec>=1000000000){++deadline.tv_sec;deadline.tv_nsec-=1000000000;}
 int e=ssx3_host_condition_wait_until(condition,&m->mutex,&deadline);
 if(e&&e!=ETIMEDOUT)return e;
 source_unlock(m);int native=0;int ok=ssx3_native_actor_service_current(&native);source_lock(m);
 return ok?0:native?native:EIO;
}
static void signal_ack(struct ssx3_native_execution_manager *m)
{m->ack_signal=1;source_ack_broadcast(m);}
static void operation_failure(struct ssx3_native_execution_manager *m,int e)
{if(e&&!m->operation_error)m->operation_error=e;}
static void retirement_failure(struct ssx3_native_execution_manager *m,int e)
{if(e&&!m->retirement_error)m->retirement_error=e;}
static void timer_failed(void *context,int error)
{struct ssx3_native_execution_manager *m=context;source_lock(m);if(!m->error)m->error=error;operation_failure(m,error);signal_ack(m);source_unlock(m);}
static void timer_callback(void *context)
{
 struct ssx3_native_execution_manager *m=context;source_lock(m);m->timer_live=0;
 if(m->error){signal_ack(m);source_unlock(m);return;}source_unlock(m);
 if(!atomic_load(&m->stop_timer)){
  uint64_t now,pending;int e=ssx3_native_fixed_clock_now(&now);
  if(!e)e=ssx3_native_fixed_clock_observe(&m->clock,now,&pending);
  if(e){timer_failed(m,e);return;}
  if(pending>3){e=ssx3_native_fixed_clock_cancel(&m->clock,pending-3);if(e){timer_failed(m,e);return;}}
  if(pending){
   e=ssx3_native_fixed_clock_deadline(&m->clock,&m->engine->deadline_ns);if(e){timer_failed(m,e);return;}
   if(!ssx3_native_engine_tick_advance(m->engine)){timer_failed(m,m->engine->native_error?m->engine->native_error:EIO);return;}
   e=ssx3_native_fixed_clock_complete(&m->clock,1);if(e){timer_failed(m,e);return;}
   source_lock(m);signal_ack(m);source_unlock(m);
  }
  e=ssx3_native_fixed_clock_now(&now);
  if(!e)e=ssx3_native_fixed_clock_observe(&m->clock,now,&pending);
  uint32_t delay;if(!e)e=ssx3_native_fixed_clock_delay_ms(&m->clock,&delay);
  if(e){timer_failed(m,e);return;}
  source_lock(m);
  if(!atomic_load(&m->stop_timer)&&!m->error){
   int armed=ssx3_native_timer_arm_one_shot(m->timers,delay,timer_callback,timer_failed,m,&m->timer,&e);
   if(!armed){if(!m->error)m->error=e;operation_failure(m,e);signal_ack(m);}else m->timer_live=1;
   source_unlock(m);return;
  }
  source_unlock(m);
 }
 atomic_store(&m->stop_timer,0);source_lock(m);signal_ack(m);source_unlock(m);
}
static void *task_worker(void *context)
{
 struct ssx3_native_execution_manager *m=context;int initialized=ssx3_native_numeric_thread_init();
 int actor_error=0;int opened=initialized&&ssx3_native_actor_open(&m->worker_actor,&actor_error);
 source_lock(m);m->ready=1;if(!initialized)m->error=EINVAL;else if(!opened)m->error=actor_error?actor_error:EIO;operation_failure(m,m->error);
 source_ack_broadcast(m);
 while(opened&&!atomic_load(&m->stop_worker)) {
  while((!m->work_signal||m->error)&&!atomic_load(&m->stop_worker)){
   int e=pthread_cond_wait(&m->work,&m->mutex);if(e)source_sync_failure("worker wait",e);
  }
  m->work_signal=0;if(atomic_load(&m->stop_worker))break;
  struct ssx3_native_execution_task *task=m->task;source_unlock(m);task->run(task);source_lock(m);
  m->task=NULL;operation_failure(m,task->native_error);if(task->native_error&&!m->error)m->error=task->native_error;signal_ack(m);
 }
 /* A submitted task that never entered run is declined by its worker when
  * real shutdown wins the admission race. No running task is cleared here. */
 if(m->task){m->task->native_error=ECANCELED;m->task=NULL;operation_failure(m,ECANCELED);if(!m->error)m->error=ECANCELED;signal_ack(m);}
 /* Only an actual close request permits teardown. On failure this same owner
  * remains alive until a later Source close requests another attempt. */
 while(m->worker_actor){
  while(!m->cleanup_request){int e=pthread_cond_wait(&m->work,&m->mutex);if(e)source_sync_failure("cleanup wait",e);}
  m->cleanup_request=0;source_unlock(m);
  int e=0;struct ssx3_native_actor_close_outcome child={0};
  int closed=ssx3_native_actor_close_continue(&m->worker_actor,&e,&child);if(!closed&&!e)e=EIO;
  source_lock(m);m->cleanup_error=closed?0:e;m->cleanup_done=1;
  retirement_failure(m,child.cleanup_error);if(child.cleanup_error&&!m->error)m->error=child.cleanup_error;signal_ack(m);
 }
 atomic_store(&m->stop_worker,0);m->worker_exited=1;signal_ack(m);source_unlock(m);return NULL;
}
int ssx3_native_execution_manager_open(struct ssx3_native_execution_manager **out,struct ssx3_native_timer_service *timers,struct ssx3_native_engine_tick *engine,int32_t frequency,int *error)
{
 if(!out||*out||!timers||!engine||!engine->ops||!engine->ops->update||!error)return 0;*error=0;
 if(frequency<=0||frequency>1000){*error=EINVAL;return 0;}
 struct ssx3_native_execution_manager *m=calloc(1,sizeof *m);if(!m){*error=ENOMEM;return 0;}
 m->timers=timers;m->engine=engine;m->source_thread=pthread_self();atomic_init(&m->stop_timer,0);atomic_init(&m->stop_worker,0);
#ifdef _WIN32
 atomic_init(&m->ack_generation,0);
#endif
 int e=pthread_mutex_init(&m->mutex,NULL);if(e)goto fail_alloc;e=ssx3_host_condition_init(&m->work);if(e)goto fail_mutex;
 e=ssx3_host_condition_init(&m->ack);if(e)goto fail_work;e=pthread_create(&m->thread,NULL,task_worker,m);if(e)goto fail_ack;
 source_lock(m);while(!m->ready){e=source_wait(m,&m->ack);if(e)break;}if(!e)e=m->error;source_unlock(m);
 if(e)goto fail_thread;
 uint64_t now;e=ssx3_native_fixed_clock_now(&now);if(!e)e=ssx3_native_fixed_clock_start(&m->clock,now,(uint32_t)frequency,1);if(e)goto fail_thread;
 uint32_t delay;e=ssx3_native_fixed_clock_delay_ms(&m->clock,&delay);if(e)goto fail_thread;
 source_lock(m);int armed=ssx3_native_timer_arm_one_shot(timers,delay,timer_callback,timer_failed,m,&m->timer,&e);
 if(armed)m->timer_live=1;source_unlock(m);if(!armed)goto fail_thread;
 *out=m;return 1;
fail_thread:
 /* No timer was armed. Use the normal worker-owned cleanup handshake. */
 m->timer_stopped=1;*out=m;
 {int cleanup=0;ssx3_native_execution_manager_close(out,&cleanup);
  *error=(*out&&cleanup)?cleanup:e;return 0;}
fail_ack: pthread_cond_destroy(&m->ack);
fail_work: pthread_cond_destroy(&m->work);
fail_mutex:pthread_mutex_destroy(&m->mutex);
fail_alloc:free(m);*error=e;return 0;
}
/* A real native resource operation can borrow Source-owned renderer state.
 * This is a request for actual work, not a game frame/task completion. The
 * current task owns its arguments until Source returns or declines an
 * unstarted request on a real native failure/shutdown. */
int ssx3_native_execution_manager_call_source(struct ssx3_native_execution_manager *m,
 void (*operation)(void *),void *context,int *error)
{
 if(!m||!operation||!error)return 0;*error=0;
 if(pthread_equal(m->source_thread,pthread_self())){operation(context);return 1;}
 if(!pthread_equal(m->thread,pthread_self())){*error=EPERM;return 0;}
 int e=pthread_mutex_lock(&m->mutex);if(e){*error=e;return 0;}
 if(m->error||atomic_load(&m->stop_worker)||!m->task||m->worker_exited||m->source_callback){
  *error=m->error?m->error:atomic_load(&m->stop_worker)?ECANCELED:EBUSY;
  source_unlock(m);return 0;
 }
 m->source_callback=operation;m->source_context=context;signal_ack(m);
 int wait_error=0;
 while(m->source_callback){
  if((m->error||atomic_load(&m->stop_worker)||wait_error)&&!m->source_running){
   /* Source never took this operation; cancel its actual queued request.
    * Never release a context still borrowed by a running operation. */
   *error=wait_error?wait_error:m->error?m->error:ECANCELED;
   m->source_callback=NULL;m->source_context=NULL;break;
  }
  e=source_wait(m,&m->ack);
  if(e){
   if(!wait_error)wait_error=e;
   if(m->source_running){source_unlock(m);sched_yield();source_lock(m);}
  }
 }
 operation_failure(m,wait_error);if(wait_error&&!m->error)m->error=wait_error;
 if(!*error)*error=wait_error?wait_error:m->error;
 source_unlock(m);return !*error;
}
int ssx3_native_execution_manager_service_callback(struct ssx3_native_execution_manager *m,int *error)
{
 if(!m||!error)return 0;*error=0;
 if(!pthread_equal(m->source_thread,pthread_self())){*error=EPERM;return 0;}
 int e=pthread_mutex_lock(&m->mutex);if(e){*error=e;return 0;}
 if(m->error){*error=m->error;source_unlock(m);return 0;}
 void (*callback)(void *)=m->source_callback;void *context=m->source_context;
 if(!callback||m->source_running){source_unlock(m);return 1;}
 m->source_running=1;source_unlock(m);callback(context);source_lock(m);
 m->source_running=0;m->source_callback=NULL;m->source_context=NULL;
 /* Wake the real waiting task, without adding a game-loop acknowledgement. */
 source_ack_broadcast(m);*error=m->error;
 source_unlock(m);return !*error;
}

int ssx3_native_execution_manager_submit(struct ssx3_native_execution_manager *m,struct ssx3_native_execution_task *task,int *error)
{
 if(!m||!task||!task->run||!error)return 0;*error=0;if(task->native_error){*error=task->native_error;return 0;}source_lock(m);
 if(m->error||atomic_load(&m->stop_worker)){*error=m->error?m->error:ECANCELED;source_unlock(m);return 0;}
 if(m->worker_exited||m->joined){*error=ECANCELED;source_unlock(m);return 0;}
 if(m->task){*error=EBUSY;source_unlock(m);return 0;}
 m->task=task;m->work_signal=1;source_work_signal(m);source_unlock(m);return 1;
}
struct ssx3_native_execution_task *ssx3_native_execution_manager_pending(struct ssx3_native_execution_manager *m)
{source_lock(m);struct ssx3_native_execution_task *task=m->task;source_unlock(m);return task;}
int ssx3_native_execution_manager_is_running_task(struct ssx3_native_execution_manager *m,const struct ssx3_native_execution_task *task)
{
 if(!m||!task||!pthread_equal(m->thread,pthread_self()))return 0;
 source_lock(m);int running=m->task==task&&!m->worker_exited;source_unlock(m);return running;
}
int ssx3_native_execution_manager_stopping(struct ssx3_native_execution_manager *m)
{return m&&atomic_load(&m->stop_worker);}
struct ssx3_native_actor *ssx3_native_execution_manager_task_actor(struct ssx3_native_execution_manager *m,const struct ssx3_native_execution_task *task)
{
 if(!ssx3_native_execution_manager_is_running_task(m,task))return NULL;
 return m->worker_actor;
}
int ssx3_native_execution_manager_status(struct ssx3_native_execution_manager *m)
{if(!m)return EINVAL;source_lock(m);int error=m->error;source_unlock(m);return error;}
int ssx3_native_execution_manager_wait(struct ssx3_native_execution_manager *m,int *error)
{
 if(!m||!error)return 0;*error=0;source_lock(m);
 while(!m->ack_signal&&!m->error){int e=source_wait(m,&m->ack);if(e){*error=e;source_unlock(m);return 0;}}
 if(m->ack_signal)m->ack_signal=0;*error=m->error;source_unlock(m);return !*error;
}
static int source_wait_slice(struct ssx3_native_execution_manager *m,uint64_t now,uint64_t wake,uint64_t deadline)
{
#ifdef _WIN32
 if(deadline-now<=UINT64_C(2000000)){
  unsigned generation=atomic_load_explicit(&m->ack_generation,memory_order_acquire);
  source_unlock(m);
  int e=0;
  while(now<wake&&generation==atomic_load_explicit(&m->ack_generation,memory_order_acquire)){
   _mm_pause();
   e=ssx3_native_fixed_clock_now(&now);if(e)break;
  }
  source_lock(m);return e;
 }
#else
 (void)now;(void)deadline;
#endif
 uint64_t seconds=wake/UINT64_C(1000000000);time_t sec=(time_t)seconds;
 if(sec<0||(uint64_t)sec!=seconds)return EOVERFLOW;
 struct timespec until={sec,(long)(wake%UINT64_C(1000000000))};
 return ssx3_host_condition_wait_until(&m->ack,&m->mutex,&until);
}
int ssx3_native_execution_manager_wait_until(struct ssx3_native_execution_manager *m,uint64_t deadline_ns,
 enum ssx3_native_execution_wait_reason *reason,int *error)
{
 if(!m||!reason||!error)return 0;*error=0;
 if(!pthread_equal(m->source_thread,pthread_self())){*error=EPERM;return 0;}
 source_lock(m);
 for(;;){
  if(m->error){*error=m->error;source_unlock(m);return 0;}
  if(m->ack_signal){m->ack_signal=0;*reason=SSX3_EXECUTION_WAIT_ACK;source_unlock(m);return 1;}
  if(atomic_load(&m->stop_worker)||m->worker_exited||m->joined||m->timer_stopped){*reason=SSX3_EXECUTION_WAIT_CANCELLED;source_unlock(m);return 1;}
  uint64_t now;int e=ssx3_native_fixed_clock_now(&now);if(e){*error=e;source_unlock(m);return 0;}
  if(now>=deadline_ns){*reason=SSX3_EXECUTION_WAIT_DEADLINE;source_unlock(m);return 1;}
  uint64_t wake=deadline_ns;if(wake-now>UINT64_C(1000000))wake=now+UINT64_C(1000000);
  e=source_wait_slice(m,now,wake,deadline_ns);
  if(e&&e!=ETIMEDOUT){*error=e;source_unlock(m);return 0;}
  source_unlock(m);int native=0;int ok=ssx3_native_actor_service_current(&native);source_lock(m);
  if(!ok){*error=native?native:EIO;source_unlock(m);return 0;}
 }
}
int ssx3_native_execution_manager_stop_timer(struct ssx3_native_execution_manager *m,int *error)
{
 if(!m||!error)return 0;*error=0;source_lock(m);
 if(m->timer_stopped){*error=m->error;source_unlock(m);return !*error;}
 atomic_store(&m->stop_timer,1);
 while(atomic_load(&m->stop_timer)&&!m->error){while(!m->ack_signal&&!m->error){int e=source_wait(m,&m->ack);if(e){retirement_failure(m,e);source_unlock(m);*error=e;return 0;}}m->ack_signal=0;}
 int failure=m->error;int live=m->timer_live;struct ssx3_native_timer_handle timer=m->timer;
 source_unlock(m);
 int e=0;if(failure&&live&&!ssx3_native_timer_cancel(m->timers,timer,&e)&&e!=ENOENT){source_lock(m);retirement_failure(m,e);source_unlock(m);*error=e;return 0;}
 if(failure){source_lock(m);m->timer_live=0;source_unlock(m);}
 if(!ssx3_native_timer_service_wait_context(m->timers,m,&e)){source_lock(m);retirement_failure(m,e);source_unlock(m);*error=e;return 0;}
 source_lock(m);m->timer_stopped=1;source_unlock(m);*error=failure;return !failure;
}
static void execution_retirement_result(struct ssx3_native_execution_manager *m,struct ssx3_native_execution_retirement *out)
{
 source_lock(m);out->operation_error=m->operation_error;out->cleanup_error=m->retirement_error;out->completed=m->joined;source_unlock(m);
}
static int quiesce_continue(struct ssx3_native_execution_manager *m,
 int (*pump)(void *,int *),int (*typed_pump)(void *,int *,struct ssx3_native_execution_pump_outcome *),void *pump_context,int *error,struct ssx3_native_execution_retirement *out)
{
 if(!m||!error||!out)return 0;*error=0;*out=(struct ssx3_native_execution_retirement){0};
 if(pthread_equal(pthread_self(),m->thread)){*error=EDEADLK;return 0;}
 int admission=pthread_mutex_lock(&m->mutex);if(admission){*error=admission;return 0;}
 int reentry=m->source_running&&pthread_equal(m->source_thread,pthread_self());
 source_unlock(m);if(reentry){*error=EDEADLK;return 0;}
 int failure=0;if(!ssx3_native_execution_manager_stop_timer(m,&failure)&&!m->timer_stopped){*error=failure;execution_retirement_result(m,out);return 0;}
 source_lock(m);if(!m->worker_exited){
  m->cleanup_done=0;m->cleanup_error=0;m->cleanup_request=1;
  atomic_store(&m->stop_worker,1);m->work_signal=1;source_work_signal(m);source_ack_broadcast(m);
  while(!m->worker_exited&&!m->cleanup_done){
   if(pump||typed_pump){source_unlock(m);int pump_error=0;struct ssx3_native_execution_pump_outcome child={0};
    int okay=typed_pump?typed_pump(pump_context,&pump_error,&child):pump(pump_context,&pump_error);source_lock(m);
    if(!okay){int e=pump_error?pump_error:EIO;if(typed_pump){operation_failure(m,child.operation_error);retirement_failure(m,child.cleanup_error);}else retirement_failure(m,e);
     source_unlock(m);*error=e;execution_retirement_result(m,out);return 0;}}
   else {int wait_error=source_wait(m,&m->ack);if(wait_error){retirement_failure(m,wait_error);source_unlock(m);*error=wait_error;execution_retirement_result(m,out);return 0;}}
  }
  if(m->cleanup_error){int cleanup=m->cleanup_error;source_unlock(m);*error=cleanup;execution_retirement_result(m,out);return 0;}
  while(!m->worker_exited){int wait_error=source_wait(m,&m->ack);if(wait_error){retirement_failure(m,wait_error);source_unlock(m);*error=wait_error;execution_retirement_result(m,out);return 0;}}
 }
 if(!failure)failure=m->error;source_unlock(m);int e;
 if(!m->joined){e=pthread_join(m->thread,NULL);if(e){source_lock(m);retirement_failure(m,e);source_unlock(m);*error=e;execution_retirement_result(m,out);return 0;}m->joined=1;}
 *error=failure;execution_retirement_result(m,out);return 1;
}
int ssx3_native_execution_manager_quiesce_typed(struct ssx3_native_execution_manager *m,
 int (*pump)(void *,int *,struct ssx3_native_execution_pump_outcome *),void *context,int *error,struct ssx3_native_execution_retirement *out)
{return quiesce_continue(m,NULL,pump,context,error,out);}
int ssx3_native_execution_manager_quiesce_continue(struct ssx3_native_execution_manager *m,
 int (*pump)(void *,int *),void *context,int *error,struct ssx3_native_execution_retirement *out)
{return quiesce_continue(m,pump,NULL,context,error,out);}
int ssx3_native_execution_manager_quiesce(struct ssx3_native_execution_manager *m,
 int (*pump)(void *,int *),void *pump_context,int *error)
{
 struct ssx3_native_execution_retirement out={0};return ssx3_native_execution_manager_quiesce_continue(m,pump,pump_context,error,&out);
}
int ssx3_native_execution_manager_close_continue(struct ssx3_native_execution_manager **owner,int *error,struct ssx3_native_execution_retirement *out)
{
 if(!owner||!*owner||!error||!out)return 0;struct ssx3_native_execution_manager *m=*owner;
 int failure=0;if(!ssx3_native_execution_manager_quiesce_continue(m,NULL,NULL,&failure,out)){*error=failure;return 0;}
 out->completed=0;int e=0;
 if(!m->ack_destroyed){e=pthread_cond_destroy(&m->ack);if(e)goto retained;m->ack_destroyed=1;}
 if(!m->work_destroyed){e=pthread_cond_destroy(&m->work);if(e)goto retained;m->work_destroyed=1;}
 e=pthread_mutex_destroy(&m->mutex);if(e)goto retained;
 if(ssx3_frame_profile_enabled()&&m->clock.active){uint64_t pending=0;int e=ssx3_native_fixed_clock_pending(&m->clock,&pending);
  ssx3_frame_profile_log("NATIVE_FIXED_CLOCK owner=engine numerator=%u denominator=%u completed=%llu cancelled=%llu pending=%llu state_error=%d error=%d\n",m->clock.numerator,m->clock.denominator,(unsigned long long)m->clock.completed,(unsigned long long)m->clock.cancelled,(unsigned long long)pending,e,failure);}
 free(m);*owner=NULL;out->completed=1;*error=failure;return !failure;
retained:
 source_lock(m);retirement_failure(m,e);out->operation_error=m->operation_error;out->cleanup_error=m->retirement_error;source_unlock(m);
 *error=e;return 0;
}
int ssx3_native_execution_manager_close(struct ssx3_native_execution_manager **owner,int *error)
{
 struct ssx3_native_execution_retirement out={0};return ssx3_native_execution_manager_close_continue(owner,error,&out);
}
