#define _POSIX_C_SOURCE 200809L
#include "platform/common/frame_clock.h"
#include "platform/common/time.h"
#include "platform/common/counter.h"
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <xmmintrin.h>
#endif
#define NS UINT64_C(1000000000)
struct ssx3_host_frame_clock {
    struct ssx3_host_frame_clock *next;
    pthread_mutex_t lock;pthread_t creator;
    ssx3_host_frame_clock **owner;
    ssx3_frame_clock_state state;
    ssx3_frame_clock_frame exact,*slot;
    uint64_t period_whole,period_remainder,last_ns,next_receipt,pending_next;
    ssx3_host_timer pacing;
    unsigned live;
};
static pthread_mutex_t registry_lock=PTHREAD_MUTEX_INITIALIZER;
static ssx3_host_frame_clock *registry;
static unsigned controllers;
static ssx3_frame_clock_outcome result(ssx3_frame_clock_code code){
    ssx3_frame_clock_outcome r={.code=code};return r;
}
static ssx3_frame_clock_outcome native_error(int error){
    ssx3_frame_clock_outcome r=result(SSX3_FRAME_CLOCK_NATIVE_ERROR);r.native_error=error;return r;
}
static ssx3_frame_clock_outcome leave(ssx3_host_frame_clock *p,ssx3_frame_clock_outcome r){
    pthread_mutex_unlock(&p->lock);return r;
}
static ssx3_frame_clock_outcome enter(ssx3_host_frame_clock *p){
    int e=pthread_mutex_lock(&registry_lock);if(e)return native_error(e);
    ssx3_host_frame_clock *q=registry;while(q&&q!=p)q=q->next;
    pthread_mutex_unlock(&registry_lock);
    if(!q)return result(SSX3_FRAME_CLOCK_ARGUMENT);
    e=pthread_mutex_trylock(&q->lock);if(e)return e==EBUSY?result(SSX3_FRAME_CLOCK_BUSY):native_error(e);
    if(!q->live||!q->owner||*q->owner!=q)return leave(q,result(SSX3_FRAME_CLOCK_ARGUMENT));
    return result(SSX3_FRAME_CLOCK_OK);
}
static ssx3_frame_clock_outcome rate(const ssx3_frame_clock_prepared *p,uint64_t *whole,uint64_t *rem){
    if(!p||p->version!=1)return result(SSX3_FRAME_CLOCK_ARGUMENT);
    if(p->policy!=SSX3_FRAME_CLOCK_MONOTONIC_ABSOLUTE_V1)return result(SSX3_FRAME_CLOCK_POLICY);
    if(p->mode==SSX3_FRAME_CLOCK_UNCAPPED){
        if(p->rate_numerator||p->rate_denominator)return result(SSX3_FRAME_CLOCK_POLICY);
        *whole=*rem=0;return result(SSX3_FRAME_CLOCK_OK);
    }
    if(p->mode!=SSX3_FRAME_CLOCK_RATE||!p->rate_numerator||p->rate_numerator>NS||
        !p->rate_denominator||p->rate_denominator>NS)return result(SSX3_FRAME_CLOCK_POLICY);
    uint64_t numerator=NS*p->rate_denominator;
    *whole=numerator/p->rate_numerator;*rem=numerator%p->rate_numerator;
    if(!*whole||*whole>10*NS||(*whole==10*NS&&*rem))return result(SSX3_FRAME_CLOCK_RANGE);
    return result(SSX3_FRAME_CLOCK_OK);
}
static ssx3_frame_clock_outcome now(uint64_t *out){
    struct timespec t;int error=ssx3_host_monotonic(&t);if(error)return native_error(error);
    if(t.tv_nsec<0||t.tv_nsec>=1000000000L)return result(SSX3_FRAME_CLOCK_RANGE);
    if(ssx3_host_counter_ns((int64_t)t.tv_sec,(uint32_t)t.tv_nsec,out).code!=SSX3_COUNTER_OK)
        return result(SSX3_FRAME_CLOCK_RANGE);
    return result(SSX3_FRAME_CLOCK_OK);
}
/* floor(i * (whole + remainder/rate_num)), without a wide integer or drift.
 * Overflow here means the mathematical grid point exceeds any uint64 offset. */
static int offset(const ssx3_host_frame_clock *p,uint64_t index,uint64_t *out){
    uint64_t num=p->state.prepared.rate_numerator;
    if(index>UINT64_MAX/p->period_whole)return 0;
    uint64_t n=index*p->period_whole;
    uint64_t groups=index/num,part=index%num;
    if(p->period_remainder&&groups>(UINT64_MAX-n)/p->period_remainder)return 0;
    n+=groups*p->period_remainder;
    uint64_t fraction=(part*p->period_remainder)/num; /* both factors<1e9 */
    if(fraction>UINT64_MAX-n)return 0;
    *out=n+fraction;return 1;
}
static int deadline(const ssx3_host_frame_clock *p,uint64_t index,uint64_t *out){
    uint64_t delta;if(!offset(p,index,&delta)||delta>UINT64_MAX-p->state.origin_ns)return 0;
    *out=p->state.origin_ns+delta;return 1;
}
/* Exact inverse of the floor grid, bounded64 comparisons even after a long
 * suspension. Never iterate once per missed frame or approximate its period. */
static uint64_t latest(const ssx3_host_frame_clock *p,uint64_t wake){
    uint64_t elapsed=wake-p->state.origin_ns,low=0,high=elapsed/p->period_whole;
    while(low<high){
        uint64_t difference=high-low,middle=low+difference/2+difference%2,delta;
        if(offset(p,middle,&delta)&&delta<=elapsed)low=middle;else high=middle-1;
    }
    return low;
}
ssx3_frame_clock_outcome ssx3_host_frame_clock_create(ssx3_host_frame_clock **owner,const ssx3_frame_clock_prepared *p){
    if(!owner||*owner)return result(SSX3_FRAME_CLOCK_ARGUMENT);
    uint64_t whole,rem;ssx3_frame_clock_outcome r=rate(p,&whole,&rem);if(r.code)return r;
    if((time_t)-1>(time_t)0||sizeof(time_t)!=sizeof(int64_t))return result(SSX3_FRAME_CLOCK_POLICY);
    struct timespec res;uint64_t resolution,origin;
    int error=ssx3_host_resolution(&res);if(error)return native_error(error);
    if(res.tv_nsec<0||res.tv_nsec>=1000000000L||
        ssx3_host_counter_ns((int64_t)res.tv_sec,(uint32_t)res.tv_nsec,&resolution).code!=SSX3_COUNTER_OK||!resolution)
        return result(SSX3_FRAME_CLOCK_RANGE);
    r=now(&origin);if(r.code)return r;
    ssx3_host_frame_clock *s=calloc(1,sizeof *s);if(!s)return result(SSX3_FRAME_CLOCK_RESOURCES);
    error=pthread_mutex_init(&s->lock,NULL);if(error){free(s);return native_error(error);}
    error=pthread_mutex_lock(&registry_lock);if(error){pthread_mutex_destroy(&s->lock);free(s);return native_error(error);}
    if(controllers==64){pthread_mutex_unlock(&registry_lock);pthread_mutex_destroy(&s->lock);free(s);return result(SSX3_FRAME_CLOCK_RESOURCES);}
    s->state.owner_generation=++controllers;s->state.epoch=1;s->state.origin_ns=origin;
    s->state.next_schedule_index=1;s->state.resolution_ns=resolution;s->state.prepared=*p;
    s->period_whole=whole;s->period_remainder=rem;s->last_ns=origin;s->next_receipt=1;
    s->owner=owner;s->creator=pthread_self();s->live=1;s->next=registry;registry=s;*owner=s;
    pthread_mutex_unlock(&registry_lock);return result(SSX3_FRAME_CLOCK_OK);
}
ssx3_frame_clock_outcome ssx3_host_frame_clock_get_state(ssx3_host_frame_clock *p,ssx3_frame_clock_state *out){
    if(!out)return result(SSX3_FRAME_CLOCK_ARGUMENT);
    ssx3_frame_clock_outcome r=enter(p);if(r.code)return r;
    *out=p->state;return leave(p,result(SSX3_FRAME_CLOCK_OK));
}
static ssx3_frame_clock_outcome frame_clock_admit(ssx3_host_frame_clock *p,ssx3_frame_clock_frame *out,unsigned blocking,const struct ssx3_frame_wait_service *service){
    if(!out)return result(SSX3_FRAME_CLOCK_ARGUMENT);
    ssx3_frame_clock_outcome r=enter(p);if(r.code)return r;
    if(p->state.pending)return leave(p,result(SSX3_FRAME_CLOCK_BUSY));
    if(p->state.paused)return leave(p,result(SSX3_FRAME_CLOCK_PAUSED));
    ssx3_frame_clock_frame f;memset(&f,0,sizeof f);
    if(memcmp(out,&f,sizeof f))return leave(p,result(SSX3_FRAME_CLOCK_ARGUMENT));
    if(p->next_receipt==UINT64_MAX||p->state.acknowledged==UINT64_MAX||p->state.next_schedule_index==UINT64_MAX)
        return leave(p,result(SSX3_FRAME_CLOCK_RANGE));
    f.owner_generation=p->state.owner_generation;f.epoch=p->state.epoch;
    f.receipt_id=p->next_receipt;f.schedule_index=p->state.next_schedule_index;
    if(p->state.prepared.mode==SSX3_FRAME_CLOCK_RATE){
        if(!deadline(p,f.schedule_index,&f.deadline_ns))return leave(p,result(SSX3_FRAME_CLOCK_RANGE));
        f.deadline_valid=1;
    }
    r=now(&f.wait_started_ns);if(r.code)return leave(p,r);
    if(f.wait_started_ns<p->last_ns)return leave(p,result(SSX3_FRAME_CLOCK_RANGE));
    if(f.deadline_valid&&!blocking&&f.wait_started_ns<f.deadline_ns)
        return leave(p,result(SSX3_FRAME_CLOCK_BUSY));
    if(f.deadline_valid&&blocking){
        uint64_t alarm=f.deadline_ns;
#ifdef _WIN32
        if(p->period_whole<=NS/120&&alarm>f.wait_started_ns){
            uint64_t remaining=alarm-f.wait_started_ns;
            alarm-=remaining<700000?remaining:700000;
        }
#endif
        uint64_t current=f.wait_started_ns;
        if(service&&service->run&&alarm>current){
            uint64_t until=alarm;
#ifdef _WIN32
            until-=alarm-current>1500000?1500000:alarm-current;
#endif
            if(until>current){
                int e=service->run(service->context,until);
                if(e)return leave(p,native_error(e));
                r=now(&current);if(r.code)return leave(p,r);
            }
        }
        int error=current<alarm?ssx3_host_sleep_until(&p->pacing,alarm):0;
        if(error)return leave(p,native_error(error));
#ifdef _WIN32
        if(alarm<f.deadline_ns){
            uint64_t observed;
            for(;;){
                r=now(&observed);if(r.code)return leave(p,r);
                if(observed<alarm)return leave(p,result(SSX3_FRAME_CLOCK_RANGE));
                if(observed>=f.deadline_ns)break;
                _mm_pause();
            }
        }
#endif
        f.wait_called=1;
    }
    r=now(&f.wake_ns);if(r.code)return leave(p,r);
    if(f.wake_ns<f.wait_started_ns||(f.deadline_valid&&f.wake_ns<f.deadline_ns))
        return leave(p,result(SSX3_FRAME_CLOCK_RANGE));
    f.wait_duration_ns=f.wake_ns-f.wait_started_ns;
    uint64_t next=f.schedule_index+1;
    if(f.deadline_valid){
        f.lateness_ns=f.wake_ns-f.deadline_ns;
        uint64_t last=latest(p,f.wake_ns);
        if(last<f.schedule_index||last==UINT64_MAX)return leave(p,result(SSX3_FRAME_CLOCK_RANGE));
        f.missed_deadlines=last-f.schedule_index;next=last+1;
        uint64_t next_deadline;if(!deadline(p,next,&next_deadline))return leave(p,result(SSX3_FRAME_CLOCK_RANGE));
    }
    memcpy(&p->exact,&f,sizeof f);memcpy(out,&f,sizeof f);p->slot=out;p->pending_next=next;
    p->state.pending=1;p->last_ns=f.wake_ns;p->next_receipt++;
    return leave(p,result(SSX3_FRAME_CLOCK_OK));
}
ssx3_frame_clock_outcome ssx3_host_frame_clock_wait(ssx3_host_frame_clock *p,ssx3_frame_clock_frame *out){
 return frame_clock_admit(p,out,1,NULL);
}
ssx3_frame_clock_outcome ssx3_host_frame_clock_wait_servicing(ssx3_host_frame_clock *p,ssx3_frame_clock_frame *out,const struct ssx3_frame_wait_service *service){
 return frame_clock_admit(p,out,1,service);
}
ssx3_frame_clock_outcome ssx3_host_frame_clock_poll(ssx3_host_frame_clock *p,ssx3_frame_clock_frame *out){
 return frame_clock_admit(p,out,0,NULL);
}
ssx3_frame_clock_outcome ssx3_host_frame_clock_acknowledge(ssx3_host_frame_clock *p,ssx3_frame_clock_frame *frame){
    if(!frame)return result(SSX3_FRAME_CLOCK_ARGUMENT);
    ssx3_frame_clock_outcome r=enter(p);if(r.code)return r;
    if(!p->state.pending||p->slot!=frame||memcmp(frame,&p->exact,sizeof *frame))return leave(p,result(SSX3_FRAME_CLOCK_STALE));
    p->state.next_schedule_index=p->pending_next;p->state.acknowledged++;p->state.pending=0;
    p->pending_next=0;p->slot=NULL;memset(&p->exact,0,sizeof p->exact);memset(frame,0,sizeof *frame);
    r=result(SSX3_FRAME_CLOCK_OK);r.consumed=1;return leave(p,r);
}
ssx3_frame_clock_outcome ssx3_host_frame_clock_pause(ssx3_host_frame_clock *p){
    ssx3_frame_clock_outcome r=enter(p);if(r.code)return r;
    if(p->state.pending||p->state.active_alarms)return leave(p,result(SSX3_FRAME_CLOCK_BUSY));
    if(p->state.paused)return leave(p,result(SSX3_FRAME_CLOCK_STATE));
    p->state.paused=1;return leave(p,result(SSX3_FRAME_CLOCK_OK));
}
static ssx3_frame_clock_outcome restart(ssx3_host_frame_clock *p,const ssx3_frame_clock_prepared *prepared,unsigned paused){
    if(p->state.pending||p->state.active_alarms)return leave(p,result(SSX3_FRAME_CLOCK_BUSY));
    uint64_t whole,rem;ssx3_frame_clock_outcome r=rate(prepared,&whole,&rem);if(r.code)return leave(p,r);
    if(p->state.epoch==UINT64_MAX)return leave(p,result(SSX3_FRAME_CLOCK_RANGE));
    uint64_t t;r=now(&t);if(r.code)return leave(p,r);
    if(t<p->last_ns)return leave(p,result(SSX3_FRAME_CLOCK_RANGE));
    p->state.epoch++;p->state.origin_ns=t;p->state.next_schedule_index=1;p->state.paused=paused;
    p->state.prepared=*prepared;p->period_whole=whole;p->period_remainder=rem;p->last_ns=t;
    return leave(p,result(SSX3_FRAME_CLOCK_OK));
}
ssx3_frame_clock_outcome ssx3_host_frame_clock_resume(ssx3_host_frame_clock *p){
    ssx3_frame_clock_outcome r=enter(p);if(r.code)return r;
    if(p->state.pending||p->state.active_alarms)return leave(p,result(SSX3_FRAME_CLOCK_BUSY));
    if(!p->state.paused)return leave(p,result(SSX3_FRAME_CLOCK_STATE));
    return restart(p,&p->state.prepared,0);
}
ssx3_frame_clock_outcome ssx3_host_frame_clock_reset(ssx3_host_frame_clock *p,const ssx3_frame_clock_prepared *prepared){
    ssx3_frame_clock_outcome r=enter(p);if(r.code)return r;return restart(p,prepared,0);
}
ssx3_frame_clock_outcome ssx3_host_frame_clock_set_rate(ssx3_host_frame_clock *p,const ssx3_frame_clock_prepared *prepared){
    ssx3_frame_clock_outcome r=enter(p);if(r.code)return r;return restart(p,prepared,p->state.paused);
}
ssx3_frame_clock_outcome ssx3_host_frame_clock_destroy(ssx3_host_frame_clock **owner){
    if(!owner)return result(SSX3_FRAME_CLOCK_ARGUMENT);
    ssx3_host_frame_clock *p=*owner;ssx3_frame_clock_outcome r=enter(p);if(r.code)return r;
    if(p->owner!=owner)return leave(p,result(SSX3_FRAME_CLOCK_STALE));
    if(p->state.pending||p->state.active_alarms)return leave(p,result(SSX3_FRAME_CLOCK_BUSY));
    int error=ssx3_host_timer_close(&p->pacing);if(error)return leave(p,native_error(error));
    p->live=0;p->owner=NULL;*owner=NULL;r=result(SSX3_FRAME_CLOCK_OK);r.consumed=1;return leave(p,r);
}

/* Alarm pointers are authenticated in a nonreused registry before dereference.
 * Registry lock is never held across native timer operations or clock lock. */
struct ssx3_host_clock_alarm {
 struct ssx3_host_clock_alarm *next;
 ssx3_host_clock_alarm **owner;ssx3_host_frame_clock *clock;
 pthread_t thread;uint64_t birth,generation;unsigned bound,live,used,runtime_waiting;
 ssx3_host_timer timer;ssx3_clock_alarm_receipt exact,*slot;
};
static ssx3_host_clock_alarm *alarms;
static uint64_t alarm_count,alarm_birth_count;
static _Thread_local uint64_t alarm_thread_birth;
static ssx3_frame_clock_outcome alarm_enter(ssx3_host_clock_alarm *a,unsigned binding){
 int e=pthread_mutex_lock(&registry_lock);if(e)return native_error(e);
 ssx3_host_clock_alarm *q=alarms;while(q&&q!=a)q=q->next;
 pthread_mutex_unlock(&registry_lock);
 if(!q)return result(SSX3_FRAME_CLOCK_ARGUMENT);
 ssx3_frame_clock_outcome r=enter(q->clock);if(r.code)return r;
 if(!q->live||!q->owner||*q->owner!=q)return leave(q->clock,result(SSX3_FRAME_CLOCK_STALE));
 if(!binding&&(!q->bound||q->birth!=alarm_thread_birth||!pthread_equal(q->thread,pthread_self())))
  return leave(q->clock,result(SSX3_FRAME_CLOCK_THREAD));
 return result(SSX3_FRAME_CLOCK_OK);
}
ssx3_frame_clock_outcome ssx3_host_frame_clock_alarm_open(ssx3_host_frame_clock *p,ssx3_host_clock_alarm **out){
 if(!out||*out)return result(SSX3_FRAME_CLOCK_ARGUMENT);
 ssx3_frame_clock_outcome r=enter(p);if(r.code)return r;
 if(!pthread_equal(p->creator,pthread_self()))return leave(p,result(SSX3_FRAME_CLOCK_THREAD));
 if(p->state.paused)return leave(p,result(SSX3_FRAME_CLOCK_PAUSED));
 ssx3_host_clock_alarm *a=calloc(1,sizeof *a);if(!a)return leave(p,result(SSX3_FRAME_CLOCK_RESOURCES));
 int e=pthread_mutex_lock(&registry_lock);if(e){free(a);return leave(p,native_error(e));}
 if(alarm_count==128){pthread_mutex_unlock(&registry_lock);free(a);return leave(p,result(SSX3_FRAME_CLOCK_RESOURCES));}
 e=ssx3_host_timer_open(&a->timer);
 if(e){pthread_mutex_unlock(&registry_lock);free(a);return leave(p,native_error(e));}
 a->generation=++alarm_count;a->owner=out;a->clock=p;a->live=1;
 a->next=alarms;alarms=a;p->state.active_alarms++;*out=a;
 pthread_mutex_unlock(&registry_lock);return leave(p,result(SSX3_FRAME_CLOCK_OK));
}
ssx3_frame_clock_outcome ssx3_host_clock_alarm_bind(ssx3_host_clock_alarm *a){
 ssx3_frame_clock_outcome r=alarm_enter(a,1);if(r.code)return r;ssx3_host_frame_clock *p=a->clock;
 if(a->bound)return leave(p,result(SSX3_FRAME_CLOCK_STATE));
 if(!alarm_thread_birth){int e=pthread_mutex_lock(&registry_lock);if(e)return leave(p,native_error(e));
  if(alarm_birth_count!=UINT64_MAX)alarm_thread_birth=++alarm_birth_count;
  pthread_mutex_unlock(&registry_lock);if(!alarm_thread_birth)return leave(p,result(SSX3_FRAME_CLOCK_RESOURCES));}
 a->thread=pthread_self();a->birth=alarm_thread_birth;a->bound=1;return leave(p,result(SSX3_FRAME_CLOCK_OK));
}
/* Runtime callers serialize the real parent mutex instead of treating
 * ordinary clock contention with MAIN as a backend refusal. The active
 * child is an actual lifetime hold on that parent. */
static ssx3_frame_clock_outcome runtime_alarm_enter(ssx3_host_clock_alarm *a,unsigned binding){
 int e=pthread_mutex_lock(&registry_lock);if(e)return native_error(e);
 ssx3_host_clock_alarm *q=alarms;while(q&&q!=a)q=q->next;
 pthread_mutex_unlock(&registry_lock);if(!q)return result(SSX3_FRAME_CLOCK_ARGUMENT);
 e=pthread_mutex_lock(&q->clock->lock);if(e)return native_error(e);
 if(!q->live||!q->owner||*q->owner!=q||!q->clock->live)
  return leave(q->clock,result(SSX3_FRAME_CLOCK_STALE));
 if(!binding&&(!q->bound||q->birth!=alarm_thread_birth||!pthread_equal(q->thread,pthread_self())))
  return leave(q->clock,result(SSX3_FRAME_CLOCK_THREAD));
 return result(SSX3_FRAME_CLOCK_OK);
}
ssx3_frame_clock_outcome ssx3_host_clock_alarm_bind_runtime(ssx3_host_clock_alarm *a){
 ssx3_frame_clock_outcome r=runtime_alarm_enter(a,1);if(r.code)return r;ssx3_host_frame_clock *p=a->clock;
 if(a->bound)return leave(p,result(SSX3_FRAME_CLOCK_STATE));
 if(!alarm_thread_birth){int e=pthread_mutex_lock(&registry_lock);if(e)return leave(p,native_error(e));
  if(alarm_birth_count!=UINT64_MAX)alarm_thread_birth=++alarm_birth_count;
  pthread_mutex_unlock(&registry_lock);if(!alarm_thread_birth)return leave(p,result(SSX3_FRAME_CLOCK_RESOURCES));}
 a->thread=pthread_self();a->birth=alarm_thread_birth;a->bound=1;return leave(p,result(SSX3_FRAME_CLOCK_OK));
}
ssx3_frame_clock_outcome ssx3_host_clock_alarm_destroy_runtime(ssx3_host_clock_alarm **out){
 if(!out)return result(SSX3_FRAME_CLOCK_ARGUMENT);
 ssx3_host_clock_alarm *a=*out;ssx3_frame_clock_outcome r=runtime_alarm_enter(a,0);if(r.code)return r;
 ssx3_host_frame_clock *p=a->clock;
 if(a->owner!=out)return leave(p,result(SSX3_FRAME_CLOCK_STALE));
 if(a->runtime_waiting||a->used)return leave(p,result(SSX3_FRAME_CLOCK_BUSY));
 int e=ssx3_host_timer_close(&a->timer);if(e&&a->timer.open)return leave(p,native_error(e));
 a->live=0;a->owner=NULL;*out=NULL;p->state.active_alarms--;
 r=e?native_error(e):result(SSX3_FRAME_CLOCK_OK);r.consumed=1;return leave(p,r);
}
/* Runtime native scheduling wait on the same clock. The child retains the
 * clock; its bound consumer serializes wait/cancel/destroy. No parent frame
 * receipt, presentation ACK, or Xbox interrupt/vblank is created. */
ssx3_frame_clock_outcome ssx3_host_clock_alarm_wait_next(ssx3_host_clock_alarm *a){
 ssx3_frame_clock_outcome r=runtime_alarm_enter(a,0);if(r.code)return r;
 ssx3_host_frame_clock *p=a->clock;
 if(a->used||a->runtime_waiting||p->state.paused||
    p->state.prepared.mode!=SSX3_FRAME_CLOCK_RATE)
  return leave(p,result(SSX3_FRAME_CLOCK_STATE));
 uint64_t current=0,target=0;r=now(&current);if(r.code)return leave(p,r);
 if(current<p->state.origin_ns||current<p->last_ns)return leave(p,result(SSX3_FRAME_CLOCK_RANGE));
 uint64_t index=latest(p,current);
 if(index==UINT64_MAX||!deadline(p,index+1,&target)||target<=current||target/NS>INT64_MAX)
  return leave(p,result(SSX3_FRAME_CLOCK_RANGE));
 int e=ssx3_host_timer_arm(&a->timer,target);if(e)return leave(p,native_error(e));
 a->runtime_waiting=1;leave(p,result(SSX3_FRAME_CLOCK_OK));
 uint64_t count=0,wake=0;
 e=ssx3_host_timer_read(&a->timer,target,1,&count);
 if(!e){r=now(&wake);if(r.code)e=r.native_error?r.native_error:EIO;else if(wake<target)e=ERANGE;}
 int lock_error=pthread_mutex_lock(&p->lock);if(lock_error)return native_error(lock_error);
 if(!a->live||!a->owner||*a->owner!=a||!a->runtime_waiting||!a->timer.open)
  return leave(p,result(SSX3_FRAME_CLOCK_STALE));
 if(e){int stopped=ssx3_host_timer_cancel(&a->timer);
  if(stopped)return leave(p,native_error(stopped));
  a->runtime_waiting=0;return leave(p,native_error(e));}
 a->runtime_waiting=0;if(wake>p->last_ns)p->last_ns=wake;
 return leave(p,result(SSX3_FRAME_CLOCK_OK));
}
ssx3_frame_clock_outcome ssx3_host_clock_alarm_cancel_runtime(ssx3_host_clock_alarm *a){
 ssx3_frame_clock_outcome r=runtime_alarm_enter(a,0);if(r.code)return r;
 ssx3_host_frame_clock *p=a->clock;
 if(!a->runtime_waiting)return leave(p,result(SSX3_FRAME_CLOCK_OK));
 int e=ssx3_host_timer_cancel(&a->timer);if(e)return leave(p,native_error(e));
 a->runtime_waiting=0;return leave(p,result(SSX3_FRAME_CLOCK_OK));
}
ssx3_frame_clock_outcome ssx3_host_clock_alarm_sample(ssx3_host_clock_alarm *a,ssx3_clock_alarm_sample *out){
 if(!out)return result(SSX3_FRAME_CLOCK_ARGUMENT);
 ssx3_frame_clock_outcome r=alarm_enter(a,0);if(r.code)return r;ssx3_host_frame_clock *p=a->clock;
 ssx3_clock_alarm_sample s={p->state.owner_generation,p->state.epoch,p->state.origin_ns,0,p->state.resolution_ns};
 r=now(&s.now_ns);if(r.code)return leave(p,r);
 if(s.now_ns<p->last_ns)return leave(p,result(SSX3_FRAME_CLOCK_RANGE));
 p->last_ns=s.now_ns;*out=s;return leave(p,result(SSX3_FRAME_CLOCK_OK));
}
ssx3_frame_clock_outcome ssx3_host_clock_alarm_arm(ssx3_host_clock_alarm *a,uint64_t delay,ssx3_clock_alarm_receipt *out){
 if(!out||!delay)return result(SSX3_FRAME_CLOCK_ARGUMENT);
 ssx3_frame_clock_outcome r=alarm_enter(a,0);if(r.code)return r;ssx3_host_frame_clock *p=a->clock;
 ssx3_clock_alarm_receipt f={0};if(a->used||a->runtime_waiting)return leave(p,result(SSX3_FRAME_CLOCK_STATE));
 if(memcmp(out,&f,sizeof f))return leave(p,result(SSX3_FRAME_CLOCK_ARGUMENT));
 r=now(&f.armed_ns);if(r.code)return leave(p,r);
 if(f.armed_ns<p->last_ns||delay>UINT64_MAX-f.armed_ns)return leave(p,result(SSX3_FRAME_CLOCK_RANGE));
 f.deadline_ns=f.armed_ns+delay;
 if(f.deadline_ns/NS>INT64_MAX)return leave(p,result(SSX3_FRAME_CLOCK_RANGE));
 int e=ssx3_host_timer_arm(&a->timer,f.deadline_ns);if(e)return leave(p,native_error(e));
 f.owner_generation=p->state.owner_generation;f.epoch=p->state.epoch;f.alarm_generation=a->generation;f.arm_id=1;f.armed=1;
 a->used=1;a->slot=out;memcpy(&a->exact,&f,sizeof f);memcpy(out,&f,sizeof f);p->last_ns=f.armed_ns;
 return leave(p,result(SSX3_FRAME_CLOCK_OK));
}
static int alarm_receipt(ssx3_host_clock_alarm *a,ssx3_clock_alarm_receipt *f){
 return f&&a->slot==f&&!memcmp(f,&a->exact,sizeof *f);
}
ssx3_frame_clock_outcome ssx3_host_clock_alarm_due(ssx3_host_clock_alarm *a,ssx3_clock_alarm_receipt *f){
 ssx3_frame_clock_outcome r=alarm_enter(a,0);if(r.code)return r;ssx3_host_frame_clock *p=a->clock;
 if(!alarm_receipt(a,f))return leave(p,result(SSX3_FRAME_CLOCK_STALE));
 if(f->due||f->cancelled||f->retired)return leave(p,result(SSX3_FRAME_CLOCK_STATE));
 uint64_t count=0;int e=ssx3_host_timer_read(&a->timer,f->deadline_ns,0,&count);
 if(count){a->exact.expirations=count;*f=a->exact;}
 if(e){r=e==EAGAIN?result(SSX3_FRAME_CLOCK_BUSY):native_error(e);r.native_error=e;return leave(p,r);}
 uint64_t t=0;r=now(&t);if(r.code)return leave(p,r);
 a->exact.observed_ns=t;*f=a->exact;
 if(t<f->deadline_ns||t<p->last_ns)return leave(p,result(SSX3_FRAME_CLOCK_RANGE));
 a->exact.due=1;*f=a->exact;p->last_ns=t;return leave(p,result(SSX3_FRAME_CLOCK_OK));
}
ssx3_frame_clock_outcome ssx3_host_clock_alarm_cancel(ssx3_host_clock_alarm *a,ssx3_clock_alarm_receipt *f){
 ssx3_frame_clock_outcome r=alarm_enter(a,0);if(r.code)return r;ssx3_host_frame_clock *p=a->clock;
 if(!alarm_receipt(a,f))return leave(p,result(SSX3_FRAME_CLOCK_STALE));
 if(f->due||f->cancelled||f->retired)return leave(p,result(SSX3_FRAME_CLOCK_STATE));
 int e=ssx3_host_timer_cancel(&a->timer);if(e)return leave(p,native_error(e));
 a->exact.cancelled=1;*f=a->exact;return leave(p,result(SSX3_FRAME_CLOCK_OK));
}
ssx3_frame_clock_outcome ssx3_host_clock_alarm_retire(ssx3_host_clock_alarm *a,ssx3_clock_alarm_receipt *f){
 ssx3_frame_clock_outcome r=alarm_enter(a,0);if(r.code)return r;ssx3_host_frame_clock *p=a->clock;
 if(!alarm_receipt(a,f))return leave(p,result(SSX3_FRAME_CLOCK_STALE));
 if((!f->due&&!f->cancelled)||f->retired)return leave(p,result(SSX3_FRAME_CLOCK_STATE));
 int e=ssx3_host_timer_close(&a->timer);if(e&&a->timer.open)return leave(p,native_error(e));
 a->exact.retired=1;*f=a->exact;a->slot=NULL;
 r=e?native_error(e):result(SSX3_FRAME_CLOCK_OK);r.consumed=1;return leave(p,r);
}
ssx3_frame_clock_outcome ssx3_host_clock_alarm_destroy(ssx3_host_clock_alarm **out){
 if(!out)return result(SSX3_FRAME_CLOCK_ARGUMENT);
 ssx3_host_clock_alarm *a=*out;ssx3_frame_clock_outcome r=alarm_enter(a,1);if(r.code)return r;ssx3_host_frame_clock *p=a->clock;
 if(a->owner!=out)return leave(p,result(SSX3_FRAME_CLOCK_STALE));
 if(a->bound?(a->birth!=alarm_thread_birth||!pthread_equal(a->thread,pthread_self())):!pthread_equal(p->creator,pthread_self()))
  return leave(p,result(SSX3_FRAME_CLOCK_THREAD));
 if(a->runtime_waiting||(a->used&&!a->exact.retired))return leave(p,result(SSX3_FRAME_CLOCK_BUSY));
 int e=ssx3_host_timer_close(&a->timer);if(e&&a->timer.open)return leave(p,native_error(e));
 a->live=0;a->owner=NULL;*out=NULL;p->state.active_alarms--;
 r=e?native_error(e):result(SSX3_FRAME_CLOCK_OK);r.consumed=1;return leave(p,r);
}
