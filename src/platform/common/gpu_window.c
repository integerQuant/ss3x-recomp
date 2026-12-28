#include "runtime/vulkan/device.h"
#include "platform/common/graphics_service.h"
#include "platform/common/gpu_window.h"
#include "platform/common/video_settings.h"
#include "platform/common/video_capabilities.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "platform/common/thread.h"
#include <SDL.h>
#include <errno.h>
struct ssx3_host_native_gpu_window {
 ssx3_host_native_gpu_window **owner;
 pthread_t thread;pthread_mutex_t lock;
 ssx3_host_graphics_service *service;
 const struct ssx3_loading_registration *loading;
 ssx3_host_native_window *window;
 struct ssx3_native_main_input_session *input;
 uint64_t generation;unsigned closing,service_needs_stop,cooperative_close;atomic_uint operational;
 struct ssx3_native_gpu_window_lifecycle lifecycle;
 struct ssx3_native_window_error cached_window_error;
 ssx3_graphics_jobs_stop_mode close_mode;
};
/* Window-only CPU/presentation authority is legal before offscreen factory
 * creation. It is distinct from the combined resource/device certificate. */
static int window_current(const ssx3_host_native_gpu_window *p){
 return p&&p->owner&&*p->owner==p&&atomic_load_explicit(&p->operational,memory_order_acquire);
}
int ssx3_host_native_gpu_window_native_current(const ssx3_host_native_gpu_window *p){
 return window_current(p)&&p->service&&ssx3_host_graphics_service_native_current(p->service);
}
static atomic_uint_fast64_t generations=1;
static struct ssx3_native_gpu_window_outcome result(enum ssx3_native_gpu_window_code c){
 struct ssx3_native_gpu_window_outcome r={0};r.code=c;return r;
}
static int is_main(void){return ssx3_host_is_main_thread();}
static enum ssx3_native_gpu_window_code enter_owner(ssx3_host_native_gpu_window *p){
 if(!p)return SSX3_NATIVE_GPU_WINDOW_ARGUMENT;
 if(!is_main()||!pthread_equal(p->thread,pthread_self()))return SSX3_NATIVE_GPU_WINDOW_THREAD;
 return pthread_mutex_trylock(&p->lock)?SSX3_NATIVE_GPU_WINDOW_BUSY:SSX3_NATIVE_GPU_WINDOW_OK;
}
static enum ssx3_native_gpu_window_code enter(ssx3_host_native_gpu_window *p){
 enum ssx3_native_gpu_window_code c=enter_owner(p);if(c)return c;
 if(p->lifecycle.cleanup_only){pthread_mutex_unlock(&p->lock);return SSX3_NATIVE_GPU_WINDOW_STATE;}
 return SSX3_NATIVE_GPU_WINDOW_OK;
}
/* Existing MAIN-only CPU error copy. No provider lookup in pure getters.
 * Keep terminal revocation even when the current return is cleanup OK. */
static void refresh_terminal(ssx3_host_native_gpu_window *p){
 if(p->window){
  struct ssx3_native_window_error current={0};
  if(ssx3_host_native_window_last_error(p->window,&current)==SSX3_NATIVE_WINDOW_OK){
   p->cached_window_error=current;
   if(current.inner.terminal.kind!=SSX3_VK_PRESENT_TERMINAL_NONE)
    atomic_store_explicit(&p->operational,0,memory_order_release);
  }
 }
}
static struct ssx3_native_gpu_window_outcome leave(ssx3_host_native_gpu_window *p,struct ssx3_native_gpu_window_outcome r){
 refresh_terminal(p);
 pthread_mutex_unlock(&p->lock);return r;
}
static int overlap(const void *a,size_t n,const void *b,size_t m){return m&&(uintptr_t)a<(uintptr_t)b+m&&(uintptr_t)b<(uintptr_t)a+n;}
static int destination(ssx3_host_native_gpu_window *p,const void *out,size_t n){
 return out&&n<=UINTPTR_MAX-(uintptr_t)out&&!overlap(out,n,p,sizeof *p)&&!overlap(out,n,p->owner,sizeof *p->owner);
}
static struct ssx3_native_gpu_window_outcome service_result(struct ssx3_graphics_service_outcome s){
 struct ssx3_native_gpu_window_outcome r=result(s.code==SSX3_GRAPHICS_SERVICE_OK?SSX3_NATIVE_GPU_WINDOW_OK:
  s.code==SSX3_GRAPHICS_SERVICE_BUSY?SSX3_NATIVE_GPU_WINDOW_BUSY:SSX3_NATIVE_GPU_WINDOW_SERVICE);r.service=s;return r;
}
static struct ssx3_native_gpu_window_outcome window_result(enum ssx3_native_window_code w){
 struct ssx3_native_gpu_window_outcome r=result(w==SSX3_NATIVE_WINDOW_OK?SSX3_NATIVE_GPU_WINDOW_OK:
  w==SSX3_NATIVE_WINDOW_BUSY?SSX3_NATIVE_GPU_WINDOW_BUSY:SSX3_NATIVE_GPU_WINDOW_WINDOW);r.window=w;return r;
}
static struct ssx3_native_gpu_window_outcome input_result(struct ssx3_native_controller_result input){
 struct ssx3_native_gpu_window_outcome r=result(SSX3_NATIVE_GPU_WINDOW_INPUT);r.input=input;return r;
}
static int sync_input_window(ssx3_host_native_gpu_window *p){
 if(!p->input)return 1;if(!p->window)return 0;struct ssx3_native_window_state state={0};
 if(ssx3_host_native_window_get_state(p->window,&state)!=SSX3_NATIVE_WINDOW_OK)return 0;
 SDL_Window *window=SDL_GetWindowFromID(state.frame.window_id);
 return window&&ssx3_native_main_input_set_window(p->input,window)&&
  ssx3_native_main_input_set_geometry(p->input,state.frame.source_width,state.frame.source_height,
   state.frame.resize_pending||state.frame.paused||state.frame.closing||state.events.close_requested);
}
uint64_t ssx3_host_native_gpu_window_input_deadline(const ssx3_host_native_gpu_window *p)
{return p?ssx3_native_main_input_poll_deadline(p->input):0;}
int ssx3_host_native_gpu_window_input_attached(const ssx3_host_native_gpu_window *p){return p&&p->input!=NULL;}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_cooperative_close(ssx3_host_native_gpu_window *p){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(p->closing||p->cooperative_close||!p->window)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 struct ssx3_native_window_state s={0};enum ssx3_native_window_code w=ssx3_host_native_window_get_state(p->window,&s);
 if(w)return leave(p,window_result(w));
 if(s.events.close_requested)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 w=ssx3_host_native_window_cooperative_close(p->window);
 if(w)return leave(p,window_result(w));
 p->cooperative_close=1;return leave(p,result(SSX3_NATIVE_GPU_WINDOW_OK));
}
static struct ssx3_native_gpu_window_outcome states(ssx3_host_native_gpu_window *p,struct ssx3_native_gpu_window_state *out){
 struct ssx3_native_gpu_window_state s={0};s.generation=p->generation;s.closing=p->closing;
 s.service_live=p->service!=NULL;s.window_live=p->window!=NULL;
 if(p->service){struct ssx3_native_gpu_window_outcome r=service_result(ssx3_host_graphics_service_get_state(p->service,&s.service));if(r.code)return r;}
 if(p->window){struct ssx3_native_gpu_window_outcome r=window_result(ssx3_host_native_window_get_state(p->window,&s.window));if(r.code)return r;}
 *out=s;return result(SSX3_NATIVE_GPU_WINDOW_OK);
}
static int service_pending(void *context){
 ssx3_host_native_gpu_window *p=context;
 if(!p->input||p->closing||!p->lifecycle.ready)return 0;
 return ssx3_native_main_input_service_pending(p->input);
}
static int service_input(void *context,uint64_t until){
 ssx3_host_native_gpu_window *p=context;
 if(!p->input||p->closing||!p->lifecycle.ready)return 0;
 return ssx3_native_main_input_service_until(p->input,until);
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_create(ssx3_host_native_gpu_window **out,
 const struct ssx3_native_gpu_window_options *o){
 if(!out||*out||!o||o->version!=1||(o->close_mode!=SSX3_GRAPHICS_STOP_DRAIN&&o->close_mode!=SSX3_GRAPHICS_STOP_CANCEL_PENDING))
  return result(SSX3_NATIVE_GPU_WINDOW_ARGUMENT);
 if(!is_main())return result(SSX3_NATIVE_GPU_WINDOW_THREAD);
 ssx3_host_native_gpu_window *p=calloc(1,sizeof *p);if(!p)return result(SSX3_NATIVE_GPU_WINDOW_RESOURCES);
 uint_fast64_t gen=atomic_load(&generations);
 do{if(gen==UINT64_MAX){free(p);return result(SSX3_NATIVE_GPU_WINDOW_RESOURCES);}}while(!atomic_compare_exchange_weak(&generations,&gen,gen+1));
 if(pthread_mutex_init(&p->lock,NULL)){free(p);return result(SSX3_NATIVE_GPU_WINDOW_RESOURCES);}
 atomic_init(&p->operational,0);p->owner=out;p->thread=pthread_self();p->generation=gen;p->lifecycle.generation=gen;p->close_mode=o->close_mode;*out=p;
 struct ssx3_native_gpu_window_outcome r=service_result(ssx3_host_graphics_service_create(&p->service,&o->service));
 if(r.code){
  /* The error may retain a real child cleanup owner. Never enter its ordinary
     state/stop APIs: its exact original member slot must survive direct retry. */
  p->closing=1;p->lifecycle.cleanup_only=1;p->lifecycle.construction_cause=r;return r;
 }
 struct ssx3_native_window_options window=o->window;
 window.wait_service=(struct ssx3_frame_wait_service){p,service_input};
 r=window_result(ssx3_host_native_window_create(&p->window,&window,NULL));
 if(r.code){
  (void)ssx3_host_native_window_last_error(p->window,&p->cached_window_error);
  p->closing=1;p->lifecycle.cleanup_only=1;p->lifecycle.construction_cause=r;
  /* Only this known-positive service birth may be sealed after window refusal.
     A native stop refusal is retained for explicit retry, not hidden success. */
  p->service_needs_stop=1;
  struct ssx3_native_gpu_window_outcome stopped=service_result(ssx3_host_graphics_service_stop(p->service,SSX3_GRAPHICS_STOP_CANCEL_PENDING));
  if(stopped.code)p->lifecycle.last_cleanup_cause=stopped;else p->service_needs_stop=0;
 }else if(!ssx3_host_graphics_service_bind_shared_context(p->service,ssx3_host_native_window_shared_context(p->window))){
  p->closing=1;p->lifecycle.cleanup_only=1;p->service_needs_stop=1;
  r=result(SSX3_NATIVE_GPU_WINDOW_STATE);p->lifecycle.construction_cause=r;
 }else {p->lifecycle.ready=1;atomic_store_explicit(&p->operational,1,memory_order_release);}
 return r;
}
ssx3_graphics_jobs_outcome ssx3_host_native_gpu_window_producer_open(ssx3_host_native_gpu_window *p,ssx3_host_graphics_producer **out){
 if(p&&(p->lifecycle.cleanup_only||!window_current(p))){
  fprintf(stderr,"SSX3_NATIVE_CURRENT_FIRST_REFUSAL stage=producer_open predicate=window_current actual=0 required=1\n");
  ssx3_graphics_jobs_outcome r={SSX3_GRAPHICS_JOBS_STATE,0,0};return r;
 }
 if(!p||!p->service){ssx3_graphics_jobs_outcome r={SSX3_GRAPHICS_JOBS_ARGUMENT,0,0};return r;}
 return ssx3_host_graphics_service_producer_open(p->service,out);
}
ssx3_graphics_jobs_outcome ssx3_host_native_gpu_window_result_read(ssx3_host_native_gpu_window *p,
 const ssx3_graphics_job_result_view *v,uint64_t offset,void *out,size_t bytes){
 if(p&&p->lifecycle.cleanup_only){ssx3_graphics_jobs_outcome r={SSX3_GRAPHICS_JOBS_STATE,0,0};return r;}
 if(!p||!p->service){ssx3_graphics_jobs_outcome r={SSX3_GRAPHICS_JOBS_ARGUMENT,0,0};return r;}
 return ssx3_host_graphics_service_result_read(p->service,v,offset,out,bytes);
}
ssx3_graphics_jobs_outcome ssx3_host_native_gpu_window_result_release(ssx3_host_native_gpu_window *p,ssx3_graphics_job_result_view *v){
 if(p&&p->lifecycle.cleanup_only){ssx3_graphics_jobs_outcome r={SSX3_GRAPHICS_JOBS_STATE,0,0};return r;}
 if(!p||!p->service){ssx3_graphics_jobs_outcome r={SSX3_GRAPHICS_JOBS_ARGUMENT,0,0};return r;}
 return ssx3_host_graphics_service_result_release(p->service,v);
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_import_initial(
 ssx3_host_native_gpu_window*p,uint64_t factory,uint64_t resource,uint32_t color,const void*rgba,size_t bytes){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(p->closing||!p->service||!p->window||!window_current(p))return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 return leave(p,service_result(ssx3_host_graphics_service_import_initial(p->service,factory,resource,color,rgba,bytes)));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_input_open(ssx3_host_native_gpu_window *p,ssx3_host_input *host,ssx3_host_input_sdl *sdl,struct ssx3_host_menu_input *menu,struct ssx3_native_input_signal signal,uint32_t refresh,uint32_t duration){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!signal.notify)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_ARGUMENT));
 if(p->input||p->closing||!p->window||ssx3_host_native_window_input_borrowed(p->window))return leave(p,result(SSX3_NATIVE_GPU_WINDOW_BUSY));
 struct ssx3_native_window_state state={0};enum ssx3_native_window_code e=ssx3_host_native_window_get_state(p->window,&state);
 if(e)return leave(p,window_result(e));SDL_Window *window=SDL_GetWindowFromID(state.frame.window_id);
 if(!window)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 struct ssx3_native_controller_result input={0};
 struct ssx3_vk_context *vk=ssx3_host_native_window_shared_context(p->window);
 if(!ssx3_native_main_input_open(&p->input,host,sdl,window,menu,signal,refresh,duration,&input))return leave(p,input_result(input));
 if(vk){vk->capture_fd=ssx3_native_main_input_capture_fd(p->input);vk->wait_context=p;vk->service_pending=service_pending;}
 return leave(p,result(SSX3_NATIVE_GPU_WINDOW_OK));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_input_close(ssx3_host_native_gpu_window *p){
 enum ssx3_native_gpu_window_code c=enter_owner(p);if(c)return result(c);
 if(!p->input)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));struct ssx3_native_controller_result input={0};
 if(!ssx3_native_main_input_close(&p->input,&input))return leave(p,input_result(input));
 struct ssx3_vk_context *vk=ssx3_host_native_window_shared_context(p->window);
 if(vk){vk->capture_fd=-1;vk->service_pending=NULL;vk->wait_context=NULL;}
 return leave(p,result(SSX3_NATIVE_GPU_WINDOW_OK));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_input_dispatch(ssx3_host_native_gpu_window *p){
 enum ssx3_native_gpu_window_code c=enter_owner(p);if(c)return result(c);
 if(!p->input)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_OK));struct ssx3_native_controller_result input={0};
 int window_ok=sync_input_window(p);int okay=ssx3_native_main_input_dispatch(p->input,&input);
 if(!window_ok&&!input.native_error)input.native_error=EINVAL;
 return leave(p,okay&&window_ok?result(SSX3_NATIVE_GPU_WINDOW_OK):input_result(input));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_input_controller(ssx3_host_native_gpu_window *p,unsigned index,struct ssx3_native_controller **out){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!p->input||!out||index>=4)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_ARGUMENT));
 *out=ssx3_native_main_input_controller(p->input,index);return leave(p,result(*out?SSX3_NATIVE_GPU_WINDOW_OK:SSX3_NATIVE_GPU_WINDOW_STATE));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_input_port_snapshot(ssx3_host_native_gpu_window *p,unsigned port,ssx3_host_input_selection *selection,uint64_t *token){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!p->input||!selection||!token||port>=4)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_ARGUMENT));
 return leave(p,result(ssx3_native_main_input_port_snapshot(p->input,port,selection,token)?SSX3_NATIVE_GPU_WINDOW_OK:SSX3_NATIVE_GPU_WINDOW_STATE));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_input_roster(ssx3_host_native_gpu_window *p,ssx3_host_input_sdl_device_info *items,uint32_t capacity,uint32_t *count){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!p->input)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));int error=0;struct ssx3_native_controller_result input={0};
 input.host=ssx3_native_main_input_roster(p->input,items,capacity,count,&error);input.native_error=error;
 return leave(p,input.host==SSX3_HOST_INPUT_OK&&!error?result(SSX3_NATIVE_GPU_WINDOW_OK):input_result(input));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_input_bind(ssx3_host_native_gpu_window *p,unsigned index,const ssx3_host_input_selection *selection,const ssx3_host_input_map_config *config,const struct ssx3_native_control_binding *bindings,size_t count,int shared,int clamp){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!p->input)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));struct ssx3_native_controller_result input={0};
 return leave(p,ssx3_native_main_input_bind(p->input,index,selection,config,bindings,count,shared,clamp,&input)?result(SSX3_NATIVE_GPU_WINDOW_OK):input_result(input));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_input_unbind(ssx3_host_native_gpu_window *p,unsigned index){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!p->input)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));struct ssx3_native_controller_result input={0};
 return leave(p,ssx3_native_main_input_unbind(p->input,index,&input)?result(SSX3_NATIVE_GPU_WINDOW_OK):input_result(input));
}
static struct ssx3_native_gpu_window_outcome pump(ssx3_host_native_gpu_window *p,unsigned defer_events,
 struct ssx3_native_gpu_window_progress *out){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!destination(p,out,sizeof *out))return leave(p,result(SSX3_NATIVE_GPU_WINDOW_ARGUMENT));
 if(!p->service||!p->window)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 struct ssx3_native_gpu_window_progress v={0};struct ssx3_native_controller_result input={0};
 int window_ok=sync_input_window(p);int input_ok=!p->input||ssx3_native_main_input_dispatch(p->input,&input);
 if(!window_ok){if(!input.native_error)input.native_error=EINVAL;input_ok=0;}
 struct ssx3_native_gpu_window_outcome r=service_result(ssx3_host_graphics_service_pump(p->service,&v.gpu));
 struct ssx3_native_window_state s={0};
 enum ssx3_native_window_code w=ssx3_host_native_window_get_state(p->window,&s);
 if(!w&&(defer_events||ssx3_host_native_window_input_borrowed(p->window)||p->loading)){
  /* Keep exact SDL/pending queue facts untouched during the original input
   * loan. Actual independent GPU service result above remains authoritative. */
  v.collect=SSX3_NATIVE_WINDOW_BUSY;v.step=SSX3_NATIVE_WINDOW_BUSY;
 }else if(!w&&p->cooperative_close&&s.events.close_requested){
  /* Remaining window facts cannot be applied after CLOSE. Their real queue
   * owner cancels them; input and GPU retirement still run on each pump. */
  if(s.events.pending)w=ssx3_host_native_window_discard_events(p->window);
 }else{
 if(!w&&!s.events.pending){v.collect=ssx3_host_native_window_collect(p->window);w=v.collect;
  if(!w)w=ssx3_host_native_window_get_state(p->window,&s);}
 if(!w&&s.events.pending){
  struct ssx3_window_event_fact head={0};
  enum ssx3_native_window_code peek=ssx3_host_native_window_peek_event(p->window,&head);
  v.step=ssx3_host_native_window_step(p->window,&v.event);w=v.step;v.event_applied=w==SSX3_NATIVE_WINDOW_OK;
  if(w&&peek==SSX3_NATIVE_WINDOW_OK)v.event.fact=head; /* diagnostic only; no applied receipt */
 }
 }
 v.close_observed=s.events.close_requested||v.event.close_requested;
 if(v.close_observed&&!p->closing&&!p->cooperative_close){
  struct ssx3_native_gpu_window_outcome stop=service_result(ssx3_host_graphics_service_stop(p->service,p->close_mode));
  if(!stop.code)p->closing=1;
  if(!r.code&&stop.code)r=stop;
 }
 r.window=w;if(!r.code&&w)r.code=w==SSX3_NATIVE_WINDOW_BUSY?SSX3_NATIVE_GPU_WINDOW_BUSY:SSX3_NATIVE_GPU_WINDOW_WINDOW;
 if(!input_ok){r.input=input;if(!r.code)r.code=SSX3_NATIVE_GPU_WINDOW_INPUT;}
 *out=v;return leave(p,r);
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_pump(ssx3_host_native_gpu_window *p,
 struct ssx3_native_gpu_window_progress *out){return pump(p,0,out);}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_source_pump(ssx3_host_native_gpu_window *p,
 struct ssx3_native_gpu_window_progress *out){return pump(p,1,out);}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_owner_wait(ssx3_host_native_gpu_window *p,uint32_t timeout){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!p->service)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 /* SDL wake events do not signal the GPU condition. Bound this real wait so
  * the MAIN loop continues dispatching admitted input and rumble work. */
 if(p->input&&timeout>1)timeout=1;
 return leave(p,service_result(ssx3_host_graphics_service_owner_wait(p->service,timeout)));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_present_image(ssx3_host_native_gpu_window *p,
 const ssx3_graphics_job_ticket *t,ssx3_native_window_receipt *out){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!p->service||!p->window)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 if(!destination(p,out,sizeof *out))return leave(p,result(SSX3_NATIVE_GPU_WINDOW_ARGUMENT));
 return leave(p,window_result(ssx3_host_native_window_submit_image(p->window,p->service,t,out)));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_present_readback(ssx3_host_native_gpu_window *p,
 const ssx3_graphics_job_ticket *t,ssx3_native_window_receipt *out){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!p->service||!p->window)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 if(!destination(p,out,sizeof *out))return leave(p,result(SSX3_NATIVE_GPU_WINDOW_ARGUMENT));
 return leave(p,window_result(ssx3_host_native_window_submit_readback(p->window,p->service,t,out)));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_decline_image(ssx3_host_native_gpu_window *p,const ssx3_graphics_job_ticket *t){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!p->service)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 return leave(p,service_result(ssx3_host_graphics_service_present_release(p->service,t)));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_decline_readback(ssx3_host_native_gpu_window *p,const ssx3_graphics_job_ticket *t){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!p->service)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 return leave(p,service_result(ssx3_host_graphics_service_readback_discard(p->service,t)));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_retry(ssx3_host_native_gpu_window *p){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!p->window)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 return leave(p,window_result(ssx3_host_native_window_retry(p->window)));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_discard(ssx3_host_native_gpu_window *p){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!p->window)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 return leave(p,window_result(ssx3_host_native_window_discard(p->window)));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_acknowledge(ssx3_host_native_gpu_window *p, ssx3_native_window_receipt *out){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!p->window)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 if(!destination(p,out,sizeof *out))return leave(p,result(SSX3_NATIVE_GPU_WINDOW_ARGUMENT));
 return leave(p,window_result(ssx3_host_native_window_acknowledge(p->window,out)));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_retain(ssx3_host_native_gpu_window *p, ssx3_native_window_view *out){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!p->window)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 if(!destination(p,out,sizeof *out))return leave(p,result(SSX3_NATIVE_GPU_WINDOW_ARGUMENT));
 return leave(p,window_result(ssx3_host_native_window_retain(p->window,out)));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_release(ssx3_host_native_gpu_window *p, ssx3_native_window_view *out){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!p->window)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 if(!destination(p,out,sizeof *out))return leave(p,result(SSX3_NATIVE_GPU_WINDOW_ARGUMENT));
 return leave(p,window_result(ssx3_host_native_window_release(p->window,out)));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_pause(ssx3_host_native_gpu_window *p, unsigned paused){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!p->window)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 return leave(p,window_result(ssx3_host_native_window_pause(p->window,paused)));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_discard_events(ssx3_host_native_gpu_window *p){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!p->window)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 return leave(p,window_result(ssx3_host_native_window_discard_events(p->window)));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_resize(ssx3_host_native_gpu_window *p,uint32_t w,uint32_t h){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!p->window)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 if(p->loading)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_BUSY));
 return leave(p,window_result(ssx3_host_native_window_resize(p->window,w,h)));
}
static int video_window_error(ssx3_host_native_window *window,enum ssx3_native_window_code code,unsigned *restored)
{
 if(code==SSX3_NATIVE_WINDOW_OK)return 0;
 if(code==SSX3_NATIVE_WINDOW_BUSY)return EAGAIN;
 if(code==SSX3_NATIVE_WINDOW_THREAD)return EPERM;
 if(code==SSX3_NATIVE_WINDOW_ARGUMENT)return EINVAL;
 if(code==SSX3_NATIVE_WINDOW_RESOURCES)return ENOMEM;
 if(code==SSX3_NATIVE_WINDOW_CLOSING)return ECANCELED;
 struct ssx3_native_window_error detail={0};
 if(window&&ssx3_host_native_window_last_error(window,&detail)==SSX3_NATIVE_WINDOW_OK){
  if(code==SSX3_NATIVE_WINDOW_SESSION&&detail.session==SSX3_FRAME_PRESENT_RESTORED){if(restored)*restored=1;return 0;}
  if(detail.inner.terminal.kind!=SSX3_VK_PRESENT_TERMINAL_NONE)return ENODEV;
  if(detail.session==SSX3_FRAME_PRESENT_BUSY)return EAGAIN;
  if(detail.session==SSX3_FRAME_PRESENT_ARGUMENT)return EINVAL;
  if(detail.session==SSX3_FRAME_PRESENT_LIMIT)return ERANGE;
  if(detail.session==SSX3_FRAME_PRESENT_RESOURCES)return ENOMEM;
  if(detail.session==SSX3_FRAME_PRESENT_CLOSING)return ECANCELED;
 }
 return EIO;
}
int ssx3_host_native_gpu_window_video_observe(void *context,struct ssx3_host_video_observation *out)
{
 ssx3_host_native_gpu_window *p=context;enum ssx3_native_gpu_window_code c=enter(p);
 if(c)return c==SSX3_NATIVE_GPU_WINDOW_THREAD?EPERM:c==SSX3_NATIVE_GPU_WINDOW_BUSY?EAGAIN:EINVAL;
 if(!destination(p,out,sizeof *out)||!p->owner||*p->owner!=p||!p->window){pthread_mutex_unlock(&p->lock);return EINVAL;}
 int error=ssx3_host_native_window_video_observe(p->window,out);
 if(!error&&p->closing)out->closing=1;
 refresh_terminal(p);pthread_mutex_unlock(&p->lock);return error;
}
int ssx3_host_native_gpu_window_video_apply(void *context,const struct ssx3_host_video_preferences *request,unsigned *restored)
{
 ssx3_host_native_gpu_window *p=context;enum ssx3_native_gpu_window_code c=enter(p);
 if(c)return c==SSX3_NATIVE_GPU_WINDOW_THREAD?EPERM:c==SSX3_NATIVE_GPU_WINDOW_BUSY?EAGAIN:EINVAL;
 if(!request||!destination(p,restored,sizeof *restored)||!p->owner||*p->owner!=p||!p->window){pthread_mutex_unlock(&p->lock);return EINVAL;}
 *restored=0;
 if(p->closing||!window_current(p)){refresh_terminal(p);int error=p->cached_window_error.inner.terminal.kind!=SSX3_VK_PRESENT_TERMINAL_NONE?ENODEV:ECANCELED;pthread_mutex_unlock(&p->lock);return error;}
 if(p->loading){pthread_mutex_unlock(&p->lock);return EAGAIN;}
 int error=ssx3_host_native_window_video_apply(p->window,request,restored);
 refresh_terminal(p);pthread_mutex_unlock(&p->lock);return error;
}
int ssx3_host_native_gpu_window_video_capabilities(void *context,struct ssx3_host_video_capabilities *out)
{
 ssx3_host_native_gpu_window *p=context;enum ssx3_native_gpu_window_code c=enter(p);
 if(c)return c==SSX3_NATIVE_GPU_WINDOW_THREAD?EPERM:c==SSX3_NATIVE_GPU_WINDOW_BUSY?EAGAIN:EINVAL;
 if(!destination(p,out,sizeof *out)||!p->owner||*p->owner!=p||!p->window){pthread_mutex_unlock(&p->lock);return EINVAL;}
 int error=ssx3_host_native_window_video_capabilities(p->window,out);
 pthread_mutex_unlock(&p->lock);return error;
}
int ssx3_host_native_gpu_window_video_close_pending(void *context,unsigned *out)
{
 ssx3_host_native_gpu_window *p=context;enum ssx3_native_gpu_window_code c=enter(p);
 if(c)return c==SSX3_NATIVE_GPU_WINDOW_THREAD?EPERM:c==SSX3_NATIVE_GPU_WINDOW_BUSY?EAGAIN:EINVAL;
 if(!destination(p,out,sizeof *out)||!p->owner||*p->owner!=p||!p->window){pthread_mutex_unlock(&p->lock);return EINVAL;}
 enum ssx3_native_window_code code=ssx3_host_native_window_close_pending(p->window,out);
 int error=video_window_error(p->window,code,NULL);refresh_terminal(p);pthread_mutex_unlock(&p->lock);return error;
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_stop(ssx3_host_native_gpu_window *p,ssx3_graphics_jobs_stop_mode mode){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(p->input)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_BUSY));
 if(!p->service)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 struct ssx3_native_gpu_window_outcome r=service_result(ssx3_host_graphics_service_stop(p->service,mode));if(!r.code){atomic_store_explicit(&p->operational,0,memory_order_release);p->closing=1;}
 return leave(p,r);
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_get_state(ssx3_host_native_gpu_window *p,struct ssx3_native_gpu_window_state *out){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!destination(p,out,sizeof *out))return leave(p,result(SSX3_NATIVE_GPU_WINDOW_ARGUMENT));
 return leave(p,states(p,out));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_last_window_error(ssx3_host_native_gpu_window *p,struct ssx3_native_window_error *out){
 enum ssx3_native_gpu_window_code c=enter_owner(p);if(c)return result(c);
 if(!destination(p,out,sizeof *out))return leave(p,result(SSX3_NATIVE_GPU_WINDOW_ARGUMENT));
 if(p->lifecycle.cleanup_only){*out=p->cached_window_error;return leave(p,result(SSX3_NATIVE_GPU_WINDOW_OK));}
 if(!p->window)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 return leave(p,window_result(ssx3_host_native_window_last_error(p->window,out)));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_get_lifecycle(ssx3_host_native_gpu_window *p,struct ssx3_native_gpu_window_lifecycle *out){
 enum ssx3_native_gpu_window_code c=enter_owner(p);if(c)return result(c);
 if(!destination(p,out,sizeof *out))return leave(p,result(SSX3_NATIVE_GPU_WINDOW_ARGUMENT));
 *out=p->lifecycle;return leave(p,result(SSX3_NATIVE_GPU_WINDOW_OK));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_destroy(ssx3_host_native_gpu_window **owner){
 if(!owner||!*owner)return result(SSX3_NATIVE_GPU_WINDOW_ARGUMENT);
 ssx3_host_native_gpu_window *p=*owner;enum ssx3_native_gpu_window_code c=enter_owner(p);if(c)return result(c);
 if(p->owner!=owner)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 if(p->input)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_BUSY));
 if(p->loading)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_BUSY));
 if(p->window&&ssx3_host_native_window_input_borrowed(p->window))return leave(p,result(SSX3_NATIVE_GPU_WINDOW_BUSY));
 struct ssx3_native_gpu_window_outcome r=result(SSX3_NATIVE_GPU_WINDOW_OK);
 if(!p->lifecycle.cleanup_only){
  struct ssx3_native_gpu_window_state s={0};r=states(p,&s);if(r.code)return leave(p,r);
  const ssx3_graphics_jobs_state *q=&s.service.queue;
  if(q->active_producers||q->queued||q->claimed||q->done||q->acked||q->retiring||q->active_views||q->waiters||q->owner_active||
   s.service.resource_holds||s.service.readback_holds||s.window.events.pending||s.window.frame.active_views||
   s.window.frame.candidate||s.window.frame.pending_ack||s.window.frame.active_alarms||s.window.frame.active_gamma)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_BUSY));
  if(!p->closing)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
  /* Quiescence was actually checked while ordinary APIs were still valid.
     From here all cleanup retries are terminal; never repeat that preflight
     through a child whose pthread primitives may already be destroyed. */
  atomic_store_explicit(&p->operational,0,memory_order_release);p->lifecycle.cleanup_only=1;p->lifecycle.ready=0;
 }
 if(p->service){
  if(p->service_needs_stop){
   struct ssx3_graphics_service_lifecycle life={0};r=service_result(ssx3_host_graphics_service_get_lifecycle(p->service,&life));
   if(r.code){p->lifecycle.last_cleanup_cause=r;return leave(p,r);}
   if(life.ordinary_api_enabled){
    r=service_result(ssx3_host_graphics_service_stop(p->service,SSX3_GRAPHICS_STOP_CANCEL_PENDING));
    if(r.code){p->lifecycle.last_cleanup_cause=r;return leave(p,r);}
   }
   p->service_needs_stop=0;
  }
  r=service_result(ssx3_host_graphics_service_destroy(&p->service));
  if(r.code){p->lifecycle.last_cleanup_cause=r;return leave(p,r);}
 }
 /* Actual positive service consumption precedes any window release. The
    existing window owner performs its own real BUSY/partial SDK judgment. */
 if(p->window){
  r=window_result(ssx3_host_native_window_destroy(&p->window));
  if(r.code){
   p->lifecycle.last_cleanup_cause=r;
   (void)ssx3_host_native_window_last_error(p->window,&p->cached_window_error);
   return leave(p,r);
  }
 }
 pthread_mutex_unlock(&p->lock);pthread_mutex_destroy(&p->lock);free(p);*owner=NULL;return result(SSX3_NATIVE_GPU_WINDOW_OK);
}

ssx3_frame_clock_outcome ssx3_host_native_gpu_window_alarm_open(ssx3_host_native_gpu_window *p,ssx3_host_clock_alarm **out){
 enum ssx3_native_gpu_window_code c=enter(p);ssx3_frame_clock_outcome r={0};
 if(c){r.code=c==SSX3_NATIVE_GPU_WINDOW_THREAD?SSX3_FRAME_CLOCK_THREAD:c==SSX3_NATIVE_GPU_WINDOW_BUSY?SSX3_FRAME_CLOCK_BUSY:SSX3_FRAME_CLOCK_ARGUMENT;return r;}
 if(p->closing||!p->window)r.code=SSX3_FRAME_CLOCK_STATE;
 else if(!destination(p,out,sizeof *out))r.code=SSX3_FRAME_CLOCK_ARGUMENT;
 else r=ssx3_host_native_window_alarm_open(p->window,out);
 refresh_terminal(p);
 pthread_mutex_unlock(&p->lock);return r;
}

struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_resource_acquire(
 ssx3_host_native_gpu_window *p,uint32_t role,ssx3_graphics_service_resource_loan **out){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!ssx3_host_native_gpu_window_native_current(p)){
  fprintf(stderr,"SSX3_NATIVE_CURRENT_FIRST_REFUSAL stage=resource_acquire predicate=window_native_current actual=0 required=1\n");
  return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 }
 if(p->closing||!p->service)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 return leave(p,service_result(ssx3_host_graphics_service_resource_acquire(p->service,role,out)));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_resource_release(
 ssx3_host_native_gpu_window *p,ssx3_graphics_service_resource_loan **out){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!p->service)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 return leave(p,service_result(ssx3_host_graphics_service_resource_release(p->service,out)));
}

struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_reset(
 ssx3_host_native_gpu_window *p,const struct ssx3_host_graphics_configuration *request,
 struct ssx3_graphics_service_reset_receipt *out){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!ssx3_host_native_gpu_window_native_current(p)){
  fprintf(stderr,"SSX3_NATIVE_CURRENT_FIRST_REFUSAL stage=reset predicate=window_native_current actual=0 required=1\n");
  return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 }
 if(!request||!out)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_ARGUMENT));
 if(p->closing||!p->service||!p->window)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 struct ssx3_native_gpu_window_state st={0};struct ssx3_native_gpu_window_outcome r=states(p,&st);
 if(r.code)return leave(p,r);
 /* This operation replaces only the Vulkan resource image bundle. The shown window,
    frame clock and its exact-slot alarms remain owned and unchanged; alarms
    do not borrow GL planes. Window/clock teardown still rejects live alarms. */
 if(st.window.events.pending||st.window.frame.active_views||st.window.frame.candidate||
 st.window.frame.pending_ack)
  return leave(p,result(SSX3_NATIVE_GPU_WINDOW_BUSY));
 return leave(p,service_result(ssx3_host_graphics_service_reset(p->service,request,out)));
}

struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_viewport(
 ssx3_host_native_gpu_window *p,uint64_t expected,const struct ssx3_gpu_gl_viewport_request *q,
 struct ssx3_gpu_gl_viewport_receipt *out){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!ssx3_host_native_gpu_window_native_current(p)){
  fprintf(stderr,"SSX3_NATIVE_CURRENT_FIRST_REFUSAL stage=viewport predicate=window_native_current actual=0 required=1\n");
  return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 }
 if(!q||!out)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_ARGUMENT));
 if(p->closing||!p->window||!p->service)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 struct ssx3_native_gpu_window_state st={0};struct ssx3_native_gpu_window_outcome o=states(p,&st);if(o.code)return leave(p,o);
 if(st.window.events.pending||st.window.frame.active_views||st.window.frame.candidate||st.window.frame.pending_ack)
  return leave(p,result(SSX3_NATIVE_GPU_WINDOW_BUSY));
 return leave(p,service_result(ssx3_host_graphics_service_viewport(p->service,expected,q,out)));
}

ssx3_input_window_outcome ssx3_host_native_gpu_window_input_parent(ssx3_host_native_gpu_window *p,ssx3_input_window_parent_callbacks *out){
 enum ssx3_native_gpu_window_code code=enter(p);if(code)return (ssx3_input_window_outcome){.code=code==SSX3_NATIVE_GPU_WINDOW_THREAD?SSX3_INPUT_WINDOW_THREAD:code==SSX3_NATIVE_GPU_WINDOW_BUSY?SSX3_INPUT_WINDOW_BUSY:SSX3_INPUT_WINDOW_STATE,.lower_code=code};
 ssx3_input_window_outcome r=ssx3_host_native_window_input_parent(p->window,out);refresh_terminal(p);
 pthread_mutex_unlock(&p->lock);return r;
}
int ssx3_host_native_gpu_window_input_borrowed(const ssx3_host_native_gpu_window *p){return p&&p->window&&ssx3_host_native_window_input_borrowed(p->window);}

struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_gamma_install(
 ssx3_host_native_gpu_window *p,const unsigned char b[768],struct ssx3_frame_gamma_receipt *r){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!destination(p,r,sizeof *r))return leave(p,result(SSX3_NATIVE_GPU_WINDOW_ARGUMENT));
 if(p->closing||!p->window)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 if(!window_current(p)){
  fprintf(stderr,"SSX3_NATIVE_CURRENT_FIRST_REFUSAL stage=gamma_install predicate=window_operational actual=0 required=1\n");
  return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 }
 return leave(p,window_result(ssx3_host_native_window_gamma_install(p->window,b,r)));
}
int ssx3_host_native_gpu_window_gamma_current(const ssx3_host_native_gpu_window *p,
 const struct ssx3_frame_gamma_receipt *r){
 /* Window-only CPU-LUT certificate, not offscreen GPU authority. Actual
    WSI terminal revokes it; the lower exact CPU lease stays releasable. */
 return window_current(p)&&p->lifecycle.ready&&!p->lifecycle.cleanup_only&&
  p->window&&ssx3_host_native_window_gamma_current(p->window,r);
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_gamma_release(
 ssx3_host_native_gpu_window *p,struct ssx3_frame_gamma_receipt *r){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!p->window)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 return leave(p,window_result(ssx3_host_native_window_gamma_release(p->window,r)));
}

struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_loading_register(ssx3_host_native_gpu_window *p,const struct ssx3_loading_registration *reg){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(p->loading||p->closing||!p->service||!p->window||!ssx3_host_native_gpu_window_native_current(p))return leave(p,result(SSX3_NATIVE_GPU_WINDOW_BUSY));
 struct ssx3_native_gpu_window_state s={0};struct ssx3_native_gpu_window_outcome o=states(p,&s);if(o.code)return leave(p,o);
 if(s.window.frame.candidate||s.window.frame.pending_ack||s.window.frame.active_views||s.window.events.pending)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_BUSY));
 o=service_result(ssx3_host_graphics_service_loading_register(p->service,reg));if(!o.code)p->loading=reg;return leave(p,o);
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_loading_unregister(ssx3_host_native_gpu_window *p,const struct ssx3_loading_registration *reg){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!reg||p->loading!=reg)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 struct ssx3_native_gpu_window_state s={0};struct ssx3_native_gpu_window_outcome o=states(p,&s);if(o.code)return leave(p,o);
 if(s.window.frame.candidate||s.window.frame.pending_ack||s.window.frame.active_views)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_BUSY));
 o=service_result(ssx3_host_graphics_service_loading_unregister(p->service,reg));if(!o.code)p->loading=NULL;return leave(p,o);
}

struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_loading_discard(ssx3_host_native_gpu_window *p,const struct ssx3_loading_registration *reg,uint64_t token){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(p->loading!=reg||!p->service)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 return leave(p,service_result(ssx3_host_graphics_service_loading_discard(p->service,reg,token)));
}

struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_gamma_runtime(
 ssx3_host_native_gpu_window *p,const unsigned char b[768],unsigned apply,unsigned *matches){
 enum ssx3_native_gpu_window_code c=enter_owner(p);if(c)return result(c);
 if(!p->window)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 if(p->closing||p->lifecycle.cleanup_only||!window_current(p)){
  if(!apply)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
  return leave(p,window_result(ssx3_host_native_window_gamma_finish_stopped(p->window,b,matches)));
 }
 return leave(p,window_result(ssx3_host_native_window_gamma_runtime(p->window,b,apply,matches)));
}

struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_texture(ssx3_host_native_gpu_window*p,uint64_t factory,const struct ssx3_texture_request*q){
 int cleanup=q&&(q->action==SSX3_TEXTURE_DISCARD||q->action==SSX3_TEXTURE_UNBIND);
 enum ssx3_native_gpu_window_code e=cleanup?enter_owner(p):enter(p);if(e)return result(e);
 if(!p->owner||*p->owner!=p||!p->service||
    (!cleanup&&(!p->window||p->closing||!window_current(p))))return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 return leave(p,service_result(ssx3_host_graphics_service_texture(p->service,factory,q)));
}

struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_draw(ssx3_host_native_gpu_window*p,uint64_t factory,uint64_t resource,uint32_t color,uint32_t stage,const struct ssx3_vk_runtime_draw_request*request,int resume,unsigned*pending){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(!p->service||(!resume&&(p->closing||!p->window||!window_current(p))))return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 return leave(p,service_result(ssx3_host_graphics_service_draw(p->service,factory,resource,color,stage,request,resume,pending)));
}

struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_draw_readback(ssx3_host_native_gpu_window*p,uint64_t factory,uint64_t resource,uint32_t color,void*rgba,void*depth,size_t bytes,unsigned*pending){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(p->closing||!p->service||!p->window||!window_current(p))return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 return leave(p,service_result(ssx3_host_graphics_service_draw_readback(p->service,factory,resource,color,rgba,depth,bytes,pending)));
}

enum ssx3_vk_status ssx3_host_native_gpu_window_native_image(ssx3_host_native_gpu_window *p,
                                                              struct ssx3_native_image_call *q)
{
 if(!q)return SSX3_VK_ARGUMENT;
 enum ssx3_native_gpu_window_code entered=enter_owner(p);
 if(entered)return entered==SSX3_NATIVE_GPU_WINDOW_THREAD?SSX3_VK_THREAD:SSX3_VK_BUSY;
 int cleanup=ssx3_native_image_call_is_cleanup(q);
 enum ssx3_vk_status status=((!cleanup&&!window_current(p))||!p->service)?SSX3_VK_NOT_READY:
     ssx3_host_graphics_service_native_image(p->service,q);
 pthread_mutex_unlock(&p->lock);
 return status;
}

struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_display_enable(ssx3_host_native_gpu_window *p){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);if(!p->window)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 return leave(p,window_result(ssx3_host_native_window_display_enable(p->window)));
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_display_pump(ssx3_host_native_gpu_window *p){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);if(!p->window)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 return leave(p,window_result(ssx3_host_native_window_display_pump(p->window)));
}

struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_display_drain(ssx3_host_native_gpu_window *p){
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);if(!p->window)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 return leave(p,window_result(ssx3_host_native_window_display_drain(p->window)));
}

struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_display_stop(ssx3_host_native_gpu_window *p){
 enum ssx3_native_gpu_window_code c=enter_owner(p);if(c)return result(c);if(!p->window)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 return leave(p,window_result(ssx3_host_native_window_display_stop(p->window)));
}

struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_display_command_owned(ssx3_host_native_gpu_window *p,unsigned *out){
 enum ssx3_native_gpu_window_code c=enter_owner(p);if(c)return result(c);if(!p->window)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 if(!destination(p,out,sizeof *out))return leave(p,result(SSX3_NATIVE_GPU_WINDOW_ARGUMENT));
 return leave(p,window_result(ssx3_host_native_window_display_command_owned(p->window,out)));
}

int ssx3_host_native_gpu_window_source_quiesce(ssx3_host_native_gpu_window *p)
{
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return c==SSX3_NATIVE_GPU_WINDOW_BUSY?EAGAIN:EINVAL;
 int e=p->closing?ECANCELED:p->window?ssx3_host_native_window_source_quiesce(p->window):ENODEV;
 pthread_mutex_unlock(&p->lock);return e;
}
int ssx3_host_native_gpu_window_source_extent(ssx3_host_native_gpu_window *p,uint32_t w,uint32_t h)
{return ssx3_host_native_gpu_window_source_configuration(p,w,h,1,1);}
int ssx3_host_native_gpu_window_source_configuration(ssx3_host_native_gpu_window *p,uint32_t w,uint32_t h,unsigned scale,unsigned samples)
{
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return c==SSX3_NATIVE_GPU_WINDOW_BUSY?EAGAIN:EINVAL;
 int e=p->closing?ECANCELED:p->window?ssx3_host_native_window_source_configuration(p->window,w,h,scale,samples):ENODEV;
 pthread_mutex_unlock(&p->lock);return e;
}
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_source_change(ssx3_host_native_gpu_window *p,const struct ssx3_host_graphics_configuration *q,enum ssx3_graphics_service_source_action action,struct ssx3_graphics_service_source_receipt *out)
{
 enum ssx3_native_gpu_window_code c=enter(p);if(c)return result(c);
 if(p->closing||!p->window||!p->service)return leave(p,result(SSX3_NATIVE_GPU_WINDOW_STATE));
 return leave(p,service_result(ssx3_host_graphics_service_source_change(p->service,q,action,out)));
}

int ssx3_host_native_gpu_window_source_cancel(ssx3_host_native_gpu_window *p)
{
 enum ssx3_native_gpu_window_code c=enter_owner(p);if(c)return c==SSX3_NATIVE_GPU_WINDOW_BUSY?EAGAIN:EINVAL;
 struct ssx3_graphics_service_outcome o={0};if(p->service)o=ssx3_host_graphics_service_source_cancel(p->service);
 pthread_mutex_unlock(&p->lock);return !o.code?0:o.code==SSX3_GRAPHICS_SERVICE_BUSY?EAGAIN:EIO;
}
