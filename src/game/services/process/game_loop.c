#include "services/saves/autosave.h"
#include "services/process/game_loop.h"
#include "platform/common/frame_profile.h"
#include "services/process/actor.h"
#include "services/process/fixed_clock.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
/* 2055E0 uses the reconstructed native CRT exp and its real error effects.
 * Complete game-state/input callers remain required before activation. */
struct loop_profile {uint64_t dispatch_ns,service_ns,wait_ns,update_ns,draw_ns,draw_attempts,draw_declines,retail_gate_bypasses;unsigned valid;};
static _Thread_local struct loop_profile *loop_profile_active;
static uint64_t loop_profile_begin(void)
{return loop_profile_active?ssx3_frame_profile_clock(CLOCK_MONOTONIC):0;}
static void loop_profile_add(uint64_t *total,uint64_t start)
{
 if(!loop_profile_active)return;
 uint64_t end=ssx3_frame_profile_clock(CLOCK_MONOTONIC);
 if(!start||end<start){loop_profile_active->valid=0;return;}
 *total=ssx3_frame_profile_sum(*total,end-start);
}
static int dispatch(struct ssx3_native_game_loop *,int *);
static void profile_wait(uint64_t start,uint64_t deadline,const char *cause,int mode,int reason,int error)
{
 uint64_t end=loop_profile_begin(),elapsed=ssx3_frame_profile_delta(start,end);
 if(!start||end<start)loop_profile_active->valid=0;
 else loop_profile_active->wait_ns=ssx3_frame_profile_sum(loop_profile_active->wait_ns,elapsed);
 ssx3_frame_profile_log("NATIVE_LOOP_WAIT start_ns=%llu monotonic_ns=%llu wall_ns=%llu deadline_ns=%llu late_ns=%llu cause=%s mode=%d reason=%d error=%d\n",
  (unsigned long long)start,(unsigned long long)end,(unsigned long long)elapsed,(unsigned long long)deadline,
  (unsigned long long)ssx3_frame_profile_delta(deadline,end),cause,mode,reason,error);
}
static int execution_wait(struct ssx3_native_game_loop *g,int *error)
{
 uint64_t start=loop_profile_begin();int ok=ssx3_native_execution_manager_wait(g->execution,error);
 if(loop_profile_active)profile_wait(start,0,"execution",SSX3_DEADLINE_NONE,ok?SSX3_EXECUTION_WAIT_ACK:-1,*error);
 return ok;
}

static int service_run(struct ssx3_native_game_loop *g,int *error)
{
 if(!ssx3_native_actor_service_current(error))return 0;
 int ok=ssx3_native_execution_manager_service_callback(g->execution,error);
 if(!ok)fprintf(stderr,"game loop Source service: error=%d\n",*error);
 if(ok&&ssx3_native_actor_scope_suspended(g->callbacks->actor))return dispatch(g,error);
 return ok;
}
static int service(struct ssx3_native_game_loop *g,int *error)
{
 uint64_t start=loop_profile_begin();int ok=service_run(g,error);
 if(loop_profile_active)loop_profile_add(&loop_profile_active->service_ns,start);return ok;
}
/* Check already-published failures before classifying a real host close.
 * This observes owner state only; it neither dispatches nor wakes work. */
static int host_close_admission(struct ssx3_native_game_loop *g,int *error)
{
 if(!g->host_close||!atomic_load_explicit(g->host_close,memory_order_acquire))return 0;
 int e=ssx3_native_execution_manager_status(g->execution);
 if(!e)e=atomic_load_explicit(&g->callbacks->error,memory_order_relaxed);
 if(e){*error=e;return 1;}
 g->host_cancelled=1;*error=ECANCELED;return 1;
}
static int dispatch_run(struct ssx3_native_game_loop *g,int *error)
{
 for(;;){
  if(!ssx3_native_actor_service_current(error))return 0;
  int e=ssx3_native_execution_manager_status(g->execution);if(e){*error=e;fprintf(stderr,"game loop execution: error=%d\n",e);return 0;}
  e=atomic_load_explicit(&g->callbacks->error,memory_order_relaxed);if(e){*error=e;fprintf(stderr,"game loop callbacks: error=%d\n",e);return 0;}
  if(host_close_admission(g,error))return 0;
  ssx3_process_callbacks_dispatch(g->callbacks,0);e=atomic_load_explicit(&g->callbacks->error,memory_order_relaxed);if(e){*error=e;fprintf(stderr,"game loop callbacks dispatch: error=%d\n",e);return 0;}
  if(!ssx3_native_actor_scope_suspended(g->callbacks->actor))return 1;
  if(!ssx3_native_actor_delay_one_ms(g->callbacks->actor,error))return 0;
 }
}
static int dispatch(struct ssx3_native_game_loop *g,int *error)
{
 uint64_t start=loop_profile_begin();int ok=dispatch_run(g,error);
 if(loop_profile_active)loop_profile_add(&loop_profile_active->dispatch_ns,start);return ok;
}
static int pump_and_wait(struct ssx3_native_game_loop *g,int *error)
{
 if(!dispatch(g,error))return 0;
 if(!execution_wait(g,error))return 0;
 return service(g,error);
}
static int wait_service(struct ssx3_native_game_loop *g,int *error)
{if(!execution_wait(g,error))return 0;return service(g,error);}
static int timed_wait(struct ssx3_native_game_loop *g,uint64_t deadline,const char *cause,int mode,int *error)
{
 enum ssx3_native_execution_wait_reason reason;
 uint64_t start=loop_profile_begin();int ok=ssx3_native_execution_manager_wait_until(g->execution,deadline,&reason,error);
 if(loop_profile_active)profile_wait(start,deadline,cause,mode,ok?(int)reason:-1,*error);
 if(!ok)return 0;if(reason==SSX3_EXECUTION_WAIT_CANCELLED){*error=ECANCELED;return 0;}
 return service(g,error);
}
enum physics_phase { PHYSICS_NONE,PHYSICS_IDLE,PHYSICS_COMPLETED,PHYSICS_RETRY,INPUT_CAPTURE_BUSY,INPUT_ROW_BUSY,INPUT_CONSUME_BUSY };
static int input_phase(struct ssx3_native_game_loop *g,int *consumed,int *timed,enum physics_phase *phase,uint64_t *wake,uint64_t *present_after,int *error)
{
 *consumed=*timed=0;*phase=PHYSICS_NONE;*wake=*present_after=0;
 if(g->current->ops->deadline){
  int e=g->current->ops->deadline(g->current,wake,timed,present_after);if(e){*error=e;return 0;}
 }
 if(*timed<SSX3_DEADLINE_NONE||*timed>SSX3_DEADLINE_SUSPENDED){*error=EPROTO;return 0;}
 if(*timed==SSX3_DEADLINE_SUSPENDED||*timed==SSX3_DEADLINE_SEEDED){
  if(*timed==SSX3_DEADLINE_SEEDED)*timed=SSX3_DEADLINE_NONE;
  int e=ssx3_native_process_input_consume_before(g->input,UINT64_MAX,consumed);
  if(e&&((e!=EAGAIN&&e!=EBUSY)||*consumed||ssx3_native_process_input_consume_status(g->input))){*error=e;return 0;}return 1;}
 if(*timed==SSX3_DEADLINE_NONE){int e=ssx3_native_process_input_consume_checked(g->input,consumed);if(e){*error=e;return 0;}return 1;}
 if(!g->current->ops->physics){*error=ENOSYS;return 0;}
 uint64_t now;int e=ssx3_native_fixed_clock_now(&now);if(e){*error=e;return 0;}
 *present_after=ssx3_native_present_wait(now,*present_after,*wake);
 if(*timed==SSX3_DEADLINE_STARTING){
  if(now>UINT64_MAX-UINT64_C(1000000)){*error=EOVERFLOW;return 0;}
  *wake=now+UINT64_C(1000000);*phase=PHYSICS_RETRY;return 1;
 }
 if(*timed==SSX3_DEADLINE_REPLAY_ROW){
  e=ssx3_native_process_input_consume_before(g->input,UINT64_MAX,consumed);
  if(e&&((e!=EAGAIN&&e!=EBUSY)||*consumed||ssx3_native_process_input_consume_status(g->input))){*error=e;return 0;}
  if(!*consumed&&now<*wake)*phase=PHYSICS_IDLE;
  return 1;
 }
 if(*timed!=SSX3_DEADLINE_REPLAY_STEP){
  if(now>=*wake){
   e=ssx3_native_process_input_capture_barrier(g->input,*wake);
   if(e==EAGAIN||e==EBUSY){*phase=INPUT_CAPTURE_BUSY;if(now>UINT64_MAX-UINT64_C(1000000)){*error=EOVERFLOW;return 0;}*wake=now+UINT64_C(1000000);return 1;}
   if(e){*error=e;return 0;}
  }
  uint64_t row=0;e=ssx3_native_process_input_next_row_end(g->input,&row);
  if(e==EBUSY){*phase=INPUT_ROW_BUSY;if(now>UINT64_MAX-UINT64_C(1000000)){*error=EOVERFLOW;return 0;}*wake=now+UINT64_C(1000000);return 1;}
  if(e&&e!=EAGAIN){*error=e;return 0;}
  if(!e&&row<*wake){
   e=ssx3_native_process_input_consume_before(g->input,*wake-1,consumed);
   if(e&&((e!=EAGAIN&&e!=EBUSY)||*consumed||ssx3_native_process_input_consume_status(g->input))){*error=e;return 0;}
   if(e)*phase=INPUT_CONSUME_BUSY;
   return 1;
  }
 }
 if(now<*wake){*phase=PHYSICS_IDLE;return 1;}
 uint64_t start=loop_profile_begin();struct ssx3_native_game_state_timing_result result=g->current->ops->physics(g->current);
 if(loop_profile_active)loop_profile_add(&loop_profile_active->update_ns,start);
 if(result.native_error){*error=result.native_error;return 0;}
 if(result.completed&&result.pending){*error=EPROTO;return 0;}
 if(result.completed){*phase=PHYSICS_COMPLETED;return service(g,error);}
 if(!result.pending){*error=EIO;return 0;}
 *phase=PHYSICS_RETRY;
 e=ssx3_native_fixed_clock_now(&now);if(e){*error=e;return 0;}
 if(now>UINT64_MAX-UINT64_C(1000000)){*error=EOVERFLOW;return 0;}
 *wake=now+UINT64_C(1000000);return 1;
}
static int state_result(struct ssx3_native_game_state_result result,int *error)
{if(result.native_error){*error=result.native_error;return 0;}return 1;}
static int destroy_current(struct ssx3_native_game_loop *g,int *error)
{
 struct ssx3_native_game_state *state=g->current;if(!state)return 1;
 struct ssx3_native_game_state_result result=state->ops->destroy(state);
 if(result.native_error){if(result.consumed&&g->current==state)g->current=NULL;*error=result.native_error;return 0;}
 if(!result.consumed){*error=EIO;return 0;}return 1;
}
/* Native ownership admission at the real Source submission point. This
 * neither completes the task nor changes the original pending/wait decisions. */
static int bind_state_actor(struct ssx3_native_game_loop *g,
 struct ssx3_native_game_state *state,int *error)
{
 if(!state||!state->ops||!state->task.run){*error=EINVAL;return 0;}
 if(state->source_actor&&state->source_actor!=g->callbacks->actor){*error=EBUSY;return 0;}
 state->source_actor=g->callbacks->actor;return 1;
}
static int32_t signed_bits(uint32_t bits){int32_t value;memcpy(&value,&bits,sizeof value);return value;}
int ssx3_native_game_loop_init(struct ssx3_native_game_loop *g,struct ssx3_native_process_input *input,struct ssx3_process_callbacks *callbacks)
{
 if(!g||!input||!callbacks||!ssx3_process_callbacks_is_actor(callbacks))return 0;
 memset(g,0,sizeof *g);g->input=input;g->callbacks=callbacks;g->frequency=60;atomic_init(&g->game_updates,0);atomic_init(&g->tick_interval,0x1.111112p-6f);
 atomic_init(&g->transition.value,0);atomic_init(&g->transition.previous,0);atomic_init(&g->transition.target,0);atomic_init(&g->transition.duration,0);atomic_init(&g->transition.reference_target,0);atomic_init(&g->transition.delta,0);atomic_init(&g->transition.inverse_duration,0);atomic_init(&g->transition.start_frame,0);g->max_updates=12;g->scale=1.0f;g->rate_weight=0.9f;return 1;
}
int ssx3_native_game_loop_attach_execution(struct ssx3_native_game_loop *g)
{if(!g||!g->input||g->execution)return 0;g->execution=ssx3_native_process_input_execution(g->input);return g->execution!=NULL;}
int ssx3_native_game_loop_begin(struct ssx3_native_game_loop *g,struct ssx3_native_game_state *first,int *error)
{
 if(!g||!g->input||!g->execution||!g->callbacks||!ssx3_process_callbacks_is_actor(g->callbacks)||!ssx3_native_process_input_controls(g->input,3)||!first||!error)return 0;*error=0;
 if(g->next!=first){*error=EINVAL;return 0;}
 if(host_close_admission(g,error))return 0;
 g->frequency=60;
 if(!bind_state_actor(g,first,error))return 0;
 if(!ssx3_native_execution_manager_submit(g->execution,&first->task,error))return 0;
 while(ssx3_native_execution_manager_pending(g->execution))if(!pump_and_wait(g,error))return 0;
 *error=ssx3_native_execution_manager_status(g->execution);if(*error)return 0;
 if(host_close_admission(g,error))return 0;
 g->current=g->next;g->next=NULL;if(!state_result(g->current->ops->start(g->current),error))return 0;g->mode=0;
 (void)ssx3_native_process_input_latest(g->input);
 return 1;
}
static int loop_frame_run(struct ssx3_native_game_loop *g,int *running,int *error)
{
 if(!g||!running||!error||!g->current||!g->input||!g->execution||!g->callbacks||!ssx3_process_callbacks_is_actor(g->callbacks))return 0;
 *error=0;*running=1;
 if(g->frontend)ssx3_autosave_update(g->frontend);
  uint32_t iterations=0;uint64_t retried=0;
  for(;;){
   if(!dispatch(g,error))return 0;
   /* Original jump table2058E0: running, loading, switching, exiting. */
   switch(g->mode){
   case 1:
    if(!ssx3_native_execution_manager_pending(g->execution)){
     g->mode=2;atomic_store_explicit(&g->transition.reference_target,100.0f,memory_order_relaxed);atomic_store_explicit(&g->transition.delta,0.0f,memory_order_relaxed);atomic_store_explicit(&g->transition.value,100.0f,memory_order_relaxed);
    }else if(!ssx3_native_game_transition_update(&g->transition,&g->game_updates,&g->tick_interval,error))return 0;
    break;
   case 2:{
    struct ssx3_native_game_state_result ready=g->current->ops->ready(g->current);if(!state_result(ready,error))return 0;
    if(ready.value){
     if(!service(g,error))return 0;struct ssx3_native_game_state_result stopped=g->current->ops->stop(g->current);
     if(!state_result(stopped,error))return 0;if(!stopped.stopped){*error=EBUSY;return 0;}if(!service(g,error))return 0;
     if(!destroy_current(g,error))return 0;
     /* 205AE0(1,1) returns false and205AD0 returns: no state effects. */
     g->current=g->next;g->next=NULL;if(!state_result(g->current->ops->start(g->current),error))return 0;
     if(!service(g,error))return 0;(void)ssx3_native_process_input_latest(g->input);
     g->rate=0.0f;iterations=0;retried=0;g->mode=0;
    }
    break;}
   case 3:{
    struct ssx3_native_game_state_result ready=g->current->ops->ready(g->current);if(!state_result(ready,error))return 0;
    if(ready.value){
     if(!service(g,error))return 0;struct ssx3_native_game_state_result stopped=g->current->ops->stop(g->current);
     if(!state_result(stopped,error))return 0;if(!stopped.stopped){*error=EBUSY;return 0;}if(!service(g,error))return 0;
     if(!destroy_current(g,error))return 0;g->current=NULL;*running=0;return 1;
    }
    break;}
   case 0:
    if(g->next){ssx3_native_game_transition_begin(&g->transition,10.0f);
     if(!bind_state_actor(g,g->next,error))return 0;
     if(!ssx3_native_execution_manager_submit(g->execution,&g->next->task,error))return 0;g->mode=1;}
    break;
   }
   int timed=0;enum physics_phase phase=PHYSICS_NONE;uint64_t wake=0,present_after=0;
   for(;;){
    int input_consumed=0;
    if(!input_phase(g,&input_consumed,&timed,&phase,&wake,&present_after,error))return 0;
    if(phase==PHYSICS_RETRY){
     if(!timed_wait(g,wake,timed==SSX3_DEADLINE_STARTING?"starting":"physics_retry",timed,error)||!dispatch(g,error))return 0;
     continue;
    }
    if(iterations&&!g->mode&&!g->next&&phase==PHYSICS_IDLE&&present_after&&
       (timed==SSX3_DEADLINE_PHYSICS||timed==SSX3_DEADLINE_REPLAY_STEP)){
     if(!timed_wait(g,present_after,present_after==wake?"presented_step":"draw_start",timed,error)||!dispatch(g,error))return 0;
     continue;
    }
    if(phase==PHYSICS_COMPLETED){if(!dispatch(g,error))return 0;continue;}
    if(!input_consumed)break;
    if(!service(g,error))return 0;++iterations;
    if(!timed&&signed_bits(iterations)>g->max_updates){iterations+=ssx3_native_process_input_latest(g->input);break;}
    if(g->input_sample_observer)g->input_sample_observer(g->input_sample_observer_context);
    if(ssx3_native_actor_scope_suspended(g->callbacks->actor)&&!dispatch(g,error))return 0;
    uint32_t frame=atomic_load_explicit(&g->game_updates,memory_order_relaxed);atomic_store_explicit(&g->game_updates,frame+1u,memory_order_relaxed);uint64_t profile_start=loop_profile_begin();struct ssx3_native_game_state_result update=g->current->ops->update(g->current);if(loop_profile_active)loop_profile_add(&loop_profile_active->update_ns,profile_start);if(!state_result(update,error))return 0;
    if(g->input_observer)g->input_observer(g->input_observer_context);
    if(!service(g,error))return 0;
    if(timed&&signed_bits(iterations)>=g->max_updates)break;
   }
   int should_draw=iterations!=0;
   if(should_draw){
    if(loop_profile_active){
     loop_profile_active->draw_attempts=ssx3_frame_profile_sum(loop_profile_active->draw_attempts,1);
     if(g->draw_policy==1&&signed_bits(iterations)<=1)loop_profile_active->retail_gate_bypasses=ssx3_frame_profile_sum(loop_profile_active->retail_gate_bypasses,1);
    }
    uint64_t profile_start=loop_profile_begin();struct ssx3_native_game_state_result draw=g->current->ops->draw(g->current);if(loop_profile_active)loop_profile_add(&loop_profile_active->draw_ns,profile_start);if(!state_result(draw,error))return 0;should_draw=draw.value;
    if(loop_profile_active&&!should_draw)loop_profile_active->draw_declines=ssx3_frame_profile_sum(loop_profile_active->draw_declines,1);
   }
   if(should_draw){
    if(!service(g,error))return 0;
    enum ssx3_numeric_order cmp=ssx3_native_original_compare_f32(g->rate,0.0f);
    g->rate=(cmp==SSX3_NUM_GREATER)?ssx3_native_original_frame_rate_smooth(g->rate_weight,g->frequency,g->scale,signed_bits(iterations),g->rate):ssx3_native_original_frame_rate_initial(g->frequency,g->scale,signed_bits(iterations));
    return 1;
   }
   const char *cause=phase==INPUT_CAPTURE_BUSY?"capture":phase==INPUT_ROW_BUSY?"row":phase==INPUT_CONSUME_BUSY?"consume":"physics";
   int idle_draw=!iterations&&!g->mode&&!g->next&&g->current->ops->present;
   if(idle_draw&&phase==PHYSICS_IDLE&&present_after){
    if(present_after<wake){wake=present_after;cause="render_slot";}
   }else if(idle_draw&&(phase==PHYSICS_IDLE||timed==SSX3_DEADLINE_NONE||timed==SSX3_DEADLINE_SUSPENDED)){
    uint64_t next=0,begin=loop_profile_begin();int submitted=0;
    int e=g->current->ops->present(g->current,&next,&submitted);
    if(loop_profile_active){
     loop_profile_add(&loop_profile_active->draw_ns,begin);
     if(submitted)loop_profile_active->draw_attempts=ssx3_frame_profile_sum(loop_profile_active->draw_attempts,1);
    }
    if(e){*error=e;return 0;}
    if(submitted){retried=0;if(!service(g,error))return 0;continue;}
    if(next&&(!wake||next<wake)){
     uint64_t now=0;int clock_error=ssx3_native_fixed_clock_now(&now);
     if(clock_error){*error=clock_error;return 0;}
     if(ssx3_native_present_wake(next,now,&wake,&retried))cause=next<=now?"render_due":"render";
    }
   }
   if(((timed==SSX3_DEADLINE_NONE||timed==SSX3_DEADLINE_SUSPENDED)&&wake)||timed==SSX3_DEADLINE_PHYSICS||timed==SSX3_DEADLINE_REPLAY_STEP||(timed==SSX3_DEADLINE_REPLAY_ROW&&phase==PHYSICS_IDLE)){if(!timed_wait(g,wake,cause,timed,error))return 0;}
   else if(!wait_service(g,error))return 0;
  }
}
int ssx3_native_game_loop_frame(struct ssx3_native_game_loop *g,int *running,int *error)
{
 if(!ssx3_frame_profile_enabled()||!g||!running||!error||!g->current||!g->input||!g->execution||!g->callbacks||!ssx3_process_callbacks_is_actor(g->callbacks))return loop_frame_run(g,running,error);
 struct loop_profile profile={.valid=1};struct loop_profile *prior=loop_profile_active;loop_profile_active=&profile;
 struct ssx3_frame_profile_stamp start=ssx3_frame_profile_now();
 uint32_t before=atomic_load_explicit(&g->game_updates,memory_order_relaxed),mode=g->mode;uintptr_t state=(uintptr_t)g->current;
 int ok=loop_frame_run(g,running,error);struct ssx3_frame_profile_stamp end=ssx3_frame_profile_now();loop_profile_active=prior;
 ssx3_frame_profile_log("NATIVE_LOOP_FRAME loop=%llu state_before=%llu state_after=%llu mode_before=%u mode_after=%u updates_before=%u updates_after=%u start_ns=%llu monotonic_ns=%llu wall_ns=%llu cpu_ns=%llu clock_valid=%u phases_valid=%u result=%d running=%d error=%d dispatch_ns=%llu service_ns=%llu wait_ns=%llu update_ns=%llu draw_ns=%llu retail_draw_policy=%u draw_attempts=%llu draw_declines=%llu retail_gate_bypasses=%llu\n",
  (unsigned long long)(uintptr_t)g,(unsigned long long)state,(unsigned long long)(uintptr_t)g->current,mode,g->mode,before,atomic_load_explicit(&g->game_updates,memory_order_relaxed),
  (unsigned long long)start.wall_ns,(unsigned long long)end.wall_ns,(unsigned long long)ssx3_frame_profile_delta(start.wall_ns,end.wall_ns),(unsigned long long)ssx3_frame_profile_delta(start.cpu_ns,end.cpu_ns),ssx3_frame_profile_valid(start,end),profile.valid,ok,ok?*running:0,*error,
  (unsigned long long)profile.dispatch_ns,(unsigned long long)profile.service_ns,(unsigned long long)profile.wait_ns,(unsigned long long)profile.update_ns,(unsigned long long)profile.draw_ns,g->draw_policy,
  (unsigned long long)profile.draw_attempts,(unsigned long long)profile.draw_declines,(unsigned long long)profile.retail_gate_bypasses);
 return ok;
}
int ssx3_native_game_loop_run(struct ssx3_native_game_loop *g,struct ssx3_native_game_state *first,int *error)
{
 if(!ssx3_native_game_loop_begin(g,first,error))return 0;
 for(;;){int running=0;if(!ssx3_native_game_loop_frame(g,&running,error))return 0;if(!running)return 1;}
}
