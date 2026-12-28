#define _POSIX_C_SOURCE 200809L
#include "services/process/draw_budget.h"
#include "platform/common/time.h"
#include "services/process/fixed_clock.h"
#include <errno.h>
#include <time.h>
#define SECOND UINT64_C(1000000000)
static int valid(const struct ssx3_native_fixed_clock *c)
{
 return c&&c->active==1&&c->paused<=1&&c->numerator&&c->numerator<=SECOND&&
  c->denominator&&c->denominator<=SECOND&&c->last_ns>=c->origin_ns&&
  (!c->paused||(c->pause_ns>=c->origin_ns&&c->pause_ns<=c->last_ns));
}
int ssx3_native_fixed_clock_now(uint64_t *out)
{
 if(!out)return EINVAL;
 struct timespec t;int clock_error=ssx3_host_monotonic(&t);if(clock_error)return clock_error;
 if(t.tv_sec<0||t.tv_nsec<0||t.tv_nsec>=1000000000L)return ERANGE;
 if((uint64_t)t.tv_sec>(UINT64_MAX-(uint64_t)t.tv_nsec)/SECOND)return EOVERFLOW;
 *out=(uint64_t)t.tv_sec*SECOND+(uint64_t)t.tv_nsec;return 0;
}
int ssx3_native_fixed_clock_start(struct ssx3_native_fixed_clock *c,uint64_t now,uint32_t numerator,uint32_t denominator)
{
 if(!c||!numerator||numerator>SECOND||!denominator||denominator>SECOND)return EINVAL;
 if(c->active)return EBUSY;
 uint64_t period=SECOND*denominator;
 if(period>(uint64_t)numerator*10*SECOND)return ERANGE;
 *c=(struct ssx3_native_fixed_clock){.origin_ns=now,.last_ns=now,.numerator=numerator,.denominator=denominator,.active=1};return 0;
}
int ssx3_native_fixed_clock_pending(const struct ssx3_native_fixed_clock *c,uint64_t *out)
{
 if(!valid(c)||!out)return EINVAL;
 uint64_t elapsed=(c->paused?c->pause_ns:c->last_ns)-c->origin_ns;
 __uint128_t earned=(__uint128_t)elapsed*c->numerator/(SECOND*c->denominator);
 if(c->cancelled>UINT64_MAX-c->completed||earned>UINT64_MAX||earned<c->completed+c->cancelled)return EOVERFLOW;
 *out=(uint64_t)earned-c->completed-c->cancelled;return 0;
}
int ssx3_native_fixed_clock_observe(struct ssx3_native_fixed_clock *c,uint64_t now,uint64_t *out)
{
 if(!valid(c)||!out)return EINVAL;
 if(now<c->last_ns)return ERANGE;
 struct ssx3_native_fixed_clock next=*c;next.last_ns=now;
 uint64_t pending;int e=ssx3_native_fixed_clock_pending(&next,&pending);if(e)return e;
 *c=next;*out=pending;return 0;
}
int ssx3_native_fixed_clock_complete(struct ssx3_native_fixed_clock *c,uint64_t count)
{
 uint64_t pending;int e=ssx3_native_fixed_clock_pending(c,&pending);if(e)return e;
 if(count>pending)return EAGAIN;
 c->completed+=count;return 0;
}
int ssx3_native_fixed_clock_cancel(struct ssx3_native_fixed_clock *c,uint64_t count)
{
 uint64_t pending;int e=ssx3_native_fixed_clock_pending(c,&pending);if(e)return e;
 if(count>pending)return EAGAIN;
 c->cancelled+=count;return 0;
}
static int deadline_after(const struct ssx3_native_fixed_clock *c,uint64_t index,uint64_t *out)
{
 if(!valid(c)||!out)return EINVAL;
 if(c->paused)return EBUSY;
 if(index==UINT64_MAX)return EOVERFLOW;
 __uint128_t offset=((__uint128_t)(index+1)*SECOND*c->denominator+c->numerator-1)/c->numerator;
 if(offset>UINT64_MAX-c->origin_ns)return EOVERFLOW;
 *out=c->origin_ns+(uint64_t)offset;return 0;
}
int ssx3_native_fixed_clock_deadline(const struct ssx3_native_fixed_clock *c,uint64_t *out)
{
 uint64_t pending;int e=ssx3_native_fixed_clock_pending(c,&pending);if(e)return e;
 return deadline_after(c,c->completed+c->cancelled,out);
}
static int delay_ms(const struct ssx3_native_fixed_clock *c,uint64_t index,uint32_t *out)
{
 if(!out)return EINVAL;
 uint64_t deadline;int e=deadline_after(c,index,&deadline);if(e)return e;
 uint64_t delta=deadline>c->last_ns?deadline-c->last_ns:0;
 uint64_t ms=delta/1000000+(delta%1000000!=0);
 if(ms>UINT32_MAX)return EOVERFLOW;
 *out=ms?(uint32_t)ms:1;return 0;
}
int ssx3_native_fixed_clock_delay_ms(const struct ssx3_native_fixed_clock *c,uint32_t *out)
{
 uint64_t pending;int e=ssx3_native_fixed_clock_pending(c,&pending);if(e)return e;
 return delay_ms(c,c->completed+c->cancelled,out);
}
int ssx3_native_fixed_clock_poll_delay_ms(const struct ssx3_native_fixed_clock *c,uint32_t *out)
{
 uint64_t pending;int e=ssx3_native_fixed_clock_pending(c,&pending);if(e)return e;
 return delay_ms(c,c->completed+c->cancelled+pending,out);
}
int ssx3_native_fixed_clock_pause(struct ssx3_native_fixed_clock *c,uint64_t now)
{
 uint64_t pending;struct ssx3_native_fixed_clock next;
 if(!valid(c))return EINVAL;next=*c;
 int e=ssx3_native_fixed_clock_observe(&next,now,&pending);if(e)return e;
 if(!next.paused){next.pause_ns=now;next.paused=1;}
 *c=next;return 0;
}
int ssx3_native_fixed_clock_resume(struct ssx3_native_fixed_clock *c,uint64_t now)
{
 if(!valid(c))return EINVAL;
 if(!c->paused)return EBUSY;
 if(now<c->last_ns)return ERANGE;
 uint64_t paused=now-c->pause_ns;
 if(paused>UINT64_MAX-c->origin_ns)return EOVERFLOW;
 c->origin_ns+=paused;c->last_ns=now;c->pause_ns=0;c->paused=0;return 0;
}
int ssx3_native_fixed_clock_pause_at(struct ssx3_native_fixed_clock *c,uint64_t boundary)
{
 if(!valid(c)||boundary<c->origin_ns)return EINVAL;
 if(c->paused)return boundary>=c->pause_ns?0:ERANGE;
 struct ssx3_native_fixed_clock next=*c;
 next.pause_ns=boundary;next.paused=1;if(next.last_ns<boundary)next.last_ns=boundary;
 uint64_t pending;int e=ssx3_native_fixed_clock_pending(&next,&pending);if(e)return e;
 *c=next;return 0;
}
int ssx3_native_fixed_clock_resume_at(struct ssx3_native_fixed_clock *c,uint64_t boundary)
{
 if(!valid(c)||!c->paused)return EINVAL;
 if(boundary<c->pause_ns)return ERANGE;
 uint64_t duration=boundary-c->pause_ns;if(duration>UINT64_MAX-c->origin_ns)return EOVERFLOW;
 struct ssx3_native_fixed_clock next=*c;next.origin_ns+=duration;
 if(next.last_ns<boundary)next.last_ns=boundary;next.pause_ns=0;next.paused=0;
 uint64_t pending;int e=ssx3_native_fixed_clock_pending(&next,&pending);if(e)return e;
 *c=next;return 0;
}
int ssx3_native_fixed_clock_from_step(struct ssx3_native_fixed_clock *out,uint64_t end,uint64_t step,uint32_t rate)
{
 if(!out||!step||!rate||rate>SECOND)return EINVAL;
 __uint128_t elapsed=((__uint128_t)step*SECOND+rate-1)/rate;
 if(elapsed>end)return ERANGE;
 struct ssx3_native_fixed_clock clock={0};
 int e=ssx3_native_fixed_clock_start(&clock,end-(uint64_t)elapsed,rate,1);if(e)return e;
 uint64_t due=0;e=ssx3_native_fixed_clock_observe(&clock,end,&due);if(e)return e;
 if(due!=step)return ESTALE;
 e=ssx3_native_fixed_clock_complete(&clock,step);if(e)return e;
 *out=clock;return 0;
}
int ssx3_native_fixed_clock_present_step(struct ssx3_native_fixed_clock *clock,uint64_t deadline,
 uint64_t observed,uint64_t step,uint32_t rate,int *restarted)
{
 if(!clock||!restarted||!deadline||deadline>observed)return EINVAL;
 struct ssx3_native_fixed_clock next={0};
 int e=ssx3_native_fixed_clock_from_step(&next,deadline,step,rate);if(e)return e;
 int continuous=valid(clock)&&clock->numerator==rate&&clock->denominator==1&&!clock->paused&&
  !clock->cancelled&&clock->completed==step-1&&observed>=clock->last_ns;
 if(continuous){
  uint64_t expected;e=ssx3_native_fixed_clock_deadline(clock,&expected);if(e)return e;
  uint64_t difference=expected>deadline?expected-deadline:deadline-expected;
  continuous=difference<=1&&expected<=observed;
  if(continuous)next.origin_ns=clock->origin_ns;
 }
 next.last_ns=observed;
 *clock=next;*restarted=!continuous;return 0;
}
int ssx3_native_fixed_clock_frame(const struct ssx3_native_fixed_clock *physics,uint64_t now,
 uint32_t numerator,uint32_t denominator,int source,unsigned uncapped,struct ssx3_native_present_time *out)
{
 if(!out||!valid(physics))return EINVAL;
 if(physics->paused)return EBUSY;
 struct ssx3_native_fixed_clock observed=*physics,render={0};
 uint64_t debt,slot;
 int e=ssx3_native_fixed_clock_observe(&observed,now,&debt);if(e)return e;
 uint64_t sample=now;
 if(debt){
  if(!source)return EAGAIN;
  e=ssx3_native_fixed_clock_deadline(physics,&sample);if(e)return e;
  --sample;
 }
 e=ssx3_native_fixed_clock_start(&render,physics->origin_ns,numerator,denominator);if(e)return e;
 uint64_t next=0;
 if(uncapped)slot=now-physics->origin_ns;
 else{
  e=ssx3_native_fixed_clock_observe(&render,now,&slot);if(e)return e;
  e=deadline_after(&render,slot,&next);if(e)return e;
 }
 uint64_t period=SECOND*physics->denominator;
 uint64_t phase=(__uint128_t)(sample-physics->origin_ns)*physics->numerator%period;
 *out=(struct ssx3_native_present_time){.slot=slot,.next_ns=next,.step=physics->completed,.elapsed_ns=sample-physics->origin_ns,
  .alpha=(float)((double)phase/(double)period)};
 return 0;
}
void ssx3_native_draw_budget_update(struct ssx3_native_draw_budget *budget,const ssx3_frame_clock_frame *frame,
 uint64_t start,uint64_t origin,uint32_t rate)
{
 struct ssx3_native_draw_budget prior=*budget;
 *budget=(struct ssx3_native_draw_budget){0};
 if(!frame||rate<=90||rate>SECOND||!start||start<origin||!frame->deadline_valid||!frame->owner_generation||
    !frame->receipt_id||frame->wait_started_ns<start||frame->wake_ns<frame->wait_started_ns||
    frame->wake_ns<frame->deadline_ns||frame->missed_deadlines||frame->schedule_index==UINT64_MAX)return;
 uint64_t period=(SECOND+rate-1)/rate;
 uint64_t delta=(uint64_t)(((__uint128_t)(frame->schedule_index+1)*SECOND)/rate-
                           ((__uint128_t)frame->schedule_index*SECOND)/rate);
 if(frame->deadline_ns>UINT64_MAX-delta||frame->wake_ns-frame->deadline_ns>=delta)return;
 uint64_t deadline=frame->deadline_ns+delta;
 uint64_t work=frame->wait_started_ns-start;
 if(prior.owner==frame->owner_generation&&prior.epoch==frame->epoch&&prior.rate==rate&&
    prior.origin_ns==origin&&prior.receipt+1==frame->receipt_id&&prior.deadline_ns==frame->deadline_ns){
  uint64_t peak=prior.work_ns-prior.work_ns/32;
  if(work<peak)work=peak;
 }
 if(work>period)work=period;
 uint64_t reserve=work+work/2+500000;
 uint64_t after=reserve<period&&deadline>reserve?deadline-reserve:0;
 *budget=(struct ssx3_native_draw_budget){.owner=frame->owner_generation,.epoch=frame->epoch,
  .receipt=frame->receipt_id,.origin_ns=origin,.rate=rate,.deadline_ns=deadline,.start_ns=after,.work_ns=work};
}
static uint64_t render_period_ns(uint32_t rate)
{return (SECOND+rate/2u)/rate;}
uint64_t ssx3_native_present_next_extra(uint64_t origin,uint64_t next,uint64_t sample,uint32_t rate)
{
 if(!next||!sample||rate<=90)return next;
 uint64_t period=render_period_ns(rate);
 __uint128_t earliest=(__uint128_t)origin+sample+period-period/2;
 return earliest>next&&earliest<=UINT64_MAX?(uint64_t)earliest:next;
}
uint64_t ssx3_native_present_sample_ns(const struct ssx3_native_present_time *time,uint64_t last_slot,
 uint64_t last_ns,uint32_t physics,uint32_t rate)
{
 uint64_t actual=time->elapsed_ns;
 if(!physics||rate<physics||!last_ns||actual<=last_ns||time->slot<last_slot)return actual;
 uint64_t period=render_period_ns(rate);
 if(!period||last_ns>UINT64_MAX-period)return actual;
 uint64_t target=last_ns+period;
 uint64_t distance=target>actual?target-actual:actual-target;
 if(physics==90&&rate>physics){
  if(time->slot-last_slot>2||distance>=period)return actual;
  if(distance>period/2)target=target>actual?actual+period/2:actual-period/2;
  __uint128_t begin=((__uint128_t)time->step*SECOND+physics-1)/physics;
  if((__uint128_t)actual*physics/SECOND!=time->step)return actual;
  if(target<begin)return (uint64_t)begin;
  return target;
 }
 if(time->slot-last_slot!=1||distance>period/4||
    (__uint128_t)target*physics/SECOND!=time->step||
    (__uint128_t)target*rate/SECOND!=time->slot)return actual;
 return target;
}
int ssx3_native_fixed_clock_presentation(const struct ssx3_native_fixed_clock *physics,uint64_t now,
 uint32_t numerator,uint32_t denominator,struct ssx3_native_present_time *out)
{
 return ssx3_native_fixed_clock_frame(physics,now,numerator,denominator,0,0,out);
}

uint64_t ssx3_native_present_after(const struct ssx3_native_present_window *window,const struct ssx3_native_fixed_clock *clock,
 uint64_t owner,uint64_t epoch,uint64_t row,uint32_t rate)
{
 if(!window||!window->until_ns||!row||rate<=60||!valid(clock)||clock->paused||clock->cancelled||
    clock->numerator!=90||clock->denominator!=1||window->origin_ns!=clock->origin_ns||
    window->owner!=owner||window->epoch!=epoch||window->row!=row||window->rate!=rate)return 0;
 return window->until_ns;
}
int ssx3_native_present_wake(uint64_t next,uint64_t now,uint64_t *wake,uint64_t *retried)
{
 if(!next||(*wake&&next>=*wake))return 0;
 if(next<=now){
  if(next<=*retried)return 0;
  *retried=next;
 }
 *wake=next;return 1;
}

int ssx3_native_present_slot(uint32_t rate,uint64_t *slot,uint64_t *wake)
{
 if(!rate||!slot||!wake)return EINVAL;
 uint64_t now;int e=ssx3_native_fixed_clock_now(&now);if(e)return e;
 __uint128_t current=(__uint128_t)now*rate/1000000000u;
 if(current>=UINT64_MAX)return EOVERFLOW;
 *slot=(uint64_t)current;
 __uint128_t next=((__uint128_t)(*slot+1)*1000000000u+rate-1)/rate;
 if(next>UINT64_MAX)return EOVERFLOW;
 *wake=(uint64_t)next;return 0;
}
float ssx3_surface_effect_fraction(uint64_t updated,uint64_t now,uint32_t rate)
{
 if(!updated||!now||!rate||now<updated)return 1.0f;
 double fraction=(double)(now-updated)*rate/1000000000.0;
 return fraction>=1.0?1.0f:(float)fraction;
}
