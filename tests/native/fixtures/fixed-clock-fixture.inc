#include "services/process/draw_budget.h"
#include "platform/common/condition.h"
#include "services/process/fixed_clock.h"
#include "services/process/game_scheduler.h"
#include "services/process/execution_manager.h"
#include "services/process/engine_tick.h"
#include "services/process/process_callbacks.h"
#include "services/process/timer_service.h"
#define FC_CHECK(x) do { if(!(x)){fprintf(stderr,"FIXED_CLOCK_FAILURE line=%d: %s\n",__LINE__,#x);exit(1);} } while(0)

static uint64_t fc_now(void)
{uint64_t n=0;FC_CHECK(!ssx3_native_fixed_clock_now(&n));return n;}
static void fc_sleep(void)
{struct timespec t={0,1000000};nanosleep(&t,NULL);}
static void fc_empty_timer(void *p){(void)p;}
struct fc_engine {struct ssx3_native_engine_tick engine;atomic_uint updates;};
static void fc_update(struct ssx3_native_engine_tick *engine)
{
 struct fc_engine *f=(struct fc_engine *)engine;
 FC_CHECK(engine->deadline_ns&&engine->deadline_ns<=fc_now());
 atomic_fetch_add(&f->updates,1);
}
static const struct ssx3_native_engine_tick_ops fc_ops={fc_update};
struct fc_rearm_engine {struct ssx3_native_engine_tick engine;pthread_mutex_t mutex;pthread_cond_t cond;int entered,released;atomic_uint updates;};
static void fc_rearm_update(struct ssx3_native_engine_tick *engine)
{
 struct fc_rearm_engine *f=(struct fc_rearm_engine *)engine;atomic_fetch_add(&f->updates,1);
 FC_CHECK(!pthread_mutex_lock(&f->mutex));f->entered=1;FC_CHECK(!pthread_cond_broadcast(&f->cond));
 while(!f->released)FC_CHECK(!pthread_cond_wait(&f->cond,&f->mutex));
 FC_CHECK(!pthread_mutex_unlock(&f->mutex));
}
static const struct ssx3_native_engine_tick_ops fc_rearm_ops={fc_rearm_update};
static void fc_rearm_failure(struct ssx3_native_timer_service *timers)
{
 struct fc_rearm_engine f={.engine={.ops=&fc_rearm_ops,.step=1.0f}};
 struct ssx3_native_execution_manager *execution=NULL;struct ssx3_native_timer_handle handles[62];int e=0;
 FC_CHECK(!pthread_mutex_init(&f.mutex,NULL));FC_CHECK(!pthread_cond_init(&f.cond,NULL));atomic_init(&f.updates,0);
 FC_CHECK(ssx3_native_execution_manager_open(&execution,timers,&f.engine,90,&e));
 uint64_t deadline=fc_now()+UINT64_C(1500000000);int entered=0;
 while(fc_now()<deadline){FC_CHECK(!pthread_mutex_lock(&f.mutex));entered=f.entered;FC_CHECK(!pthread_mutex_unlock(&f.mutex));if(entered)break;fc_sleep();}
 FC_CHECK(entered);
 for(unsigned i=0;i<62;i++)FC_CHECK(ssx3_native_timer_arm_one_shot(timers,60000,fc_empty_timer,NULL,NULL,&handles[i],&e));
 FC_CHECK(!pthread_mutex_lock(&f.mutex));f.released=1;FC_CHECK(!pthread_cond_broadcast(&f.cond));FC_CHECK(!pthread_mutex_unlock(&f.mutex));
 int status=0;while(fc_now()<deadline){status=ssx3_native_execution_manager_status(execution);if(status)break;fc_sleep();}
 FC_CHECK(status==ENOSPC);
 struct ssx3_native_execution_retirement out={0};
 FC_CHECK(!ssx3_native_execution_manager_close_continue(&execution,&e,&out));
 FC_CHECK(!execution&&e==ENOSPC&&out.completed&&out.operation_error==ENOSPC&&!out.cleanup_error);
 FC_CHECK(f.engine.count==1&&atomic_load(&f.updates)==1);
 for(unsigned i=0;i<62;i++)FC_CHECK(ssx3_native_timer_cancel(timers,handles[i],&e));
 FC_CHECK(!pthread_cond_destroy(&f.cond));FC_CHECK(!pthread_mutex_destroy(&f.mutex));
}
struct fc_gate {pthread_mutex_t mutex;pthread_cond_t cond;int entered,released;atomic_uint returned;struct ssx3_native_game_scheduler *scheduler;uint64_t completed;};
static void fc_tick(void *p)
{
 struct fc_gate *g=p;FC_CHECK(!pthread_mutex_lock(&g->mutex));
 if(!g->entered){struct ssx3_native_fixed_clock clock={0};FC_CHECK(!ssx3_native_game_scheduler_clock_snapshot(g->scheduler,&clock));g->completed=clock.completed;
  g->entered=1;FC_CHECK(!pthread_cond_broadcast(&g->cond));while(!g->released)FC_CHECK(!pthread_cond_wait(&g->cond,&g->mutex));}
 FC_CHECK(!pthread_mutex_unlock(&g->mutex));atomic_fetch_add(&g->returned,1);
}
static void fc_input_deadlines(void)
{
 const uint64_t origin=123456789,second=1000000000;
 const uint32_t rates[]={144,180,300,400};
 for(unsigned j=0;j<sizeof rates/sizeof *rates;j++){
  uint32_t rate=rates[j];
  struct ssx3_native_fixed_clock c={0};
  uint64_t base=0,last=0;int restarted=0;
  for(uint64_t i=1;i<=180;i++){
   uint64_t deadline=origin+((i+1)*second+59)/60;
   uint64_t observed=deadline+(i%2?3200000:100000);
   FC_CHECK(!ssx3_native_fixed_clock_present_step(&c,deadline,observed,i,60,&restarted));
   if(i==1)base=c.origin_ns;
   FC_CHECK(restarted==(i==1)&&c.origin_ns==base&&c.last_ns==observed&&c.completed==i);
   struct ssx3_native_present_time t={0};
   FC_CHECK(!ssx3_native_fixed_clock_frame(&c,observed,rate,1,1,0,&t));
   FC_CHECK(t.elapsed_ns==observed-base&&t.slot>last&&t.slot==(observed-base)*rate/second);
   last=t.slot;
   struct ssx3_native_present_time free_time={0};
   FC_CHECK(!ssx3_native_fixed_clock_frame(&c,observed,rate,1,1,1,&free_time));
   FC_CHECK(free_time.slot==observed-base&&!free_time.next_ns&&free_time.step==t.step&&free_time.elapsed_ns==t.elapsed_ns);
   FC_CHECK(!ssx3_native_fixed_clock_presentation(&c,t.next_ns,rate,1,&t));
   FC_CHECK(t.slot==last+1&&t.step==i);last=t.slot;
  }
  uint64_t deadline=origin+(182*second+59)/60;
  FC_CHECK(!ssx3_native_fixed_clock_present_step(&c,deadline,deadline+22000000,181,60,&restarted)&&!restarted);
  struct ssx3_native_present_time t={0};
  FC_CHECK(ssx3_native_fixed_clock_presentation(&c,c.last_ns,rate,1,&t)==EAGAIN);
  FC_CHECK(!ssx3_native_fixed_clock_frame(&c,c.last_ns,rate,1,1,0,&t)&&t.step==181&&t.elapsed_ns+1==(182*second+59)/60);
  deadline=origin+(185*second+59)/60;
  FC_CHECK(!ssx3_native_fixed_clock_present_step(&c,deadline,deadline+1000,182,60,&restarted)&&restarted);
  FC_CHECK(c.origin_ns!=base&&c.completed==182);
  struct ssx3_native_fixed_clock held=c;
  FC_CHECK(ssx3_native_fixed_clock_present_step(&c,deadline,deadline-1,183,60,&restarted)==EINVAL&&!memcmp(&held,&c,sizeof c));
  FC_CHECK(ssx3_native_fixed_clock_present_step(&c,0,deadline,183,60,&restarted)==EINVAL&&!memcmp(&held,&c,sizeof c));
 }
}
static void fc_draw_budget(void)
{
 struct ssx3_native_draw_budget budget={0};
 ssx3_frame_clock_frame f={.owner_generation=3,.epoch=1,.receipt_id=1,.schedule_index=144,
  .wait_started_ns=1001200000,.deadline_ns=1004000000,.wake_ns=1004100000,.deadline_valid=1};
 ssx3_native_draw_budget_update(&budget,&f,1000200000,4000000,144);
 FC_CHECK(budget.deadline_ns==1010944444&&budget.work_ns==1000000&&budget.start_ns==1008944444);
 f.deadline_ns=budget.deadline_ns;f.wake_ns=f.deadline_ns;f.wait_started_ns=1009200000;
 ++f.receipt_id;++f.schedule_index;
 ssx3_native_draw_budget_update(&budget,&f,1009000000,4000000,144);
 FC_CHECK(budget.work_ns==968750&&budget.start_ns==budget.deadline_ns-1953125);
 ++f.epoch;
 ssx3_native_draw_budget_update(&budget,&f,1009000000,4000000,144);
 FC_CHECK(budget.work_ns==200000);
 ssx3_native_draw_budget_update(&budget,&f,1001000000,4000000,144);
 FC_CHECK(!budget.start_ns&&budget.work_ns==6944445);
 f.missed_deadlines=1;
 ssx3_native_draw_budget_update(&budget,&f,1009000000,4000000,144);
 FC_CHECK(!budget.deadline_ns&&!budget.start_ns);
 f.missed_deadlines=0;
 ssx3_native_draw_budget_update(&budget,&f,1009200001,4000000,144);
 FC_CHECK(!budget.deadline_ns);
 f.deadline_valid=0;
 ssx3_native_draw_budget_update(&budget,&f,1009000000,4000000,144);
 FC_CHECK(!budget.deadline_ns);
}
static void fc_presentation(void)
{
 fc_draw_budget();
 const uint32_t rates[]={30,60,90,120,144,165,180,240,300,400};
 const uint64_t origin=123456789,second=1000000000;
 {
  struct ssx3_native_present_time frame={.slot=120,.step=90,.elapsed_ns=1006000000};
  FC_CHECK(ssx3_native_present_sample_ns(&frame,120,1000000001,90,120)==1008333334);
  frame.elapsed_ns=1010000000;frame.slot=121;
  FC_CHECK(ssx3_native_present_sample_ns(&frame,120,1005000000,90,120)==1013333333);
  frame.elapsed_ns=1012000000;frame.step=91;
  FC_CHECK(ssx3_native_present_sample_ns(&frame,120,1002000000,90,120)==1011111112);
  frame.elapsed_ns=1017000000;frame.slot=122;
  FC_CHECK(ssx3_native_present_sample_ns(&frame,120,1006000000,90,120)==1014333333);
  FC_CHECK(ssx3_native_present_sample_ns(&frame,120,1001000000,90,120)==1012833334);
  FC_CHECK(ssx3_native_present_sample_ns(&frame,119,999000000,90,120)==frame.elapsed_ns);
  FC_CHECK(ssx3_native_present_sample_ns(&frame,122,0,90,120)==frame.elapsed_ns);
 }
 {
  struct ssx3_native_fixed_clock clock={0};
  struct ssx3_native_present_time source,extra;
  FC_CHECK(!ssx3_native_fixed_clock_from_step(&clock,origin+1011111112,91,90));
  FC_CHECK(!ssx3_native_fixed_clock_frame(&clock,origin+1016300000,120,1,1,0,&source));
  uint64_t sample=ssx3_native_present_sample_ns(&source,121,1008333334,90,120);
  FC_CHECK(source.slot==121&&source.next_ns==origin+1016666667&&sample==1016666667);
  uint64_t next=ssx3_native_present_next_extra(origin,source.next_ns,sample,120),physics;
  FC_CHECK(next==origin+1020833334);
  FC_CHECK(!ssx3_native_fixed_clock_deadline(&clock,&physics));
  FC_CHECK(ssx3_native_present_wait(origin+1018000000,next,physics)==next);
  FC_CHECK(!ssx3_native_fixed_clock_presentation(&clock,next,120,1,&extra));
  FC_CHECK(extra.slot==122&&ssx3_native_present_sample_ns(&extra,source.slot,sample,90,120)==sample+8333333);
  FC_CHECK(ssx3_native_present_next_extra(origin,source.next_ns,sample,90)==source.next_ns);
  FC_CHECK(!ssx3_native_present_next_extra(origin,0,sample,120));
  FC_CHECK(ssx3_native_present_next_extra(UINT64_MAX-sample,UINT64_MAX-1,sample,120)==UINT64_MAX-1);
  for(unsigned i=0;i<sizeof rates/sizeof *rates;i++){
   uint32_t rate=rates[i];if(rate<=90)continue;
   uint64_t period=(second+rate/2)/rate;
   uint64_t boundary=origin+second;
   FC_CHECK(ssx3_native_present_next_extra(origin,boundary,second-period,rate)==boundary);
   uint64_t wake=ssx3_native_present_next_extra(origin,boundary,second,rate);
   FC_CHECK(wake==boundary+period-period/2);
   FC_CHECK(ssx3_native_present_wait(boundary,wake,boundary+1)==boundary+1);
  }
 }
 struct ssx3_native_fixed_clock anchored={0};
 FC_CHECK(!ssx3_native_fixed_clock_from_step(&anchored,origin+16666667,1,60));
 FC_CHECK(anchored.origin_ns==origin&&anchored.completed==1&&anchored.numerator==60);
 uint64_t next_step=0;FC_CHECK(!ssx3_native_fixed_clock_deadline(&anchored,&next_step)&&next_step==origin+33333334);
 FC_CHECK(!ssx3_native_fixed_clock_from_step(&anchored,origin+second,60,60));
 FC_CHECK(anchored.origin_ns==origin&&anchored.completed==60);
 FC_CHECK(ssx3_native_fixed_clock_from_step(&anchored,second,0,60)==EINVAL);
 FC_CHECK(ssx3_native_fixed_clock_from_step(&anchored,second,1,0)==EINVAL);
 FC_CHECK(ssx3_native_fixed_clock_from_step(&anchored,16666666,1,60)==ERANGE);
 FC_CHECK(ssx3_native_fixed_clock_from_step(&anchored,UINT64_MAX,UINT64_MAX,60)==ERANGE);
 FC_CHECK(anchored.origin_ns==origin&&anchored.completed==60);
 for(uint32_t physics=60;physics<=90;physics+=30)for(unsigned i=0;i<sizeof rates/sizeof *rates;i++){
  uint32_t rate=rates[i];struct ssx3_native_fixed_clock c={0};
  FC_CHECK(!ssx3_native_fixed_clock_start(&c,origin,physics,1));
  for(uint64_t slot=1;slot<=rate*60;slot++){
   uint64_t now=origin+(slot*second+rate-1)/rate,pending;
   struct ssx3_native_present_time t={0};
   FC_CHECK(!ssx3_native_fixed_clock_observe(&c,now,&pending));
   if(pending){
    FC_CHECK(ssx3_native_fixed_clock_presentation(&c,now,rate,1,&t)==EAGAIN);
    uint64_t deadline;FC_CHECK(!ssx3_native_fixed_clock_deadline(&c,&deadline));
    struct ssx3_native_fixed_clock held;memcpy(&held,&c,sizeof held);
    FC_CHECK(!ssx3_native_fixed_clock_frame(&c,now,rate,1,1,0,&t));
    struct ssx3_native_present_time free_time={0};
    FC_CHECK(ssx3_native_fixed_clock_frame(&c,now,rate,1,0,1,&free_time)==EAGAIN);
    FC_CHECK(!ssx3_native_fixed_clock_frame(&c,now,rate,1,1,1,&free_time));
    FC_CHECK(free_time.slot==now-origin&&!free_time.next_ns&&free_time.elapsed_ns==t.elapsed_ns);
    FC_CHECK(!memcmp(&held,&c,sizeof c)&&t.step==held.completed&&t.slot==slot);
    FC_CHECK(origin+t.elapsed_ns+1==deadline&&deadline<=now&&t.next_ns>now);
   }
   FC_CHECK(!ssx3_native_fixed_clock_complete(&c,pending));
   struct ssx3_native_fixed_clock before;memcpy(&before,&c,sizeof before);
   FC_CHECK(!ssx3_native_fixed_clock_presentation(&c,now,rate,1,&t));
   FC_CHECK(!memcmp(&before,&c,sizeof c)&&t.slot==slot&&t.step==slot*physics/rate&&t.elapsed_ns==now-origin);
   FC_CHECK(t.next_ns==origin+((slot+1)*second+rate-1)/rate);
   struct ssx3_native_present_window window={.owner=3,.epoch=1,.row=slot,.origin_ns=origin,.rate=rate,.until_ns=t.next_ns};
   uint64_t after=ssx3_native_present_after(&window,&c,3,1,slot,rate);
   if(physics==90&&rate>60){
    uint64_t step;
    FC_CHECK(!ssx3_native_fixed_clock_deadline(&c,&step)&&step>now);
    FC_CHECK(after==t.next_ns&&ssx3_native_present_wait(now,after,step)==(step<after?step:after));
    FC_CHECK(!ssx3_native_present_wait(t.next_ns,after,step));
   }else FC_CHECK(!after);
   FC_CHECK(!memcmp(&before,&c,sizeof c));
   double error=(double)t.alpha-(double)(slot*physics%rate)/rate;
   FC_CHECK(error>=-0.0000002&&error<=0.0000002);
   if(rate==180&&physics==90)FC_CHECK(pending==(slot%2==0));
  }
  FC_CHECK(c.completed==physics*60&&!c.cancelled);
 }
 struct ssx3_native_fixed_clock c={0};struct ssx3_native_present_time t={0};
 FC_CHECK(!ssx3_native_fixed_clock_start(&c,origin,90,1));
 FC_CHECK(!ssx3_native_fixed_clock_pause(&c,origin+6000000));
 FC_CHECK(ssx3_native_fixed_clock_presentation(&c,c.last_ns,180,1,&t)==EBUSY);
 FC_CHECK(!ssx3_native_fixed_clock_resume(&c,origin+second+6000000));
 FC_CHECK(!ssx3_native_fixed_clock_presentation(&c,c.last_ns,180,1,&t)&&t.slot==1&&t.next_ns==origin+second+11111112);
 FC_CHECK(ssx3_native_fixed_clock_presentation(&c,c.last_ns-1,180,1,&t)==ERANGE);
 FC_CHECK(ssx3_native_fixed_clock_presentation(&c,c.last_ns,0,1,&t)==EINVAL);
 FC_CHECK(ssx3_native_fixed_clock_presentation(&c,c.last_ns,180,0,&t)==EINVAL);
 c=(struct ssx3_native_fixed_clock){0};
 FC_CHECK(!ssx3_native_fixed_clock_start(&c,UINT64_MAX-1,90,1));
 FC_CHECK(ssx3_native_fixed_clock_presentation(&c,UINT64_MAX,180,1,&t)==EOVERFLOW);
}
static void fc_component(void)
{
 fc_presentation();
 fc_input_deadlines();
 const uint32_t rates[][2]={{60,1},{90,1},{144,1},{60000,1001}};
 for(unsigned i=0;i<4;i++){
  struct ssx3_native_fixed_clock c={0};uint64_t n=0,d=0;const uint64_t origin=123456789;
  FC_CHECK(!ssx3_native_fixed_clock_start(&c,origin,rates[i][0],rates[i][1]));
  uint64_t period=UINT64_C(1000000000)*rates[i][1];
  uint64_t first=(period+rates[i][0]-1)/rates[i][0];
  FC_CHECK(!ssx3_native_fixed_clock_deadline(&c,&d)&&d==origin+first);
  FC_CHECK(!ssx3_native_fixed_clock_observe(&c,d-1,&n)&&n==0);
  FC_CHECK(!ssx3_native_fixed_clock_observe(&c,d,&n)&&n==1);
  FC_CHECK(!ssx3_native_fixed_clock_complete(&c,1));
  FC_CHECK(!ssx3_native_fixed_clock_deadline(&c,&d)&&d==origin+(2*period+rates[i][0]-1)/rates[i][0]);
  FC_CHECK(!ssx3_native_fixed_clock_observe(&c,origin+period,&n)&&n==rates[i][0]-1);
  FC_CHECK(!ssx3_native_fixed_clock_complete(&c,n));
  FC_CHECK(!ssx3_native_fixed_clock_deadline(&c,&d)&&d==origin+period+first);
 }
 struct ssx3_native_fixed_clock a={0},b={0};uint64_t n=0,d=0;
 FC_CHECK(!ssx3_native_fixed_clock_start(&a,0,60,1));FC_CHECK(!ssx3_native_fixed_clock_start(&b,0,90,1));
 FC_CHECK(!ssx3_native_fixed_clock_observe(&a,100000000,&n)&&n==6);
 FC_CHECK(!ssx3_native_fixed_clock_observe(&b,100000000,&n)&&n==9);
 FC_CHECK(!ssx3_native_fixed_clock_complete(&a,6));FC_CHECK(!ssx3_native_fixed_clock_complete(&b,9));
 FC_CHECK(!ssx3_native_fixed_clock_deadline(&a,&d)&&d==116666667);
 FC_CHECK(!ssx3_native_fixed_clock_deadline(&b,&d)&&d==111111112);
 struct ssx3_native_fixed_clock c={0};FC_CHECK(!ssx3_native_fixed_clock_start(&c,100,90,1));
 FC_CHECK(!ssx3_native_fixed_clock_observe(&c,UINT64_C(3600000000100),&n)&&n==324000);
 uint32_t delay=0;FC_CHECK(!ssx3_native_fixed_clock_delay_ms(&c,&delay)&&delay==1);
 FC_CHECK(!ssx3_native_fixed_clock_poll_delay_ms(&c,&delay)&&delay==12);
 FC_CHECK(!ssx3_native_fixed_clock_complete(&c,100));FC_CHECK(!ssx3_native_fixed_clock_cancel(&c,200));
 FC_CHECK(c.completed==100&&c.cancelled==200);
 FC_CHECK(!ssx3_native_fixed_clock_pending(&c,&n)&&n==323700);
 struct ssx3_native_fixed_clock saved=c;
 FC_CHECK(ssx3_native_fixed_clock_complete(&c,n+1)==EAGAIN&&!memcmp(&c,&saved,sizeof c));
 FC_CHECK(ssx3_native_fixed_clock_cancel(&c,n+1)==EAGAIN&&!memcmp(&c,&saved,sizeof c));
 FC_CHECK(ssx3_native_fixed_clock_observe(&c,c.last_ns-1,&n)==ERANGE&&!memcmp(&c,&saved,sizeof c));
 FC_CHECK(!ssx3_native_fixed_clock_pause(&c,c.last_ns));
 FC_CHECK(!ssx3_native_fixed_clock_observe(&c,c.last_ns+1000000000,&n)&&n==323700);
 FC_CHECK(!ssx3_native_fixed_clock_resume(&c,c.last_ns));FC_CHECK(!ssx3_native_fixed_clock_pending(&c,&n)&&n==323700);
 struct ssx3_native_fixed_clock edge={0};FC_CHECK(!ssx3_native_fixed_clock_start(&edge,UINT64_MAX-10,60,1));
 FC_CHECK(ssx3_native_fixed_clock_deadline(&edge,&d)==EOVERFLOW);
 FC_CHECK(!ssx3_native_fixed_clock_pause(&edge,UINT64_MAX-10));
 FC_CHECK(!ssx3_native_fixed_clock_resume(&edge,UINT64_MAX));
 FC_CHECK(ssx3_native_fixed_clock_deadline(&edge,&d)==EOVERFLOW);
}
static void check_pause_boundaries(void)
{
 struct ssx3_native_fixed_clock c={0};uint64_t pending=0,deadline=0;
 FC_CHECK(!ssx3_native_fixed_clock_start(&c,0,90,1));
 FC_CHECK(!ssx3_native_fixed_clock_observe(&c,100000000,&pending)&&pending==9);
 FC_CHECK(!ssx3_native_fixed_clock_complete(&c,2));
 struct ssx3_native_fixed_clock before;memcpy(&before,&c,sizeof before);
 FC_CHECK(ssx3_native_fixed_clock_pause_at(&c,10000000)==EOVERFLOW&&!memcmp(&c,&before,sizeof c));
 FC_CHECK(!ssx3_native_fixed_clock_pause_at(&c,30000000));
 FC_CHECK(c.completed==2&&!c.cancelled&&c.last_ns==100000000&&c.pause_ns==30000000);
 FC_CHECK(!ssx3_native_fixed_clock_pending(&c,&pending)&&!pending);
 FC_CHECK(!ssx3_native_fixed_clock_pause_at(&c,40000000)&&c.pause_ns==30000000);
 before=c;FC_CHECK(ssx3_native_fixed_clock_resume_at(&c,20000000)==ERANGE&&!memcmp(&c,&before,sizeof c));
 FC_CHECK(!ssx3_native_fixed_clock_resume_at(&c,80000000)&&c.origin_ns==50000000);
 FC_CHECK(!ssx3_native_fixed_clock_deadline(&c,&deadline)&&deadline==83333334);
 FC_CHECK(!ssx3_native_fixed_clock_pending(&c,&pending)&&pending==2);
 FC_CHECK(!ssx3_native_fixed_clock_complete(&c,2));
 FC_CHECK(!ssx3_native_fixed_clock_deadline(&c,&deadline)&&deadline==105555556);
 FC_CHECK(!ssx3_native_fixed_clock_pause_at(&c,100000000));
 FC_CHECK(!ssx3_native_fixed_clock_resume_at(&c,200000000));
 FC_CHECK(!ssx3_native_fixed_clock_deadline(&c,&deadline)&&deadline==205555556);
 FC_CHECK(!ssx3_native_fixed_clock_observe(&c,deadline,&pending)&&pending==1);
 FC_CHECK(!ssx3_native_fixed_clock_complete(&c,1)&&c.completed==5&&!c.cancelled);
 c=(struct ssx3_native_fixed_clock){0};
 FC_CHECK(!ssx3_native_fixed_clock_start(&c,0,90,1));
 FC_CHECK(!ssx3_native_fixed_clock_observe(&c,100000000,&pending));
 FC_CHECK(!ssx3_native_fixed_clock_complete(&c,2));
 FC_CHECK(!ssx3_native_fixed_clock_pause_at(&c,50000000));
 FC_CHECK(!ssx3_native_fixed_clock_pending(&c,&pending)&&pending==2);
 FC_CHECK(!ssx3_native_fixed_clock_resume_at(&c,150000000));
 FC_CHECK(!ssx3_native_fixed_clock_pending(&c,&pending)&&pending==2&&c.completed==2&&!c.cancelled);
}
static void fc_integration(void)
{
 int e=0;struct ssx3_native_timer_service *timers=NULL;struct ssx3_native_game_scheduler *scheduler=NULL;
 struct ssx3_native_execution_manager *execution=NULL;struct ssx3_process_callbacks callbacks;
 struct ssx3_native_timer_handle handles[63];
 struct fc_engine f={.engine={.ops=&fc_ops,.step=1.0f}};atomic_init(&f.updates,0);
 FC_CHECK(ssx3_native_numeric_thread_init());FC_CHECK(ssx3_native_timer_service_open(&timers,&e));
 for(unsigned i=0;i<63;i++)FC_CHECK(ssx3_native_timer_arm_one_shot(timers,60000,fc_empty_timer,NULL,NULL,&handles[i],&e));
 ssx3_process_callbacks_init(&callbacks,NULL);
 FC_CHECK(!ssx3_native_game_scheduler_open(&scheduler,&callbacks,timers,&e)&&e==ENOSPC&&!scheduler);
 FC_CHECK(!ssx3_native_execution_manager_open(&execution,timers,&f.engine,90,&e)&&e==ENOSPC&&!execution);
 for(unsigned i=0;i<63;i++)FC_CHECK(ssx3_native_timer_cancel(timers,handles[i],&e));
 fc_rearm_failure(timers);
 ssx3_process_callbacks_init(&callbacks,NULL);FC_CHECK(ssx3_native_game_scheduler_open(&scheduler,&callbacks,timers,&e));
 struct fc_gate gate={.scheduler=scheduler};FC_CHECK(!pthread_mutex_init(&gate.mutex,NULL));FC_CHECK(!pthread_cond_init(&gate.cond,NULL));atomic_init(&gate.returned,0);
 FC_CHECK(ssx3_native_game_scheduler_set_tick_callback(scheduler,0,fc_tick,&gate));
 FC_CHECK(ssx3_native_execution_manager_open(&execution,timers,&f.engine,90,&e));
 uint64_t deadline=fc_now()+UINT64_C(1500000000);int entered=0;
 while(fc_now()<deadline){FC_CHECK(!pthread_mutex_lock(&gate.mutex));entered=gate.entered;FC_CHECK(!pthread_mutex_unlock(&gate.mutex));if(entered&&atomic_load(&f.updates)>=12)break;fc_sleep();}
 FC_CHECK(entered&&atomic_load(&f.updates)>=12);
 struct ssx3_native_fixed_clock held={0};uint64_t retained=0;
 FC_CHECK(!ssx3_native_game_scheduler_clock_snapshot(scheduler,&held));
 FC_CHECK(!ssx3_native_fixed_clock_pending(&held,&retained)&&retained>=5);
 FC_CHECK(held.completed==gate.completed);
 FC_CHECK(ssx3_native_game_scheduler_elapsed_ticks(scheduler)==(uint32_t)(held.completed+1));
 FC_CHECK(!ssx3_native_game_scheduler_set_tick_callback(scheduler,0,fc_tick,&gate));
 FC_CHECK(!ssx3_native_game_scheduler_set_tick_callback(scheduler,0,NULL,NULL));
 FC_CHECK(!ssx3_native_game_scheduler_close(&scheduler,&e)&&e==EBUSY&&scheduler);
 FC_CHECK(!pthread_mutex_lock(&gate.mutex));gate.released=1;FC_CHECK(!pthread_cond_broadcast(&gate.cond));FC_CHECK(!pthread_mutex_unlock(&gate.mutex));
 uint64_t pending=1;struct ssx3_native_fixed_clock drained={0};
 while(fc_now()<deadline){FC_CHECK(!ssx3_native_game_scheduler_clock_snapshot(scheduler,&drained));FC_CHECK(!ssx3_native_fixed_clock_pending(&drained,&pending));if(!pending&&drained.completed>=held.completed+retained)break;fc_sleep();}
 FC_CHECK(!pending&&drained.completed>=held.completed+retained&&atomic_load(&gate.returned)>=retained);
 int removed=0;while(fc_now()<deadline){if(ssx3_native_game_scheduler_set_tick_callback(scheduler,0,NULL,NULL)){removed=1;break;}fc_sleep();}FC_CHECK(removed);
 FC_CHECK(ssx3_native_execution_manager_stop_timer(execution,&e));FC_CHECK(ssx3_native_execution_manager_close(&execution,&e)&&!execution);
 unsigned before=atomic_load(&f.updates);FC_CHECK(ssx3_native_execution_manager_open(&execution,timers,&f.engine,60,&e));
 while(fc_now()<deadline&&atomic_load(&f.updates)<before+2)fc_sleep();FC_CHECK(atomic_load(&f.updates)>=before+2);
 FC_CHECK(ssx3_native_execution_manager_close(&execution,&e)&&!execution);
 FC_CHECK(ssx3_native_game_scheduler_close(&scheduler,&e)&&!scheduler);
 FC_CHECK(ssx3_native_timer_service_close(&timers,&e)&&!timers);
 FC_CHECK(!pthread_cond_destroy(&gate.cond));FC_CHECK(!pthread_mutex_destroy(&gate.mutex));
}
static void fc_surface_sample(void)
{
 const uint64_t tick=1000000000u;
 FC_CHECK(ssx3_surface_effect_fraction(tick,tick,60)==0.0f);
 FC_CHECK(ssx3_surface_effect_fraction(tick,tick+8333333u,60)>0.4999f);
 FC_CHECK(ssx3_surface_effect_fraction(tick,tick+8333333u,60)<0.5001f);
 FC_CHECK(ssx3_surface_effect_fraction(tick,tick+16666667u,60)==1.0f);
 FC_CHECK(ssx3_surface_effect_fraction(tick,0,60)==1.0f);
 FC_CHECK(ssx3_surface_effect_fraction(0,tick,60)==1.0f);
 FC_CHECK(ssx3_surface_effect_fraction(tick,tick-1,60)==1.0f);
 FC_CHECK(ssx3_surface_effect_fraction(tick,tick,0)==1.0f);
 FC_CHECK(ssx3_surface_effect_fraction(tick,UINT64_MAX,90)==1.0f);
 const uint32_t rates[]={90,120,144,165,180,240,300,400};
 for(size_t i=0;i<sizeof rates/sizeof rates[0];i++){
  float last=0;
  for(uint32_t n=1;n*60<rates[i];n++){
   float next=ssx3_surface_effect_fraction(tick,tick+n*tick/rates[i],60);
   FC_CHECK(next>last&&next<1.0f);last=next;
  }
 }
}
static void check_fixed_clock(void)
{fc_component();fc_surface_sample();fc_integration();fprintf(stderr,"NATIVE_FIXED_CLOCK_PASS pure_component_and_cpu_timer_owners\n");}
struct fc_wait_task {struct ssx3_native_execution_task task;atomic_int ran;};
static void fc_wait_task_run(struct ssx3_native_execution_task *task)
{struct fc_wait_task *t=(void *)task;atomic_store(&t->ran,1);}
struct fc_wait_foreign {struct ssx3_native_execution_manager *manager;int ok,error;enum ssx3_native_execution_wait_reason reason;};
static void *fc_wait_foreign_run(void *context)
{struct fc_wait_foreign *f=context;f->ok=ssx3_native_execution_manager_wait_until(f->manager,0,&f->reason,&f->error);return NULL;}
static void fc_present_window(void)
{
 const uint64_t origin=123456789,start=origin+1000000000;
 struct ssx3_native_fixed_clock c={0};
 FC_CHECK(!ssx3_native_fixed_clock_from_step(&c,start,90,90));
 struct ssx3_native_present_time t;
 FC_CHECK(!ssx3_native_fixed_clock_frame(&c,start,300,1,1,0,&t));
 struct ssx3_native_present_window w={.owner=7,.epoch=5,.row=21,.origin_ns=origin,.rate=300,.until_ns=t.next_ns};
 uint64_t physics=0;
 FC_CHECK(!ssx3_native_fixed_clock_deadline(&c,&physics));
 uint64_t after=ssx3_native_present_after(&w,&c,7,5,21,300);
 FC_CHECK(after==start+3333334&&physics==start+11111112);
 for(uint64_t now=start;now<after;now+=100000)
  FC_CHECK(ssx3_native_present_wait(now,after,physics)==after);
 FC_CHECK(ssx3_native_present_wait(after-1,after,physics)==after);
 FC_CHECK(!ssx3_native_present_wait(after,after,physics));
 FC_CHECK(!ssx3_native_present_wait(after+1,after,physics));
 FC_CHECK(!ssx3_native_present_wait(start,0,physics));
 FC_CHECK(!ssx3_native_present_wait(start,after,0));
 FC_CHECK(!ssx3_native_present_after(&w,&c,8,5,21,300));
 FC_CHECK(!ssx3_native_present_after(&w,&c,7,6,21,300));
 FC_CHECK(!ssx3_native_present_after(&w,&c,7,5,22,300));
 FC_CHECK(!ssx3_native_present_after(&w,&c,7,5,21,240));
 FC_CHECK(!ssx3_native_fixed_clock_presentation(&c,start+10000000,300,1,&t));
 w.until_ns=t.next_ns;
 after=ssx3_native_present_after(&w,&c,7,5,21,300);
 FC_CHECK(after==start+13333334);
 FC_CHECK(ssx3_native_present_wait(physics-1,after,physics)==physics);
 FC_CHECK(!ssx3_native_present_wait(physics,after,physics));
 uint64_t due;
 FC_CHECK(!ssx3_native_fixed_clock_observe(&c,physics,&due)&&due==1);
 FC_CHECK(!ssx3_native_fixed_clock_complete(&c,1));
 uint64_t next;
 FC_CHECK(!ssx3_native_fixed_clock_deadline(&c,&next));
 FC_CHECK(ssx3_native_present_wait(physics,ssx3_native_present_after(&w,&c,7,5,21,300),next)==after);
 w.until_ns=physics;
 FC_CHECK(!ssx3_native_present_wait(physics,ssx3_native_present_after(&w,&c,7,5,21,300),next));
 w.until_ns=after;
 FC_CHECK(!ssx3_native_fixed_clock_pause(&c,physics));
 FC_CHECK(!ssx3_native_present_after(&w,&c,7,5,21,300));
 FC_CHECK(!ssx3_native_fixed_clock_resume(&c,physics+1000000));
 FC_CHECK(!ssx3_native_present_after(&w,&c,7,5,21,300));
 FC_CHECK(!ssx3_native_fixed_clock_from_step(&c,start,60,60));
 FC_CHECK(!ssx3_native_present_after(&w,&c,7,5,21,300));
}
static void fc_present_wake(void)
{
 uint64_t retried=0,wake=5000;
 FC_CHECK(!ssx3_native_present_wake(0,1000,&wake,&retried)&&wake==5000);
 FC_CHECK(!ssx3_native_present_wake(5000,1000,&wake,&retried)&&wake==5000);
 FC_CHECK(!ssx3_native_present_wake(6000,1000,&wake,&retried)&&wake==5000);
 FC_CHECK(ssx3_native_present_wake(2000,1000,&wake,&retried)&&wake==2000&&!retried);
 wake=5000;
 FC_CHECK(ssx3_native_present_wake(2000,1900,&wake,&retried)&&wake==2000&&!retried);
 wake=5000;
 FC_CHECK(ssx3_native_present_wake(2000,2001,&wake,&retried)&&wake==2000&&retried==2000);
 wake=5000;
 FC_CHECK(!ssx3_native_present_wake(2000,2002,&wake,&retried)&&wake==5000);
 wake=0;
 FC_CHECK(ssx3_native_present_wake(3000,3000,&wake,&retried)&&wake==3000&&retried==3000);
 wake=0;
 FC_CHECK(!ssx3_native_present_wake(3000,3100,&wake,&retried)&&!wake);
}
static void fc_short_waits(struct ssx3_native_execution_manager *execution)
{
 pthread_mutex_t mutex;pthread_cond_t condition;
 if(!execution){
  FC_CHECK(!pthread_mutex_init(&mutex,NULL)&&!ssx3_host_condition_init(&condition));
  FC_CHECK(!pthread_mutex_lock(&mutex));
 }
 uint64_t total=0,maximum=0;
 for(unsigned i=0;i<32;i++){
  uint64_t deadline=fc_now()+UINT64_C(300000);
  if(execution){
   enum ssx3_native_execution_wait_reason reason;int e=0;
   FC_CHECK(ssx3_native_execution_manager_wait_until(execution,deadline,&reason,&e)&&reason==SSX3_EXECUTION_WAIT_DEADLINE);
  }else{
   struct timespec until={(time_t)(deadline/UINT64_C(1000000000)),(long)(deadline%UINT64_C(1000000000))};
   int e;do {e=ssx3_host_condition_wait_until(&condition,&mutex,&until);}while(!e);
   FC_CHECK(e==ETIMEDOUT);
  }
  uint64_t now=fc_now();FC_CHECK(now>=deadline);
  total+=now-deadline;if(now-deadline>maximum)maximum=now-deadline;
 }
 if(!execution)FC_CHECK(!pthread_mutex_unlock(&mutex)&&!pthread_cond_destroy(&condition)&&!pthread_mutex_destroy(&mutex));
 fprintf(stderr,"NATIVE_SHORT_WAIT path=%s samples=32 requested_ns=300000 mean_late_ns=%llu max_late_ns=%llu\n",
  execution?"execution":"condition",(unsigned long long)(total/32),(unsigned long long)maximum);
}
static void check_execution_wait_until(void)
{
 fc_present_window();fc_present_wake();fc_short_waits(NULL);
 int e=0;struct ssx3_native_timer_service *timers=NULL;struct ssx3_native_execution_manager *execution=NULL;
 struct fc_engine f={.engine={.ops=&fc_ops,.step=1.0f}};atomic_init(&f.updates,0);
 FC_CHECK(ssx3_native_numeric_thread_init());FC_CHECK(ssx3_native_timer_service_open(&timers,&e));
 FC_CHECK(ssx3_native_execution_manager_open(&execution,timers,&f.engine,1,&e));
 fc_short_waits(execution);
 enum ssx3_native_execution_wait_reason reason;uint64_t deadline=fc_now()+UINT64_C(5000000);
 FC_CHECK(ssx3_native_execution_manager_wait_until(execution,deadline,&reason,&e)&&reason==SSX3_EXECUTION_WAIT_DEADLINE&&fc_now()>=deadline);
 struct fc_wait_foreign foreign={.manager=execution};pthread_t thread;
 FC_CHECK(!pthread_create(&thread,NULL,fc_wait_foreign_run,&foreign));FC_CHECK(!pthread_join(thread,NULL));FC_CHECK(!foreign.ok&&foreign.error==EPERM);
 struct fc_wait_task task={.task={.run=fc_wait_task_run}};atomic_init(&task.ran,0);
 FC_CHECK(ssx3_native_execution_manager_submit(execution,&task.task,&e));
 uint64_t limit=fc_now()+UINT64_C(2000000000);
 while(ssx3_native_execution_manager_pending(execution)&&fc_now()<limit)fc_sleep();
 FC_CHECK(!ssx3_native_execution_manager_pending(execution)&&atomic_load(&task.ran));
 FC_CHECK(ssx3_native_execution_manager_wait_until(execution,0,&reason,&e)&&reason==SSX3_EXECUTION_WAIT_ACK);
 FC_CHECK(ssx3_native_execution_manager_wait_until(execution,0,&reason,&e)&&reason==SSX3_EXECUTION_WAIT_DEADLINE);
 atomic_store(&task.ran,0);
 FC_CHECK(ssx3_native_execution_manager_submit(execution,&task.task,&e));
 do {
  FC_CHECK(ssx3_native_execution_manager_wait_until(execution,fc_now()+UINT64_C(1500000),&reason,&e));
  FC_CHECK(reason!=SSX3_EXECUTION_WAIT_CANCELLED&&fc_now()<limit);
 }while(reason!=SSX3_EXECUTION_WAIT_ACK||ssx3_native_execution_manager_pending(execution));
 FC_CHECK(atomic_load(&task.ran));
 FC_CHECK(ssx3_native_execution_manager_wait_until(execution,limit,&reason,&e)&&reason==SSX3_EXECUTION_WAIT_ACK&&atomic_load(&f.updates)>0);
 FC_CHECK(ssx3_native_execution_manager_stop_timer(execution,&e));
 FC_CHECK(ssx3_native_execution_manager_wait_until(execution,0,&reason,&e)&&reason==SSX3_EXECUTION_WAIT_CANCELLED);
 FC_CHECK(ssx3_native_execution_manager_close(&execution,&e)&&!execution);
 FC_CHECK(ssx3_native_execution_manager_open(&execution,timers,&f.engine,1,&e));
 FC_CHECK(ssx3_native_execution_manager_wait_until(execution,0,&reason,&e)&&reason==SSX3_EXECUTION_WAIT_DEADLINE);
 FC_CHECK(ssx3_native_execution_manager_close(&execution,&e)&&!execution);
 FC_CHECK(ssx3_native_timer_service_close(&timers,&e)&&!timers);
 fprintf(stderr,"NATIVE_EXECUTION_WAIT_PASS cpu_timer_worker_owners\n");
}
#undef FC_CHECK
