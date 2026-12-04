#include "native_game_loop.h"
#include "native_actor.h"
#include "native_renderer_numeric.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
/* 2055E0 uses the reconstructed native CRT exp and its real error effects.
 * Complete game-state/input callers remain required before activation. */
static int dispatch(struct ssx3_native_game_loop *,int *);
static int service(struct ssx3_native_game_loop *g,int *error)
{
 if(!ssx3_native_actor_service_current(error))return 0;
 int ok=ssx3_native_execution_manager_service_callback(g->execution,error);
 if(!ok)fprintf(stderr,"game loop Source service: error=%d\n",*error);
 if(ok&&ssx3_native_actor_scope_suspended(g->callbacks->actor))return dispatch(g,error);
 return ok;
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
static int dispatch(struct ssx3_native_game_loop *g,int *error)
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
static int pump_and_wait(struct ssx3_native_game_loop *g,int *error)
{
 if(!dispatch(g,error))return 0;
 if(!ssx3_native_execution_manager_wait(g->execution,error))return 0;
 return service(g,error);
}
static int wait_service(struct ssx3_native_game_loop *g,int *error)
{if(!ssx3_native_execution_manager_wait(g->execution,error))return 0;return service(g,error);}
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
int ssx3_native_game_loop_frame(struct ssx3_native_game_loop *g,int *running,int *error)
{
 if(!g||!running||!error||!g->current||!g->input||!g->execution||!g->callbacks||!ssx3_process_callbacks_is_actor(g->callbacks))return 0;
 *error=0;*running=1;
  uint32_t iterations=0;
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
     g->rate=0.0f;iterations=0;g->mode=0;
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
   if(ssx3_native_process_input_consume(g->input))do{
    if(!service(g,error))return 0;++iterations;
    if(signed_bits(iterations)>g->max_updates){iterations+=ssx3_native_process_input_latest(g->input);break;}
    if(g->input_sample_observer)g->input_sample_observer(g->input_sample_observer_context);
    if(ssx3_native_actor_scope_suspended(g->callbacks->actor)&&!dispatch(g,error))return 0;
    uint32_t frame=atomic_load_explicit(&g->game_updates,memory_order_relaxed);atomic_store_explicit(&g->game_updates,frame+1u,memory_order_relaxed);if(!state_result(g->current->ops->update(g->current),error))return 0;
    if(g->input_observer)g->input_observer(g->input_observer_context);
    if(!service(g,error))return 0;
   }while(ssx3_native_process_input_consume(g->input));
   int should_draw=(g->draw_policy==1&&signed_bits(iterations)>1)||(g->draw_policy==0&&iterations!=0);
   if(should_draw){struct ssx3_native_game_state_result draw=g->current->ops->draw(g->current);if(!state_result(draw,error))return 0;should_draw=draw.value;}
   if(should_draw){
    if(!service(g,error))return 0;
    enum ssx3_numeric_order cmp=ssx3_native_original_compare_f32(g->rate,0.0f);
    g->rate=(cmp==SSX3_NUM_GREATER)?ssx3_native_original_frame_rate_smooth(g->rate_weight,g->frequency,g->scale,signed_bits(iterations),g->rate):ssx3_native_original_frame_rate_initial(g->frequency,g->scale,signed_bits(iterations));
    return 1;
   }
   if(!wait_service(g,error))return 0;
  }
}
int ssx3_native_game_loop_run(struct ssx3_native_game_loop *g,struct ssx3_native_game_state *first,int *error)
{
 if(!ssx3_native_game_loop_begin(g,first,error))return 0;
 for(;;){int running=0;if(!ssx3_native_game_loop_frame(g,&running,error))return 0;if(!running)return 1;}
}
