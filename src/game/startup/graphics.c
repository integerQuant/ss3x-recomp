#include "platform/common/condition.h"
#include "platform/common/gpu_window.h"
#include "platform/common/frame_profile.h"
#include "startup/graphics.h"
#include "startup/presentation_timing.h"
#include "runtime/vulkan/runtime_draw.h"
#include "startup/loading_graphics.h"
#include "input/process_input.h"
#include "platform/common/video_settings.h"
#include "platform/common/menu_input.h"
/* The actual G4 provider is supplied by the integrated late probe owner.
 * Old phase8 standalone clients link without it; loading never substitutes it. */
#pragma weak ssx3_loading_material_native_retain
#pragma weak ssx3_loading_material_native_validate
#pragma weak ssx3_loading_material_native_release
#include <pthread.h>
#include <SDL.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include <sched.h>
#include "platform/common/thread.h"
struct operation {
 unsigned active,index,submitted,acquired,released,acked,failed;
 ssx3_native_graphics_operation kind;
 struct ssx3_host_graphics_configuration create;
 ssx3_native_graphics_clear clear;
 ssx3_graphics_job_request request;
 ssx3_graphics_job_ticket ticket;
 ssx3_graphics_job_result_view view;
 ssx3_native_graphics_receipt receipt;
};
struct image_profile_observation {
 struct ssx3_frame_profile_stamp source_start,source_end,main_start,main_end;
 unsigned transported,main_called;int main_status;
};
struct image_profile_totals {
 uint64_t source_calls,source_wall_valid,source_cpu_valid,source_wall_ns,source_cpu_ns;
 uint64_t main_calls,main_wall_valid,main_cpu_valid,main_wall_ns,main_cpu_ns;
 uint64_t status_nonzero,transport_errors,main_status_nonzero,packets,reported_calls;
};
struct ssx3_startup_native_graphics_producer {
 ssx3_frame_clock_frame pacing;
 ssx3_startup_native_graphics_producer **owner;
 struct ssx3_startup_native_graphics *core;
 pthread_t thread;uint64_t birth;
 ssx3_host_graphics_producer *endpoint;
 uint64_t factory,resource;unsigned phase,color,closed,fault,draw_active,draw_phase;
 struct ssx3_graphics *frame_owner;ssx3_native_graphics_outcome (*frame_flush)(struct ssx3_graphics *,unsigned);
 void *targets_context;int (*targets_action)(void *,unsigned,uint32_t,uint32_t);
 uint64_t draw_factory,draw_resource;uint32_t draw_color,draw_stage;
 unsigned frame_batch_pending,vector_failure_valid;ssx3_native_graphics_outcome vector_failure;
 struct operation op;
 struct image_profile_totals image_profile[SSX3_IMAGE_TARGETS+1];
};
struct ssx3_startup_native_graphics_loan {
 ssx3_startup_native_graphics_loan **owner;
 struct ssx3_startup_native_graphics *core;
 ssx3_graphics_service_resource_loan *lower;
 ssx3_native_graphics_resource_loan_info info;
 atomic_uint live;
};
struct ssx3_native_graphics_reset_loan {
 ssx3_native_graphics_reset_loan **owner;
 struct ssx3_startup_native_graphics *core;
 ssx3_native_graphics_reset_receipt *original;
 ssx3_native_graphics_reset_receipt snapshot;
 atomic_uint live,published;
 unsigned started;
};
struct ssx3_startup_native_graphics {
 ssx3_startup_native_graphics **owner;pthread_t creator;
 pthread_mutex_t mutex;pthread_cond_t condition;pthread_condattr_t attributes;
 unsigned mutex_live,condition_live,attributes_live,cleanup_only;
 ssx3_host_native_gpu_window *window;
 struct ssx3_host_menu_input *menu_input;
 struct ssx3_frame_gamma_receipt *gamma_original;
 ssx3_native_graphics_options options;uint64_t generation,next_operation;
 struct ssx3_startup_native_graphics_producer *producer;
 struct ssx3_startup_loading_graphics *loading;
 unsigned opening,closing,stopping,loan_live,reset_allocated,viewport_used,runtime_mode,cooperative_close,host_closed;
 uint64_t next_loan,work_sequence,native_image_refs;
 unsigned input_pending;
 /* MAIN-only: give a completed direct Source request its next service turn
  * before starting another replay of the previously presented scene. */
 unsigned direct_service_turn,display_enabled,direct_pump_skip;
 unsigned video_resize_gate,video_resize_wanted,video_terminal,video_close_seen;struct ssx3_host_video_preferences video_request;
 unsigned source_phase,source_requested,source_command,source_command_done;
 uint64_t video_wait_started,video_wait_last;
 uint32_t source_old_width,source_old_height,source_command_width,source_command_height;
 unsigned source_scale,source_old_scale,source_samples;
 int source_result,source_error;
 atomic_uint source_parked,source_dispatch,texture_quality,frame_limit;
 struct ssx3_graphics_service_source_receipt source_receipt;
 unsigned blank_owned,blank_input_focus;Uint32 blank_window_id;uint64_t blank_window_generation;
 atomic_uint_fast64_t viewport_epoch;
 struct ssx3_native_graphics_reset_loan reset;
 struct ssx3_startup_native_graphics_loan loans[16];
 struct {unsigned active,done,aborted;ssx3_graphics_job_ticket ticket;
  ssx3_native_window_receipt receipt,completed;} present;
 struct {unsigned pending,done,visibility,gamma_kind,gamma_match,import_kind,texture_kind,draw_kind,draw_pending,vector_failure_valid,input_lifecycle;
  struct ssx3_native_process_input **input_owner;struct ssx3_native_process_input_outcome *input_outcome;uint32_t input_focus,input_refresh,input_duration;ssx3_native_graphics_outcome vector_failure;
  uint64_t draw_factory,draw_resource;uint32_t draw_color,draw_stage;const struct ssx3_vk_runtime_draw_request *draw_request;const struct ssx3_sdk_draw_packet *draw_packets;unsigned draw_packet_count;void *draw_rgba,*draw_depth;size_t draw_bytes;
  uint64_t texture_factory;struct ssx3_texture_request texture;
  struct ssx3_native_image_call *native_image;
  struct image_profile_observation image_profile;
  uint64_t import_factory,import_resource;uint32_t import_color;const void *import_bytes;size_t import_size;
  unsigned char gamma_bytes[768];struct ssx3_native_gpu_window_state value;
  ssx3_native_graphics_outcome outcome;} display_query;
 ssx3_native_graphics_outcome first;
};
static atomic_uint_fast64_t next_generation=ATOMIC_VAR_INIT(1),next_birth=ATOMIC_VAR_INIT(1);
static _Thread_local uint64_t thread_birth;
static uint64_t identity(atomic_uint_fast64_t *a){uint_fast64_t n=atomic_load(a);
 while(n<UINT64_MAX){if(atomic_compare_exchange_weak(a,&n,n+1))return n;}return 0;}
static void advance_work_locked(ssx3_startup_native_graphics *c){
 if(c->work_sequence!=UINT64_MAX)++c->work_sequence;
}
static void queued_work_locked(ssx3_startup_native_graphics *c){
 advance_work_locked(c);
 pthread_cond_broadcast(&c->condition);
}
static void input_queued(void *context){
 ssx3_startup_native_graphics *c=context;
 pthread_mutex_lock(&c->mutex);
 c->input_pending=1;
 queued_work_locked(c);
 pthread_mutex_unlock(&c->mutex);
}
static void queued_work(ssx3_startup_native_graphics *c){
 pthread_mutex_lock(&c->mutex);
 queued_work_locked(c);
 pthread_mutex_unlock(&c->mutex);
}
/* Called under c->mutex for each real direct request publication. */
static void request_enqueued_locked(ssx3_startup_native_graphics *c){
 c->display_query.pending=1;
 advance_work_locked(c);
}
static ssx3_native_graphics_outcome result(ssx3_native_graphics_code c){ssx3_native_graphics_outcome r={0};r.code=c;return r;}
static ssx3_native_graphics_outcome posix_error(int e){ssx3_native_graphics_outcome r=result(SSX3_NATIVE_GRAPHICS_NATIVE);r.native_error=e;return r;}
static ssx3_native_graphics_outcome host_closed(void){ssx3_native_graphics_outcome r=result(SSX3_NATIVE_GRAPHICS_HOST_CLOSED);r.native_error=ECANCELED;return r;}
static void video_gate_release(ssx3_startup_native_graphics *c)
{pthread_mutex_lock(&c->mutex);c->video_resize_gate=0;c->video_resize_wanted=0;c->source_requested=0;c->source_command=0;c->source_command_done=0;c->source_phase=0;c->source_error=0;c->video_wait_started=c->video_wait_last=0;pthread_cond_broadcast(&c->condition);pthread_mutex_unlock(&c->mutex);}
static const char *video_wait_phase(unsigned phase)
{
 switch(phase){
 case 0:return "window";case 1:return "source_park";case 2:return "allocate";
 case 3:return "detach";case 4:return "select";case 5:return "attach";
 case 6:return "retire_old";case 7:return "source_done";
 case 8:return "recover_detach";case 9:return "recover_select";case 10:return "recover_attach";
 case 11:return "display_quiesce";case 12:return "filter_dispose";
 default:return "unknown";
 }
}
static int video_apply_wait(ssx3_startup_native_graphics *c,int error)
{
 if(error!=EAGAIN&&error!=EBUSY)return error;
 uint64_t now=SDL_GetTicks64();
 if(pthread_mutex_lock(&c->mutex))return error;
 if(!c->video_resize_wanted){pthread_mutex_unlock(&c->mutex);return error;}
 if(!c->video_wait_started)c->video_wait_started=now;
 if(now-c->video_wait_started<1000u||now-c->video_wait_last<2000u){pthread_mutex_unlock(&c->mutex);return error;}
 c->video_wait_last=now;
 uint64_t elapsed=now-c->video_wait_started;
 unsigned phase=c->source_phase,gate=c->video_resize_gate,requested=c->source_requested;
 unsigned command=c->source_command,done=c->source_command_done,query=c->display_query.pending;
 unsigned draw=c->display_query.draw_kind,gamma=c->display_query.gamma_kind,present=c->present.active,loading=c->loading!=NULL;
 unsigned parked=atomic_load_explicit(&c->source_parked,memory_order_acquire),dispatch=atomic_load_explicit(&c->source_dispatch,memory_order_acquire);
 unsigned width=c->video_request.render_width,height=c->video_request.render_height,aa=(unsigned)c->video_request.quality.antialiasing;
 unsigned actual_width=c->options.native.service.factory.surface_width,actual_height=c->options.native.service.factory.surface_height,scale=c->source_scale,samples=c->source_samples;
 pthread_mutex_unlock(&c->mutex);
 fprintf(stderr,"VIDEO_APPLY_WAIT phase=%s source_phase=%u elapsed_ms=%llu error=%d gate=%u requested=%u parked=%u command=%u/%u dispatch=%u query=%u draw=%u gamma=%u present=%u loading=%u requested_render=%ux%u aa=%u actual_source=%ux%u scale=%u samples=%u\n",
  video_wait_phase(phase),phase,(unsigned long long)elapsed,error,gate,requested,parked,command,done,dispatch,query,draw,gamma,present,loading,width,height,aa,actual_width,actual_height,scale,samples);
 return error;
}
static void video_gate_unreserve(ssx3_startup_native_graphics *c)
{pthread_mutex_lock(&c->mutex);c->video_resize_gate=0;pthread_cond_broadcast(&c->condition);pthread_mutex_unlock(&c->mutex);}
static int video_query_cleanup(const ssx3_startup_native_graphics *c)
{
 return c->display_query.input_lifecycle>=2||c->display_query.draw_kind==2||c->display_query.draw_kind==3||
  c->display_query.gamma_kind==2||
  ssx3_native_image_call_is_cleanup(c->display_query.native_image)||
  (c->display_query.texture_kind&&(c->display_query.texture.action==SSX3_TEXTURE_DISCARD||c->display_query.texture.action==SSX3_TEXTURE_UNBIND));
}
static void video_terminal_handoff(ssx3_startup_native_graphics *c)
{
 int cancelled=c->window?ssx3_host_native_gpu_window_source_cancel(c->window):0;
 if(cancelled){if(!c->source_error)c->source_error=cancelled;return;}
 pthread_mutex_lock(&c->mutex);c->video_resize_gate=0;c->video_resize_wanted=0;c->video_terminal=1;c->host_closed=1;
 if(c->display_query.pending&&!c->display_query.done&&!video_query_cleanup(c)){
  if(c->display_query.native_image){c->display_query.native_image->status=SSX3_VK_NOT_READY;
   c->display_query.native_image->native_error.status=SSX3_VK_NOT_READY;}
  c->display_query.outcome=host_closed();c->display_query.draw_pending=0;c->display_query.done=1;
 }
 pthread_cond_broadcast(&c->condition);pthread_mutex_unlock(&c->mutex);
}
static void observe_host_close(ssx3_startup_native_graphics *c){
 pthread_mutex_lock(&c->mutex);if(!c->host_closed){c->host_closed=1;pthread_cond_broadcast(&c->condition);}pthread_mutex_unlock(&c->mutex);
}
static int valid(const ssx3_startup_native_graphics *c){return c&&c->owner&&*c->owner==c;}
static int main_owner(const ssx3_startup_native_graphics *c){return valid(c)&&ssx3_host_is_main_thread()&&pthread_equal(c->creator,pthread_self());}
static ssx3_native_graphics_outcome input_lifecycle_request(ssx3_startup_native_graphics *c,unsigned operation,struct ssx3_native_process_input **owner,uint32_t focus,uint32_t refresh,uint32_t duration,struct ssx3_native_process_input_outcome *out)
{
 if(!valid(c)||!owner||!out||(operation==1&&(!*owner||focus>1||!refresh||duration<=refresh))||(operation!=1&&!*owner))return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 if(main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 memset(out,0,sizeof *out);pthread_mutex_lock(&c->mutex);
 if(c->display_query.pending||((c->closing||c->cleanup_only)&&operation==1)||!c->window){pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_BUSY);}
 memset(&c->display_query,0,sizeof c->display_query);c->display_query.input_lifecycle=operation;c->display_query.input_owner=owner;c->display_query.input_outcome=out;
 c->display_query.input_focus=focus;c->display_query.input_refresh=refresh;c->display_query.input_duration=duration;request_enqueued_locked(c);pthread_cond_broadcast(&c->condition);
 int wait_error=0;while(!c->display_query.done){int e=pthread_cond_wait(&c->condition,&c->mutex);if(e){if(!wait_error)wait_error=e;pthread_mutex_unlock(&c->mutex);sched_yield();pthread_mutex_lock(&c->mutex);}}
 ssx3_native_graphics_outcome r=c->display_query.outcome;memset(&c->display_query,0,sizeof c->display_query);pthread_mutex_unlock(&c->mutex);
 return wait_error?posix_error(wait_error):r;
}
ssx3_native_graphics_outcome ssx3_native_process_input_source_open(ssx3_startup_native_graphics *c,struct ssx3_native_process_input **owner,uint32_t focus,uint32_t refresh,uint32_t duration,struct ssx3_native_process_input_outcome *out)
{return input_lifecycle_request(c,1,owner,focus,refresh,duration,out);}
ssx3_native_graphics_outcome ssx3_native_process_input_source_close(ssx3_startup_native_graphics *c,struct ssx3_native_process_input **owner,struct ssx3_native_process_input_outcome *out)
{return input_lifecycle_request(c,2,owner,0,0,0,out);}
ssx3_native_graphics_outcome ssx3_native_process_input_source_detach(ssx3_startup_native_graphics *c,struct ssx3_native_process_input **owner,struct ssx3_native_process_input_outcome *out)
{return input_lifecycle_request(c,3,owner,0,0,0,out);}
static struct ssx3_native_gpu_window_outcome input_core_error(ssx3_startup_native_graphics *c){
 struct ssx3_native_gpu_window_outcome r={0};r.code=main_owner(c)?SSX3_NATIVE_GPU_WINDOW_STATE:SSX3_NATIVE_GPU_WINDOW_THREAD;return r;
}
struct ssx3_host_menu_input *ssx3_startup_native_graphics_menu_input(ssx3_startup_native_graphics *c)
{return valid(c)?c->menu_input:NULL;}
int ssx3_startup_native_graphics_input_attached(ssx3_startup_native_graphics *c){return main_owner(c)&&c->window&&ssx3_host_native_gpu_window_input_attached(c->window);}
struct ssx3_native_gpu_window_outcome ssx3_startup_native_graphics_input_open(ssx3_startup_native_graphics *c,ssx3_host_input *host,ssx3_host_input_sdl *sdl,uint32_t refresh,uint32_t duration){
 if(!main_owner(c)||!c->window||c->cleanup_only)return input_core_error(c);
 struct ssx3_native_input_signal signal={input_queued,c};
 return ssx3_host_native_gpu_window_input_open(c->window,host,sdl,c->menu_input,signal,refresh,duration);
}
struct ssx3_native_gpu_window_outcome ssx3_startup_native_graphics_input_dispatch(ssx3_startup_native_graphics *c){
 if(!main_owner(c)||!c->window)return input_core_error(c);return ssx3_host_native_gpu_window_input_dispatch(c->window);
}
struct ssx3_native_gpu_window_outcome ssx3_startup_native_graphics_input_close(ssx3_startup_native_graphics *c){
 if(!main_owner(c)||!c->window)return input_core_error(c);return ssx3_host_native_gpu_window_input_close(c->window);
}
struct ssx3_native_gpu_window_outcome ssx3_startup_native_graphics_input_controller(ssx3_startup_native_graphics *c,unsigned index,struct ssx3_native_controller **out){
 if(!main_owner(c)||!c->window||c->cleanup_only)return input_core_error(c);return ssx3_host_native_gpu_window_input_controller(c->window,index,out);
}
struct ssx3_native_gpu_window_outcome ssx3_startup_native_graphics_input_port_snapshot(ssx3_startup_native_graphics *c,unsigned port,ssx3_host_input_selection *selection,uint64_t *token){
 if(!main_owner(c)||!c->window||c->cleanup_only)return input_core_error(c);return ssx3_host_native_gpu_window_input_port_snapshot(c->window,port,selection,token);
}
struct ssx3_native_gpu_window_outcome ssx3_startup_native_graphics_input_roster(ssx3_startup_native_graphics *c,ssx3_host_input_sdl_device_info *items,uint32_t capacity,uint32_t *count){
 if(!main_owner(c)||!c->window||c->cleanup_only)return input_core_error(c);return ssx3_host_native_gpu_window_input_roster(c->window,items,capacity,count);
}
struct ssx3_native_gpu_window_outcome ssx3_startup_native_graphics_input_bind(ssx3_startup_native_graphics *c,unsigned index,const ssx3_host_input_selection *selection,const ssx3_host_input_map_config *config,const struct ssx3_native_control_binding *bindings,size_t count,int shared,int clamp){
 if(!main_owner(c)||!c->window||c->cleanup_only)return input_core_error(c);return ssx3_host_native_gpu_window_input_bind(c->window,index,selection,config,bindings,count,shared,clamp);
}
struct ssx3_native_gpu_window_outcome ssx3_startup_native_graphics_input_unbind(ssx3_startup_native_graphics *c,unsigned index){
 if(!main_owner(c)||!c->window||c->cleanup_only)return input_core_error(c);return ssx3_host_native_gpu_window_input_unbind(c->window,index);
}
static int producer_owner(const ssx3_startup_native_graphics_producer *p){return p&&p->owner&&*p->owner==p&&!p->closed&&valid(p->core)&&p->birth&&p->birth==thread_birth&&pthread_equal(p->thread,pthread_self());}
int ssx3_startup_native_graphics_surface_extent(ssx3_startup_native_graphics_producer *p,uint32_t *width,uint32_t *height)
{
 if(!producer_owner(p)||!width||!height)return 0;
 const struct ssx3_host_graphics_options *o=&p->core->options.native.service.factory;
 *width=o->surface_width?o->surface_width:640;*height=o->surface_height?o->surface_height:480;return 1;
}
static int ticket_same(const ssx3_graphics_job_ticket *a,const ssx3_graphics_job_ticket *b){return a->queue_generation==b->queue_generation&&a->producer_generation==b->producer_generation&&a->job_generation==b->job_generation&&a->slot==b->slot&&a->reserved==b->reserved;}
static void remember(ssx3_startup_native_graphics *c,ssx3_native_graphics_outcome r){
 if(!r.code||r.code==SSX3_NATIVE_GRAPHICS_BUSY||r.code==SSX3_NATIVE_GRAPHICS_TIMEOUT||r.code==SSX3_NATIVE_GRAPHICS_ARGUMENT||r.code==SSX3_NATIVE_GRAPHICS_STATE||r.code==SSX3_NATIVE_GRAPHICS_HOST_CLOSED)return;
 pthread_mutex_lock(&c->mutex);if(!c->first.code)c->first=r;pthread_mutex_unlock(&c->mutex);
}
static ssx3_native_graphics_outcome queue_result(ssx3_startup_native_graphics *c,ssx3_graphics_jobs_outcome q){
 ssx3_native_graphics_outcome r=result(q.code==SSX3_GRAPHICS_JOBS_TIMEOUT?SSX3_NATIVE_GRAPHICS_TIMEOUT:(q.code==SSX3_GRAPHICS_JOBS_BUSY||q.code==SSX3_GRAPHICS_JOBS_FULL)?SSX3_NATIVE_GRAPHICS_BUSY:SSX3_NATIVE_GRAPHICS_QUEUE);r.queue=q;remember(c,r);return r;
}
static ssx3_native_graphics_outcome window_result(ssx3_startup_native_graphics *c,struct ssx3_native_gpu_window_outcome w){
 if(w.code==SSX3_NATIVE_GPU_WINDOW_SERVICE&&w.service.queue.code==SSX3_GRAPHICS_JOBS_TIMEOUT){ssx3_native_graphics_outcome r=result(SSX3_NATIVE_GRAPHICS_TIMEOUT);r.window=w;r.queue=w.service.queue;return r;}
 ssx3_native_graphics_outcome r=result(w.code==SSX3_NATIVE_GPU_WINDOW_BUSY?SSX3_NATIVE_GRAPHICS_BUSY:SSX3_NATIVE_GRAPHICS_WINDOW);r.window=w;
 if(w.code==SSX3_NATIVE_GPU_WINDOW_WINDOW&&c->window)(void)ssx3_host_native_gpu_window_last_window_error(c->window,&r.window_cause);
 remember(c,r);return r;
}
static ssx3_native_graphics_outcome graphics_create(ssx3_startup_native_graphics **out,const ssx3_native_graphics_options *o,int runtime_mode){
 if(!out||*out||!o||o->version!=1||(o->wait_ms>60000&&o->wait_ms!=UINT32_MAX))return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 if(!ssx3_host_is_main_thread())return result(SSX3_NATIVE_GRAPHICS_THREAD);
 ssx3_startup_native_graphics *c=calloc(1,sizeof *c);if(!c)return posix_error(errno);
 for(unsigned n=0;n<16;n++)atomic_init(&c->loans[n].live,0);
 c->owner=out;c->creator=pthread_self();c->runtime_mode=runtime_mode;c->options=*o;c->source_scale=c->source_samples=1;atomic_init(&c->viewport_epoch,0);atomic_init(&c->source_parked,0);atomic_init(&c->source_dispatch,0);atomic_init(&c->texture_quality,0);
 atomic_init(&c->frame_limit,o->native.window.pacing.mode==SSX3_FRAME_CLOCK_RATE&&o->native.window.pacing.rate_denominator==1?o->native.window.pacing.rate_numerator:60);
 c->generation=identity(&next_generation);c->next_operation=1;
 if(!c->generation){free(c);return result(SSX3_NATIVE_GRAPHICS_RESOURCES);}
 int e=pthread_mutex_init(&c->mutex,NULL);if(e){free(c);return posix_error(e);}c->mutex_live=1;*out=c;
 e=pthread_condattr_init(&c->attributes);if(!e){c->attributes_live=1;e=ssx3_host_condition_clock(&c->attributes);}
 if(!e){e=pthread_cond_init(&c->condition,&c->attributes);if(!e)c->condition_live=1;}
 if(!e){e=pthread_condattr_destroy(&c->attributes);if(!e)c->attributes_live=0;}
 if(e){c->cleanup_only=1;ssx3_native_graphics_outcome r=posix_error(e);c->first=r;
  ssx3_native_graphics_outcome cleanup=ssx3_startup_native_graphics_destroy(out);if(cleanup.code)r.cleanup_error=cleanup.native_error;return r;}
 e=ssx3_host_menu_input_create(&c->menu_input);
 if(e){c->cleanup_only=1;ssx3_native_graphics_outcome r=posix_error(e);c->first=r;
  ssx3_native_graphics_outcome cleanup=ssx3_startup_native_graphics_destroy(out);if(cleanup.code)r.cleanup_error=cleanup.native_error;return r;}
 struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_create(&c->window,&o->native);
 if(w.code){c->cleanup_only=1;ssx3_native_graphics_outcome r=window_result(c,w);
  if(!c->window){ssx3_native_graphics_outcome cleanup=ssx3_startup_native_graphics_destroy(out);if(cleanup.code)r.cleanup_error=cleanup.native_error;}return r;}

 return result(SSX3_NATIVE_GRAPHICS_OK);
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_create(ssx3_startup_native_graphics **out,const ssx3_native_graphics_options *o){
 return graphics_create(out,o,0);
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_create_runtime(ssx3_startup_native_graphics **out,const ssx3_native_graphics_options *o){
 return graphics_create(out,o,1);
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_producer_open(ssx3_startup_native_graphics *c,ssx3_startup_native_graphics_producer **out){
 if(!valid(c)||!out||*out)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 if(ssx3_host_is_main_thread())return result(SSX3_NATIVE_GRAPHICS_THREAD);
 pthread_mutex_lock(&c->mutex);if(c->producer||c->opening||c->closing||c->cleanup_only){pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_BUSY);}if(c->host_closed){pthread_mutex_unlock(&c->mutex);return host_closed();}c->opening=1;pthread_mutex_unlock(&c->mutex);
 if(!thread_birth)thread_birth=identity(&next_birth);
 if(!thread_birth){pthread_mutex_lock(&c->mutex);c->opening=0;pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_RESOURCES);}
 ssx3_startup_native_graphics_producer *p=calloc(1,sizeof *p);
 if(!p){int cause=errno;pthread_mutex_lock(&c->mutex);c->opening=0;pthread_mutex_unlock(&c->mutex);ssx3_native_graphics_outcome r=posix_error(cause);remember(c,r);return r;}
 ssx3_graphics_jobs_outcome q=ssx3_host_native_gpu_window_producer_open(c->window,&p->endpoint);
 if(q.code){free(p);pthread_mutex_lock(&c->mutex);c->opening=0;pthread_mutex_unlock(&c->mutex);return queue_result(c,q);}
 p->owner=out;p->core=c;p->thread=pthread_self();p->birth=thread_birth;*out=p;
 pthread_mutex_lock(&c->mutex);c->producer=p;c->opening=0;pthread_cond_broadcast(&c->condition);pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_OK);
}
static ssx3_native_graphics_outcome begin(ssx3_startup_native_graphics_producer *p,ssx3_native_graphics_operation k){
 if(!producer_owner(p))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 ssx3_startup_native_graphics *c=p->core;pthread_mutex_lock(&c->mutex);
 if((p->op.active||p->draw_active)||(p->fault&&!(c->runtime_mode&&(k==SSX3_NATIVE_GRAPHICS_DESTROY||k==SSX3_NATIVE_GRAPHICS_RESOURCE_RETIRE||(k==SSX3_NATIVE_GRAPHICS_RESOURCE_CREATE&&p->factory&&!p->resource))))||c->closing||c->cleanup_only||c->next_operation==UINT64_MAX){pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_STATE);}
 if(c->host_closed&&k!=SSX3_NATIVE_GRAPHICS_DESTROY&&k!=SSX3_NATIVE_GRAPHICS_RESOURCE_RETIRE&&!(k==SSX3_NATIVE_GRAPHICS_RESOURCE_CREATE&&p->fault&&p->factory&&!p->resource)){pthread_mutex_unlock(&c->mutex);return host_closed();}
 pthread_mutex_unlock(&c->mutex);
 if(p->frame_owner){ssx3_native_graphics_outcome flush=p->frame_flush(p->frame_owner,k==SSX3_NATIVE_GRAPHICS_DESTROY||k==SSX3_NATIVE_GRAPHICS_RESOURCE_RETIRE||(k==SSX3_NATIVE_GRAPHICS_RESOURCE_CREATE&&p->fault&&p->factory&&!p->resource));if(flush.code)return flush;}
 pthread_mutex_lock(&c->mutex);
 if((p->op.active||p->draw_active)||(p->fault&&!(c->runtime_mode&&(k==SSX3_NATIVE_GRAPHICS_DESTROY||k==SSX3_NATIVE_GRAPHICS_RESOURCE_RETIRE||(k==SSX3_NATIVE_GRAPHICS_RESOURCE_CREATE&&p->factory&&!p->resource))))||c->closing||c->cleanup_only||c->next_operation==UINT64_MAX){pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_STATE);}
 if(c->host_closed&&k!=SSX3_NATIVE_GRAPHICS_DESTROY&&k!=SSX3_NATIVE_GRAPHICS_RESOURCE_RETIRE&&!(k==SSX3_NATIVE_GRAPHICS_RESOURCE_CREATE&&p->fault&&p->factory&&!p->resource)){pthread_mutex_unlock(&c->mutex);return host_closed();}
 memset(&p->op,0,sizeof p->op);p->op.active=1;p->op.kind=k;
 p->op.receipt=(ssx3_native_graphics_receipt){.core_generation=c->generation,.operation_generation=c->next_operation++,
  .factory_generation=p->factory,.resource_generation=p->resource,.operation=k,.source_phase=c->runtime_mode?0:p->phase+1u,.color_index=p->color};
 pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_OK);
}
static void request_for(ssx3_startup_native_graphics_producer *p){struct operation *o=&p->op;
 memset(&o->request,0,sizeof o->request);o->request.schema=1;o->request.correlation=o->receipt.operation_generation;
 o->request.parent_generation=p->factory;o->request.resource_generation=p->resource;
 if(o->kind==SSX3_NATIVE_GRAPHICS_CREATE){
  if(!o->index){o->request.operation=SSX3_GRAPHICS_SERVICE_CREATE_FACTORY;o->request.parent_generation=0;o->request.resource_generation=0;}
  else{const struct ssx3_host_graphics_configuration *r=&o->create;o->request.operation=SSX3_GRAPHICS_SERVICE_CREATE_RESOURCE;
   uint32_t a[5]={r->width,r->height,(uint32_t)r->color_format,(uint32_t)r->depth_format,(uint32_t)r->samples};memcpy(o->request.arguments,a,sizeof a);}
 }else if(o->kind==SSX3_NATIVE_GRAPHICS_RESOURCE_RETIRE){
  o->request.operation=SSX3_GRAPHICS_SERVICE_DESTROY_RESOURCE;
 }else if(o->kind==SSX3_NATIVE_GRAPHICS_RESOURCE_CREATE){
  const struct ssx3_host_graphics_configuration *r=&o->create;o->request.operation=SSX3_GRAPHICS_SERVICE_CREATE_RESOURCE;
  uint32_t a[5]={r->width,r->height,(uint32_t)r->color_format,(uint32_t)r->depth_format,(uint32_t)r->samples};memcpy(o->request.arguments,a,sizeof a);
 }else if(o->kind==SSX3_NATIVE_GRAPHICS_RESET_RUNTIME){
  if(!o->index)o->request.operation=SSX3_GRAPHICS_SERVICE_DESTROY_RESOURCE;
  else{const struct ssx3_host_graphics_configuration *r=&o->create;
   o->request.operation=SSX3_GRAPHICS_SERVICE_CREATE_RESOURCE;
   uint32_t a[5]={r->width,r->height,(uint32_t)r->color_format,(uint32_t)r->depth_format,(uint32_t)r->samples};memcpy(o->request.arguments,a,sizeof a);}
 }else if(o->kind==SSX3_NATIVE_GRAPHICS_DESTROY){
  o->request.operation=o->index?SSX3_GRAPHICS_SERVICE_DESTROY_FACTORY:SSX3_GRAPHICS_SERVICE_DESTROY_RESOURCE;
  if(o->index)o->request.resource_generation=0;
 }else{
  o->request.operation=o->kind==SSX3_NATIVE_GRAPHICS_CLEAR?
    (p->core->runtime_mode&&!(o->clear.aspects&SSX3_CLEAR_COLOR)?SSX3_GRAPHICS_SERVICE_CLEAR_DEPTH:SSX3_GRAPHICS_SERVICE_CLEAR):(p->core->runtime_mode?SSX3_GRAPHICS_SERVICE_PRESENT_IMAGE:SSX3_GRAPHICS_SERVICE_READBACK);
  o->request.arguments[0]=p->color;
  if(p->core->runtime_mode && o->kind==SSX3_NATIVE_GRAPHICS_CLEAR&&(o->clear.aspects&SSX3_CLEAR_COLOR)){
   o->request.arguments[1]=(uint32_t)o->clear.rgba[0]|((uint32_t)o->clear.rgba[1]<<8)|((uint32_t)o->clear.rgba[2]<<16)|((uint32_t)o->clear.rgba[3]<<24);
   o->request.arguments[2]=o->clear.stencil;
  }
 }
}
static ssx3_native_graphics_outcome wait_present(ssx3_startup_native_graphics_producer *p){
 ssx3_startup_native_graphics *c=p->core;struct timespec deadline={0};
 if(c->options.wait_ms!=UINT32_MAX&&c->options.wait_ms){int clock_error=ssx3_host_monotonic(&deadline);if(clock_error)return posix_error(clock_error);
  deadline.tv_sec+=c->options.wait_ms/1000;deadline.tv_nsec+=(long)(c->options.wait_ms%1000)*1000000;
  if(deadline.tv_nsec>=1000000000){deadline.tv_nsec-=1000000000;deadline.tv_sec++;}}
 pthread_mutex_lock(&c->mutex);
 while(!c->present.active||!ticket_same(&c->present.ticket,&p->op.ticket)||(!c->present.done&&!c->present.aborted)){
  if(!c->options.wait_ms){pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_TIMEOUT);}
  int e=c->options.wait_ms==UINT32_MAX?pthread_cond_wait(&c->condition,&c->mutex):ssx3_host_condition_wait_until(&c->condition,&c->mutex,&deadline);
  if(e){pthread_mutex_unlock(&c->mutex);return e==ETIMEDOUT?result(SSX3_NATIVE_GRAPHICS_TIMEOUT):posix_error(e);}
 }
 unsigned aborted=c->present.aborted;if(!aborted){p->op.receipt.present=c->present.completed;p->op.receipt.present_acknowledged=1;p->pacing=c->present.completed.pacing;}
 pthread_mutex_unlock(&c->mutex);if(aborted){p->op.failed=aborted==2?3:2;return aborted==2?host_closed():result(SSX3_NATIVE_GRAPHICS_STATE);}return result(SSX3_NATIVE_GRAPHICS_OK);
}
int ssx3_startup_native_graphics_pacing(const ssx3_startup_native_graphics_producer *p,ssx3_frame_clock_frame *out)
{
 if(!out||!producer_owner(p)||!p->pacing.deadline_valid)return 0;
 *out=p->pacing;return 1;
}
int ssx3_startup_native_graphics_operation_pending(ssx3_startup_native_graphics_producer *p){
 if(!producer_owner(p))return -1;ssx3_startup_native_graphics *c=p->core;
 pthread_mutex_lock(&c->mutex);int active=(int)(p->op.active||p->draw_active);pthread_mutex_unlock(&c->mutex);return active;
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_resume(ssx3_startup_native_graphics_producer *p,ssx3_native_graphics_receipt *out){
 if(!producer_owner(p))return result(SSX3_NATIVE_GRAPHICS_THREAD);if(!out)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 if(p->draw_active&&p->draw_phase!=1)return result(SSX3_NATIVE_GRAPHICS_UNSUPPORTED);
 if(p->draw_active)return ssx3_startup_native_graphics_draw_runtime(p,p->draw_factory,p->draw_resource,p->draw_color,p->draw_stage,NULL,1);
 if(!p->op.active)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 ssx3_startup_native_graphics *c=p->core;struct operation *o=&p->op;ssx3_native_graphics_outcome r=result(SSX3_NATIVE_GRAPHICS_OK);
 for(;;){
  if(!o->submitted){pthread_mutex_lock(&c->mutex);int wait_error=0;
   while(c->video_resize_gate&&!c->video_terminal&&!c->closing&&!wait_error)wait_error=pthread_cond_wait(&c->condition,&c->mutex);
   int terminal=c->video_terminal||c->closing;
   int cleanup=o->kind==SSX3_NATIVE_GRAPHICS_DESTROY||o->kind==SSX3_NATIVE_GRAPHICS_RESOURCE_RETIRE||
    (o->kind==SSX3_NATIVE_GRAPHICS_RESOURCE_CREATE&&p->fault&&p->factory&&!p->resource);
   if(terminal&&!cleanup)o->active=0;pthread_mutex_unlock(&c->mutex);
   if(wait_error){r=posix_error(wait_error);break;}if(terminal&&!cleanup){r=host_closed();break;}}
  if(!o->submitted){request_for(p);memset(&o->ticket,0,sizeof o->ticket);ssx3_graphics_jobs_outcome q=ssx3_host_graphics_jobs_submit(p->endpoint,&o->request,&o->ticket);
   if(o->ticket.job_generation)queued_work(c);
   if(q.code){
    if(o->ticket.job_generation)o->submitted=1;
    else if(q.code==SSX3_GRAPHICS_JOBS_FULL){
     q=ssx3_host_graphics_jobs_wait_capacity(p->endpoint,c->options.wait_ms);
     if(!q.code)continue;
     if(q.code!=SSX3_GRAPHICS_JOBS_TIMEOUT){
      pthread_mutex_lock(&c->mutex);o->active=0;pthread_mutex_unlock(&c->mutex);
     }
    }else if(q.code!=SSX3_GRAPHICS_JOBS_BUSY){
     pthread_mutex_lock(&c->mutex);o->active=0;pthread_mutex_unlock(&c->mutex);
    }
    r=queue_result(c,q);break;
   }o->submitted=1;}
  if(!o->acquired){ssx3_graphics_jobs_outcome q=ssx3_host_graphics_jobs_wait(p->endpoint,&o->ticket,SSX3_GRAPHICS_WAIT_RESULT,c->options.wait_ms);
   if(q.code){r=queue_result(c,q);break;}q=ssx3_host_graphics_jobs_result_acquire(p->endpoint,&o->ticket,&o->view);if(q.code){r=queue_result(c,q);break;}
   o->acquired=1;unsigned slot=o->receipt.job_count++;o->receipt.tickets[slot]=o->ticket;o->receipt.results[slot]=o->view.result;
   if(o->view.result.code)o->failed=1;
  }
  if(o->kind==SSX3_NATIVE_GRAPHICS_PRESENT&&!o->view.result.code&&!o->receipt.present_acknowledged&&!o->failed){r=wait_present(p);if(r.code&&!o->failed)break;}
  if(!o->released){ssx3_graphics_jobs_outcome q=ssx3_host_native_gpu_window_result_release(c->window,&o->view);if(q.code){if(q.consumed)o->released=1;r=queue_result(c,q);break;}o->released=1;}
  if(!o->acked){ssx3_graphics_jobs_outcome q=ssx3_host_graphics_jobs_wait(p->endpoint,&o->ticket,SSX3_GRAPHICS_WAIT_ACKABLE,c->options.wait_ms);
   if(q.code){r=queue_result(c,q);break;}q=ssx3_host_graphics_jobs_ack(p->endpoint,&o->ticket);
   if(!q.code||q.consumed){o->acked=1;queued_work(c);}
   if(q.code){r=queue_result(c,q);break;}}
  if(o->failed){
   /* A BUSY resource-destroy result is emitted before a lower effect; prior
      acknowledged jobs may still hold the real resource until MAIN retires
      them. Keep the owner live and let the caller retry after pumping. */
   int busy=c->runtime_mode&&(o->kind==SSX3_NATIVE_GRAPHICS_DESTROY||o->kind==SSX3_NATIVE_GRAPHICS_RESET_RUNTIME||o->kind==SSX3_NATIVE_GRAPHICS_RESOURCE_RETIRE)&&
    !o->index&&o->receipt.results[o->receipt.job_count-1].code==SSX3_GRAPHICS_SERVICE_BUSY;
   r=result(busy?SSX3_NATIVE_GRAPHICS_BUSY:(o->failed==3?SSX3_NATIVE_GRAPHICS_HOST_CLOSED:(o->failed==2?SSX3_NATIVE_GRAPHICS_STATE:SSX3_NATIVE_GRAPHICS_NATIVE)));
   if(o->failed==3)r.native_error=ECANCELED;
   r.native_result=o->receipt.results[o->receipt.job_count-1];
   if(c->runtime_mode&&(o->kind==SSX3_NATIVE_GRAPHICS_CREATE||o->kind==SSX3_NATIVE_GRAPHICS_DESTROY||o->kind==SSX3_NATIVE_GRAPHICS_RESET_RUNTIME||o->kind==SSX3_NATIVE_GRAPHICS_RESOURCE_RETIRE||o->kind==SSX3_NATIVE_GRAPHICS_RESOURCE_CREATE)){
    p->resource=r.native_result.resource_generation;
    p->factory=(uint64_t)r.native_result.values[7]|((uint64_t)r.native_result.values[8]<<32);
   }
   if(!busy)p->fault=1;
   pthread_mutex_lock(&c->mutex);o->active=0;if(o->kind==SSX3_NATIVE_GRAPHICS_PRESENT)c->present.active=0;pthread_mutex_unlock(&c->mutex);remember(c,r);break;}
  if(o->kind==SSX3_NATIVE_GRAPHICS_CREATE){const ssx3_graphics_job_result *j=&o->receipt.results[o->receipt.job_count-1];
   p->factory=(uint64_t)j->values[7]|(uint64_t)j->values[8]<<32;if(!p->factory){r=result(SSX3_NATIVE_GRAPHICS_NATIVE);p->fault=1;pthread_mutex_lock(&c->mutex);o->active=0;pthread_mutex_unlock(&c->mutex);remember(c,r);break;}
   if(!o->index){o->index=1;o->submitted=o->acquired=o->released=o->acked=0;memset(&o->view,0,sizeof o->view);continue;}
   p->resource=j->resource_generation;if(!p->resource){r=result(SSX3_NATIVE_GRAPHICS_NATIVE);p->fault=1;pthread_mutex_lock(&c->mutex);o->active=0;pthread_mutex_unlock(&c->mutex);remember(c,r);break;}
  }
  if(o->kind==SSX3_NATIVE_GRAPHICS_RESOURCE_RETIRE){p->resource=0;p->color=0;}
  if(o->kind==SSX3_NATIVE_GRAPHICS_RESOURCE_CREATE){
   p->resource=o->receipt.results[o->receipt.job_count-1].resource_generation;
   if(!p->resource){r=result(SSX3_NATIVE_GRAPHICS_NATIVE);p->fault=1;pthread_mutex_lock(&c->mutex);o->active=0;pthread_mutex_unlock(&c->mutex);remember(c,r);break;}
   p->fault=0;p->color=0;
  }
  if(o->kind==SSX3_NATIVE_GRAPHICS_RESET_RUNTIME){
   if(!o->index){p->resource=0;o->index=1;o->submitted=o->acquired=o->released=o->acked=0;memset(&o->view,0,sizeof o->view);continue;}
   p->resource=o->receipt.results[o->receipt.job_count-1].resource_generation;
   if(!p->resource){r=result(SSX3_NATIVE_GRAPHICS_NATIVE);p->fault=1;pthread_mutex_lock(&c->mutex);o->active=0;pthread_mutex_unlock(&c->mutex);remember(c,r);break;}
   p->color=0;
  }
  if(o->kind==SSX3_NATIVE_GRAPHICS_DESTROY){
   if(!o->index){p->resource=0;o->index=1;o->submitted=o->acquired=o->released=o->acked=0;memset(&o->view,0,sizeof o->view);continue;}
   p->factory=0;p->color=0;p->fault=0;
  }
  if(o->kind==SSX3_NATIVE_GRAPHICS_PRESENT)p->color^=1u;
  if(!c->runtime_mode)p->phase++;o->receipt.factory_generation=p->factory;o->receipt.resource_generation=p->resource;o->receipt.complete=1;
  pthread_mutex_lock(&c->mutex);o->active=0;if(o->kind==SSX3_NATIVE_GRAPHICS_PRESENT)c->present.active=0;
  int wait_error=0;if(o->kind==SSX3_NATIVE_GRAPHICS_PRESENT)while(c->video_resize_wanted&&!(c->source_requested&&!p->targets_action)&&!c->video_terminal&&!c->closing&&!wait_error){
   if(c->source_requested)atomic_store_explicit(&c->source_parked,1,memory_order_release);
   if(c->source_requested&&c->source_command&&!c->source_command_done&&p->targets_action){
    unsigned command=c->source_command;uint32_t width=c->source_command_width,height=c->source_command_height;
    atomic_store_explicit(&c->source_dispatch,1,memory_order_release);pthread_mutex_unlock(&c->mutex);
    int error=p->targets_action(p->targets_context,command,width,height);
    pthread_mutex_lock(&c->mutex);c->source_result=error;c->source_command_done=1;
    atomic_store_explicit(&c->source_dispatch,0,memory_order_release);pthread_cond_broadcast(&c->condition);
   }else wait_error=pthread_cond_wait(&c->condition,&c->mutex);
  }
  atomic_store_explicit(&c->source_parked,0,memory_order_release);
  unsigned terminal=c->video_terminal||c->closing;
  pthread_mutex_unlock(&c->mutex);r=wait_error?posix_error(wait_error):terminal?host_closed():result(SSX3_NATIVE_GRAPHICS_OK);break;
 }
 *out=o->receipt;return r;
}
int ssx3_startup_native_graphics_producer_resources(
 ssx3_startup_native_graphics_producer *p,uint64_t *factory,uint64_t *resource,uint32_t *color,uint32_t *digital){
 if(!producer_owner(p)||!factory||!resource||!color||!digital)return 0;
 ssx3_startup_native_graphics *c=p->core;
 if(pthread_mutex_lock(&c->mutex))return 0;
 *factory=p->factory;*resource=p->resource;*color=p->color;
 *digital=(!c->closing&&!c->cleanup_only&&c->window&&!p->op.active&&!p->draw_active&&!p->fault&&
  p->factory&&p->resource&&ssx3_host_native_gpu_window_native_current(c->window))?1u:0u;
 if(pthread_mutex_unlock(&c->mutex))abort();return 1;
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_producer_display_state(
 ssx3_startup_native_graphics_producer *p,struct ssx3_native_gpu_window_state *out){
 if(!producer_owner(p)||!out)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 ssx3_startup_native_graphics *c=p->core;int e=pthread_mutex_lock(&c->mutex);if(e)return posix_error(e);
 if(!c->runtime_mode||c->closing||c->stopping||c->cleanup_only||!c->window||
    (p->op.active||p->draw_active)||c->display_query.pending){pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_BUSY);}
 memset(&c->display_query,0,sizeof c->display_query);request_enqueued_locked(c);
 pthread_cond_broadcast(&c->condition);
 while(!c->display_query.done){e=pthread_cond_wait(&c->condition,&c->mutex);if(e){c->display_query.pending=0;pthread_mutex_unlock(&c->mutex);return posix_error(e);}}
 ssx3_native_graphics_outcome outcome=c->display_query.outcome;
 if(!outcome.code)*out=c->display_query.value;
 memset(&c->display_query,0,sizeof c->display_query);pthread_mutex_unlock(&c->mutex);
 return outcome;
}
/* Ask the actual MAIN-owned service whether an unfinished create still owns
 * a partial allocation. Queue ACK alone only schedules native cleanup. */
static ssx3_native_graphics_outcome runtime_resource_empty(ssx3_startup_native_graphics_producer *p){
 ssx3_startup_native_graphics *c=p->core;int e=pthread_mutex_lock(&c->mutex);if(e)return posix_error(e);
 if(c->closing||c->cleanup_only||!c->window||(p->op.active||p->draw_active)||c->display_query.pending){pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_BUSY);}
 memset(&c->display_query,0,sizeof c->display_query);request_enqueued_locked(c);pthread_cond_broadcast(&c->condition);
 while(!c->display_query.done){e=pthread_cond_wait(&c->condition,&c->mutex);if(e){c->display_query.pending=0;pthread_mutex_unlock(&c->mutex);return posix_error(e);}}
 ssx3_native_graphics_outcome r=c->display_query.outcome;
 if(!r.code){struct ssx3_graphics_service_state *st=&c->display_query.value.service;
  if(st->partial_resource||st->resource_generation)r=result(SSX3_NATIVE_GRAPHICS_BUSY);
  else if(st->factory_generation!=p->factory)r=result(SSX3_NATIVE_GRAPHICS_STATE);}
 memset(&c->display_query,0,sizeof c->display_query);pthread_mutex_unlock(&c->mutex);return r;
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_blank_runtime(ssx3_startup_native_graphics_producer *p,unsigned blank){
 if(!producer_owner(p))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 if(!p->core->runtime_mode||blank>1)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 ssx3_startup_native_graphics *c=p->core;int e=pthread_mutex_lock(&c->mutex);if(e)return posix_error(e);
 if(c->closing||c->stopping||c->cleanup_only||!c->window||(p->op.active||p->draw_active)||c->display_query.pending){pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_BUSY);}
 if(c->host_closed&&blank){pthread_mutex_unlock(&c->mutex);return host_closed();}
 memset(&c->display_query,0,sizeof c->display_query);request_enqueued_locked(c);c->display_query.visibility=blank?1:2;
 pthread_cond_broadcast(&c->condition);
 while(!c->display_query.done){e=pthread_cond_wait(&c->condition,&c->mutex);if(e)abort();}
 ssx3_native_graphics_outcome r=c->display_query.outcome;memset(&c->display_query,0,sizeof c->display_query);
 pthread_mutex_unlock(&c->mutex);return r;
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_texture(
 ssx3_startup_native_graphics_producer*p,uint64_t factory,const struct ssx3_texture_request*q){
 if(!producer_owner(p)||!q||!factory||factory!=p->factory||q->stage>=4||
    q->action<SSX3_TEXTURE_PREPARE||q->action>
#ifdef SSX3_TEXTURE_TEST
    SSX3_TEXTURE_READBACK
#else
    SSX3_TEXTURE_UNBIND
#endif
    ||
    (q->action==SSX3_TEXTURE_PREPARE&&(!q->rgba||!q->bytes)))return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 ssx3_startup_native_graphics*c=p->core;int flushed=0,e;
retry_frame_flush:
 e=pthread_mutex_lock(&c->mutex);if(e)return posix_error(e);
 int cleanup=q->action==SSX3_TEXTURE_DISCARD||q->action==SSX3_TEXTURE_UNBIND;
 if(!c->runtime_mode||!c->window||c->stopping||(p->op.active||p->draw_active)||c->display_query.pending||
    (!cleanup&&(c->closing||c->cleanup_only||p->fault||!p->resource))){
  pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_BUSY);
 }
 if(c->host_closed&&!cleanup){pthread_mutex_unlock(&c->mutex);return host_closed();}
 if(!flushed&&p->frame_owner){pthread_mutex_unlock(&c->mutex);ssx3_native_graphics_outcome flush=p->frame_flush(p->frame_owner,cleanup);if(flush.code)return flush;flushed=1;goto retry_frame_flush;}
 memset(&c->display_query,0,sizeof c->display_query);request_enqueued_locked(c);c->display_query.texture_kind=1;
 c->display_query.texture_factory=factory;c->display_query.texture=*q;pthread_cond_broadcast(&c->condition);
 while(!c->display_query.done){e=pthread_cond_wait(&c->condition,&c->mutex);if(e)abort();}
 ssx3_native_graphics_outcome r=c->display_query.outcome;
 memset(&c->display_query,0,sizeof c->display_query);pthread_mutex_unlock(&c->mutex);return r;
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_draw_runtime(
 ssx3_startup_native_graphics_producer*p,uint64_t factory,uint64_t resource,uint32_t color,uint32_t stage,
 const struct ssx3_vk_runtime_draw_request*request,int resume){
 if(!producer_owner(p))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 if((resume<0||resume>3)||(!resume&&!request)||color>1||stage>=4)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 ssx3_startup_native_graphics*c=p->core;int flushed=0,e;
retry_frame_flush:
 e=pthread_mutex_lock(&c->mutex);if(e)return posix_error(e);
 if(!c->runtime_mode||!c->window||p->op.active||c->display_query.pending||
    factory!=p->factory||resource!=p->resource||!factory||!resource||
    ((resume==1||resume==2)?!p->draw_active:(p->draw_active||c->closing||c->stopping||c->cleanup_only||p->fault))){
  pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_BUSY);
 }
 if((resume==1||resume==2)&&(factory!=p->draw_factory||resource!=p->draw_resource||color!=p->draw_color||stage!=p->draw_stage)){
  pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 }
 if(c->host_closed&&(resume==0||resume==3)){pthread_mutex_unlock(&c->mutex);return host_closed();}
 if(!flushed&&p->frame_owner){pthread_mutex_unlock(&c->mutex);ssx3_native_graphics_outcome flush=p->frame_flush(p->frame_owner,resume==1||resume==2);if(flush.code)return flush;flushed=1;goto retry_frame_flush;}
 p->draw_active=1;if(!resume||resume==3)p->draw_phase=1;p->draw_factory=factory;p->draw_resource=resource;p->draw_color=color;p->draw_stage=stage;
 memset(&c->display_query,0,sizeof c->display_query);request_enqueued_locked(c);c->display_query.draw_kind=resume==3?5u:(unsigned)resume+1u;
 c->display_query.draw_factory=factory;c->display_query.draw_resource=resource;
 c->display_query.draw_color=color;c->display_query.draw_stage=stage;c->display_query.draw_request=request;
 pthread_cond_broadcast(&c->condition);
 while(!c->display_query.done){e=pthread_cond_wait(&c->condition,&c->mutex);if(e)abort();}
 ssx3_native_graphics_outcome r=c->display_query.outcome;p->draw_active=c->display_query.draw_pending;
 if(resume==1&&!p->draw_active&&p->vector_failure_valid){if(!r.code)r=p->vector_failure;p->vector_failure_valid=0;}
 if(resume==2&&!p->draw_active)p->vector_failure_valid=0;
 memset(&c->display_query,0,sizeof c->display_query);pthread_mutex_unlock(&c->mutex);return r;
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_draw_vector(
 ssx3_startup_native_graphics_producer*p,uint64_t factory,uint64_t resource,uint32_t color,uint32_t stage,
 const struct ssx3_sdk_draw_packet*packets,unsigned count){
 if(!producer_owner(p))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 if(!packets||!count||count>SSX3_SDK_PACKET_LIMIT||color>1||stage>=4)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 ssx3_startup_native_graphics*c=p->core;int flushed=0,e;
retry_frame_flush:
 e=pthread_mutex_lock(&c->mutex);if(e)return posix_error(e);
 if(!c->runtime_mode||!c->window||p->op.active||c->display_query.pending||p->draw_active||
    c->closing||c->stopping||c->cleanup_only||p->fault||factory!=p->factory||resource!=p->resource||!factory||!resource){
  pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_BUSY);
 }
 if(c->host_closed){pthread_mutex_unlock(&c->mutex);return host_closed();}
 if(!flushed&&p->frame_owner){pthread_mutex_unlock(&c->mutex);ssx3_native_graphics_outcome flush=p->frame_flush(p->frame_owner,0);if(flush.code)return flush;flushed=1;goto retry_frame_flush;}
 p->draw_active=1;p->draw_phase=1;p->draw_factory=factory;p->draw_resource=resource;p->draw_color=color;p->draw_stage=stage;
 memset(&c->display_query,0,sizeof c->display_query);request_enqueued_locked(c);c->display_query.draw_kind=6;
 c->display_query.draw_factory=factory;c->display_query.draw_resource=resource;c->display_query.draw_color=color;c->display_query.draw_stage=stage;
 c->display_query.draw_packets=packets;c->display_query.draw_packet_count=count;
 pthread_cond_broadcast(&c->condition);
 while(!c->display_query.done){e=pthread_cond_wait(&c->condition,&c->mutex);if(e)abort();}
 ssx3_native_graphics_outcome r=c->display_query.outcome;p->draw_active=c->display_query.draw_pending;
 if(c->display_query.vector_failure_valid&&p->draw_active){p->vector_failure=c->display_query.vector_failure;p->vector_failure_valid=1;}
 memset(&c->display_query,0,sizeof c->display_query);pthread_mutex_unlock(&c->mutex);return r;
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_draw_readback(
 ssx3_startup_native_graphics_producer*p,uint64_t factory,uint64_t resource,uint32_t color,void*rgba,void*depth,size_t bytes){
 if(!producer_owner(p))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 if(!rgba||!depth||!bytes||color>1)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 ssx3_startup_native_graphics*c=p->core;int flushed=0,e;
retry_frame_flush:
 e=pthread_mutex_lock(&c->mutex);if(e)return posix_error(e);
 if(!c->runtime_mode||!c->window||p->op.active||p->draw_active||c->display_query.pending||c->closing||c->stopping||c->cleanup_only||p->fault||
    factory!=p->factory||resource!=p->resource||!factory||!resource){
  pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_BUSY);
 }
 if(c->host_closed){pthread_mutex_unlock(&c->mutex);return host_closed();}
 if(!flushed&&p->frame_owner){pthread_mutex_unlock(&c->mutex);ssx3_native_graphics_outcome flush=p->frame_flush(p->frame_owner,0);if(flush.code)return flush;flushed=1;goto retry_frame_flush;}
 p->draw_active=1;p->draw_phase=2;p->draw_factory=factory;p->draw_resource=resource;p->draw_color=color;p->draw_stage=0;
 memset(&c->display_query,0,sizeof c->display_query);request_enqueued_locked(c);c->display_query.draw_kind=4;
 c->display_query.draw_factory=factory;c->display_query.draw_resource=resource;c->display_query.draw_color=color;
 c->display_query.draw_rgba=rgba;c->display_query.draw_depth=depth;c->display_query.draw_bytes=bytes;
 pthread_cond_broadcast(&c->condition);
 while(!c->display_query.done){e=pthread_cond_wait(&c->condition,&c->mutex);if(e)abort();}
 ssx3_native_graphics_outcome r=c->display_query.outcome;p->draw_active=c->display_query.draw_pending;
 memset(&c->display_query,0,sizeof c->display_query);pthread_mutex_unlock(&c->mutex);return r;
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_import_initial(
 ssx3_startup_native_graphics_producer*p,uint64_t factory,uint64_t resource,
 uint32_t color,const void*rgba,size_t bytes){
 if(!producer_owner(p)||!rgba||!bytes||color>1||factory!=p->factory||
    resource!=p->resource||!factory||!resource)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 ssx3_startup_native_graphics*c=p->core;int flushed=0,e;
retry_frame_flush:
 e=pthread_mutex_lock(&c->mutex);if(e)return posix_error(e);
 if(!c->runtime_mode||c->closing||c->stopping||c->cleanup_only||!c->window||(p->op.active||p->draw_active)||c->display_query.pending){
  pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_BUSY);
 }
 if(c->host_closed){pthread_mutex_unlock(&c->mutex);return host_closed();}
 if(!flushed&&p->frame_owner){pthread_mutex_unlock(&c->mutex);ssx3_native_graphics_outcome flush=p->frame_flush(p->frame_owner,0);if(flush.code)return flush;flushed=1;goto retry_frame_flush;}
 memset(&c->display_query,0,sizeof c->display_query);request_enqueued_locked(c);c->display_query.import_kind=1;
 c->display_query.import_factory=factory;c->display_query.import_resource=resource;
 c->display_query.import_color=color;c->display_query.import_bytes=rgba;c->display_query.import_size=bytes;
 pthread_cond_broadcast(&c->condition);
 while(!c->display_query.done){e=pthread_cond_wait(&c->condition,&c->mutex);if(e)abort();}
 ssx3_native_graphics_outcome r=c->display_query.outcome;
 memset(&c->display_query,0,sizeof c->display_query);pthread_mutex_unlock(&c->mutex);return r;
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_gamma_runtime(
 ssx3_startup_native_graphics_producer *p,const unsigned char bytes[768],unsigned apply,unsigned *match){
 if(!producer_owner(p)||!bytes||!match||apply>1)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 ssx3_startup_native_graphics *c=p->core;int flushed=0,e;
retry_frame_flush:
 e=pthread_mutex_lock(&c->mutex);if(e)return posix_error(e);
 if(!c->runtime_mode||c->closing||c->stopping||c->cleanup_only||!c->window||(p->op.active||p->draw_active)||c->display_query.pending){
  pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_BUSY);
 }
 if(!flushed&&p->frame_owner){pthread_mutex_unlock(&c->mutex);ssx3_native_graphics_outcome flush=p->frame_flush(p->frame_owner,0);if(flush.code)return flush;flushed=1;goto retry_frame_flush;}
 memset(&c->display_query,0,sizeof c->display_query);request_enqueued_locked(c);c->display_query.gamma_kind=apply?2u:1u;
 memcpy(c->display_query.gamma_bytes,bytes,768);pthread_cond_broadcast(&c->condition);
 while(!c->display_query.done){e=pthread_cond_wait(&c->condition,&c->mutex);if(e)abort();}
 ssx3_native_graphics_outcome r=c->display_query.outcome;if(!r.code)*match=c->display_query.gamma_match;
 memset(&c->display_query,0,sizeof c->display_query);pthread_mutex_unlock(&c->mutex);return r;
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_resource_retire_runtime(ssx3_startup_native_graphics_producer *p,ssx3_native_graphics_receipt *out){
 if(!producer_owner(p))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 if(!p->core->runtime_mode||!out||!p->factory)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 if(!p->resource){
  ssx3_native_graphics_outcome empty=runtime_resource_empty(p);if(empty.code)return empty;
  memset(out,0,sizeof *out);out->factory_generation=p->factory;out->complete=1;return result(SSX3_NATIVE_GRAPHICS_OK);
 }
 ssx3_native_graphics_outcome r=begin(p,SSX3_NATIVE_GRAPHICS_RESOURCE_RETIRE);if(r.code)return r;
 return ssx3_startup_native_graphics_resume(p,out);
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_resource_create_runtime(ssx3_startup_native_graphics_producer *p,const struct ssx3_host_graphics_configuration *q,ssx3_native_graphics_receipt *out){
 if(!producer_owner(p))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 if(!p->core->runtime_mode||!q||!out||!p->factory||p->resource)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 ssx3_native_graphics_outcome empty=runtime_resource_empty(p);if(empty.code)return empty;
 struct ssx3_host_graphics_plan plan;struct ssx3_host_graphics_outcome f=ssx3_host_graphics_factory_plan(q,&plan);
 if(f.code)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 ssx3_native_graphics_outcome r=begin(p,SSX3_NATIVE_GRAPHICS_RESOURCE_CREATE);if(r.code)return r;
 p->op.create=*q;return ssx3_startup_native_graphics_resume(p,out);
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_reset_runtime(ssx3_startup_native_graphics_producer *p,const struct ssx3_host_graphics_configuration *q,ssx3_native_graphics_receipt *out){
 if(!producer_owner(p))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 if(!p->core->runtime_mode||!q||!out||!p->factory||!p->resource)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 struct ssx3_host_graphics_plan plan;struct ssx3_host_graphics_outcome f=ssx3_host_graphics_factory_plan(q,&plan);
 if(f.code)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 ssx3_native_graphics_outcome r=begin(p,SSX3_NATIVE_GRAPHICS_RESET_RUNTIME);if(r.code)return r;
 p->op.create=*q;return ssx3_startup_native_graphics_resume(p,out);
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_device_create(ssx3_startup_native_graphics_producer *p,const struct ssx3_host_graphics_configuration *q,ssx3_native_graphics_receipt *out){
 if(!producer_owner(p))return result(SSX3_NATIVE_GRAPHICS_THREAD);if(!q||!out||(p->core->runtime_mode?(p->factory||p->resource):p->phase))return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 struct ssx3_host_graphics_plan plan;struct ssx3_host_graphics_outcome f=ssx3_host_graphics_factory_plan(q,&plan);if(f.code)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 ssx3_native_graphics_outcome r=begin(p,SSX3_NATIVE_GRAPHICS_CREATE);if(r.code)return r;p->op.create=*q;return ssx3_startup_native_graphics_resume(p,out);
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_set_state(ssx3_startup_native_graphics_producer *p,uint32_t v,ssx3_native_graphics_receipt *out){
 if(!producer_owner(p))return result(SSX3_NATIVE_GRAPHICS_THREAD);if(p->core->runtime_mode)return result(SSX3_NATIVE_GRAPHICS_UNSUPPORTED);if(!out||!((p->phase==1&&v==0)||(p->phase==7&&v==0x11)))return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 ssx3_native_graphics_outcome r=begin(p,SSX3_NATIVE_GRAPHICS_STATE_SELECT);if(r.code)return r;
 p->op.receipt.state_value=v;p->op.receipt.complete=1;p->phase++;pthread_mutex_lock(&p->core->mutex);p->op.active=0;pthread_mutex_unlock(&p->core->mutex);*out=p->op.receipt;return result(SSX3_NATIVE_GRAPHICS_OK);
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_clear(ssx3_startup_native_graphics_producer *p,const ssx3_native_graphics_clear *q,ssx3_native_graphics_receipt *out){
 if(!producer_owner(p))return result(SSX3_NATIVE_GRAPHICS_THREAD);if(!q||!out)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 if(p->core->runtime_mode){
  if(!p->factory||!p->resource)return result(SSX3_NATIVE_GRAPHICS_STATE);
  if((q->aspects!=(SSX3_CLEAR_DEPTH|SSX3_CLEAR_STENCIL)&&q->aspects!=(SSX3_CLEAR_COLOR|SSX3_CLEAR_DEPTH|SSX3_CLEAR_STENCIL))||q->depth!=1.0f||(!(q->aspects&SSX3_CLEAR_COLOR)&&q->stencil))return result(SSX3_NATIVE_GRAPHICS_UNSUPPORTED);
 }else if((p->phase!=2&&p->phase!=4&&p->phase!=6)||q->aspects!=(SSX3_CLEAR_COLOR|SSX3_CLEAR_DEPTH|SSX3_CLEAR_STENCIL)||q->rgba[0]||q->rgba[1]||q->rgba[2]||q->rgba[3]||q->depth!=1.0f||q->stencil)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 ssx3_native_graphics_outcome r=begin(p,SSX3_NATIVE_GRAPHICS_CLEAR);if(r.code)return r;
 p->op.clear=*q;return ssx3_startup_native_graphics_resume(p,out);
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_present(ssx3_startup_native_graphics_producer *p,uint32_t flags,ssx3_native_graphics_receipt *out){
 if(!producer_owner(p))return result(SSX3_NATIVE_GRAPHICS_THREAD);if(!out||flags||(p->core->runtime_mode?(!p->factory||!p->resource):(p->phase!=3&&p->phase!=5)))return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 ssx3_native_graphics_outcome r=begin(p,SSX3_NATIVE_GRAPHICS_PRESENT);return r.code?r:ssx3_startup_native_graphics_resume(p,out);
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_device_destroy(ssx3_startup_native_graphics_producer *p,ssx3_native_graphics_receipt *out){
 if(!producer_owner(p))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 if(!p->core->runtime_mode||!out||(!p->factory&&!p->resource))return result(SSX3_NATIVE_GRAPHICS_STATE);
 if(p->core->native_image_refs)return result(SSX3_NATIVE_GRAPHICS_BUSY);
 ssx3_native_graphics_outcome r=begin(p,SSX3_NATIVE_GRAPHICS_DESTROY);
 if(r.code)return r;
 if(!p->resource)p->op.index=1;
 return ssx3_startup_native_graphics_resume(p,out);
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_producer_close(ssx3_startup_native_graphics_producer **out){
 if(!out||!producer_owner(*out))return result(SSX3_NATIVE_GRAPHICS_THREAD);ssx3_startup_native_graphics_producer *p=*out;
 if(p->owner!=out)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 if(p->frame_owner||p->frame_flush)return result(SSX3_NATIVE_GRAPHICS_BUSY);
 pthread_mutex_lock(&p->core->mutex);int display_pending=p->core->display_query.pending;pthread_mutex_unlock(&p->core->mutex);
 if((p->op.active||p->draw_active)||display_pending||p->core->native_image_refs||(p->core->runtime_mode&&(p->factory||p->resource)))return result(SSX3_NATIVE_GRAPHICS_BUSY);ssx3_graphics_jobs_outcome q=ssx3_host_graphics_jobs_producer_close(&p->endpoint);if(q.code&&!q.consumed)return queue_result(p->core,q);
 ssx3_startup_native_graphics *c=p->core;
 ssx3_native_graphics_outcome outcome=q.code?queue_result(c,q):result(SSX3_NATIVE_GRAPHICS_OK);outcome.release_consumed=1;
 pthread_mutex_lock(&c->mutex);
 int runtime_mode=c->runtime_mode;
 p->closed=1;*out=NULL;p->owner=NULL;
 if(runtime_mode)c->producer=NULL;
 pthread_cond_broadcast(&c->condition);pthread_mutex_unlock(&c->mutex);
 if(runtime_mode)free(p);
 return outcome;
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_cooperative_close(ssx3_startup_native_graphics *c){
 if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 if(!c->window||c->cooperative_close||c->closing||c->cleanup_only)return result(SSX3_NATIVE_GRAPHICS_STATE);
 struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_cooperative_close(c->window);
 if(w.code)return window_result(c,w);
 c->cooperative_close=1;return result(SSX3_NATIVE_GRAPHICS_OK);
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_pump(ssx3_startup_native_graphics *c,ssx3_native_graphics_progress *out){
 if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);if(!out)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 if(c->video_resize_gate&&!c->closing&&!c->cleanup_only&&!atomic_load_explicit(&c->source_dispatch,memory_order_acquire)){
  memset(out,0,sizeof *out);struct ssx3_native_gpu_window_outcome input=ssx3_host_native_gpu_window_input_dispatch(c->window);
  if(input.code)return window_result(c,input);
  unsigned close_pending=0;int close_error=ssx3_host_native_gpu_window_video_close_pending(c->window,&close_pending);
  if(close_error&&close_error!=EAGAIN)return posix_error(close_error);
  if(close_pending){c->video_close_seen=1;video_terminal_handoff(c);out->native.close_observed=1;return result(SSX3_NATIVE_GRAPHICS_OK);}
  return result(SSX3_NATIVE_GRAPHICS_BUSY);
 }
 if((c->closing||c->cleanup_only)&&(c->video_resize_gate||c->video_resize_wanted))video_gate_release(c);
 c->direct_service_turn=0;
 if(c->window&&!c->video_terminal&&!c->cleanup_only){unsigned owned=0;struct ssx3_native_gpu_window_outcome q=ssx3_host_native_gpu_window_display_command_owned(c->window,&owned);
  if(q.code)return window_result(c,q);
  if(owned){memset(out,0,sizeof *out);q=ssx3_host_native_gpu_window_input_dispatch(c->window);if(q.code)return window_result(c,q);return result(SSX3_NATIVE_GRAPHICS_BUSY);}}
 pthread_mutex_lock(&c->mutex);int query=c->display_query.pending&&!c->display_query.done;
 unsigned input_due=c->input_pending;c->input_pending=0;
 int native_image_handled=0;struct image_profile_observation image_profile={0};
 int draw_resume=query&&(c->display_query.draw_kind==2||c->display_query.draw_kind==3);
 int input_lifecycle=query?c->display_query.input_lifecycle:0;
 int gamma_query=query&&c->display_query.gamma_kind==2;
 int image_cleanup=query&&ssx3_native_image_call_is_cleanup(c->display_query.native_image);
 int cleanup_query=(input_lifecycle>=2)||draw_resume||image_cleanup||(query&&c->display_query.texture_kind&&
  (c->display_query.texture.action==SSX3_TEXTURE_DISCARD||c->display_query.texture.action==SSX3_TEXTURE_UNBIND));
 int queue_cleanup=c->producer&&c->producer->op.active&&
  (c->producer->op.kind==SSX3_NATIVE_GRAPHICS_DESTROY||c->producer->op.kind==SSX3_NATIVE_GRAPHICS_RESOURCE_RETIRE||
   (c->producer->op.kind==SSX3_NATIVE_GRAPHICS_RESOURCE_CREATE&&c->producer->fault&&c->producer->factory&&!c->producer->resource));
 if((c->video_terminal||c->cleanup_only)&&query&&!cleanup_query&&!gamma_query){
  if(c->display_query.native_image){c->display_query.native_image->status=SSX3_VK_NOT_READY;
   c->display_query.native_image->native_error.status=SSX3_VK_NOT_READY;}
  c->display_query.outcome=host_closed();c->display_query.draw_pending=0;c->display_query.done=1;
  pthread_cond_broadcast(&c->condition);query=0;
 }
 pthread_mutex_unlock(&c->mutex);
 if(c->cleanup_only&&!cleanup_query&&!gamma_query){memset(out,0,sizeof *out);struct ssx3_native_gpu_window_outcome input={0};if(c->window)input=ssx3_host_native_gpu_window_input_dispatch(c->window);return input.code?window_result(c,input):result(SSX3_NATIVE_GRAPHICS_STATE);}
 if(c->loading&&!cleanup_query&&!input_lifecycle&&!gamma_query){
  ssx3_native_graphics_progress progress={0};
  ssx3_native_graphics_outcome r=ssx3_startup_loading_graphics_pump(c->loading,&progress);
  if(c->cooperative_close&&progress.native.close_observed)observe_host_close(c);
  *out=progress;
  return r;
 }
 if(query){
  struct ssx3_native_gpu_window_state state={0};
  struct ssx3_native_gpu_window_outcome q=ssx3_host_native_gpu_window_get_state(c->window,&state);
  if(q.code!=SSX3_NATIVE_GPU_WINDOW_BUSY||cleanup_query){
   ssx3_native_graphics_outcome query_result=(draw_resume||image_cleanup||input_lifecycle>=2)?result(SSX3_NATIVE_GRAPHICS_OK):(q.code?window_result(c,q):result(SSX3_NATIVE_GRAPHICS_OK));
   /* A display query during our blank must still name the exact hidden
    * window we own, including its native generation. */
   if(!query_result.code&&c->blank_owned&&!draw_resume&&!input_lifecycle&&!image_cleanup){
    Uint32 id=state.window.frame.window_id;SDL_Window *win=SDL_GetWindowFromID(id);
    Uint32 flags=win?SDL_GetWindowFlags(win):0;
    if(!win||id!=c->blank_window_id||state.generation!=c->blank_window_generation||
       !(flags&SDL_WINDOW_HIDDEN)||(flags&(SDL_WINDOW_SHOWN|SDL_WINDOW_MINIMIZED)))
     query_result=result(SSX3_NATIVE_GRAPHICS_STATE);
   }
   pthread_mutex_lock(&c->mutex);
   unsigned visibility=c->display_query.visibility,import_kind=c->display_query.import_kind;
   struct ssx3_native_process_input **input_owner=c->display_query.input_owner;struct ssx3_native_process_input_outcome *input_outcome=c->display_query.input_outcome;
   uint32_t input_focus=c->display_query.input_focus,input_refresh=c->display_query.input_refresh,input_duration=c->display_query.input_duration;
   uint64_t import_factory=c->display_query.import_factory,import_resource=c->display_query.import_resource;
   uint32_t import_color=c->display_query.import_color;const void *import_bytes=c->display_query.import_bytes;
   size_t import_size=c->display_query.import_size;
   struct ssx3_native_image_call *native_image=c->display_query.native_image;
   unsigned texture_kind=c->display_query.texture_kind;uint64_t texture_factory=c->display_query.texture_factory;
   struct ssx3_texture_request texture=c->display_query.texture;
   unsigned draw_kind=c->display_query.draw_kind,draw_pending=draw_kind==2||draw_kind==3;
   uint64_t draw_factory=c->display_query.draw_factory,draw_resource=c->display_query.draw_resource;
   uint32_t draw_color=c->display_query.draw_color,draw_stage=c->display_query.draw_stage;
   const struct ssx3_vk_runtime_draw_request *draw_request=c->display_query.draw_request;
   const struct ssx3_sdk_draw_packet *draw_packets=c->display_query.draw_packets;unsigned draw_packet_count=c->display_query.draw_packet_count;
   void *draw_rgba=c->display_query.draw_rgba,*draw_depth=c->display_query.draw_depth;size_t draw_bytes=c->display_query.draw_bytes;
   pthread_mutex_unlock(&c->mutex);
   if(input_lifecycle&&!query_result.code){
    if(input_lifecycle==1)ssx3_native_process_input_open(input_owner,c,input_focus,input_refresh,input_duration,input_outcome);
    else if(input_lifecycle==2)ssx3_native_process_input_close(input_owner,input_outcome);
    else ssx3_native_process_input_detach(*input_owner,input_outcome);
   }
   if(draw_kind==4&&!query_result.code){
    struct ssx3_native_gpu_window_outcome rr=ssx3_host_native_gpu_window_draw_readback(c->window,draw_factory,draw_resource,draw_color,draw_rgba,draw_depth,draw_bytes,&draw_pending);
    if(rr.code)query_result=window_result(c,rr);
   }
   ssx3_native_graphics_outcome vector_failure={0};unsigned vector_failure_valid=0;
   if(draw_kind==6&&!query_result.code){
    unsigned prepared=0;
    for(unsigned i=0;i<draw_packet_count;i++){
     struct ssx3_native_gpu_window_outcome dr=ssx3_host_native_gpu_window_draw(c->window,draw_factory,draw_resource,draw_color,draw_stage,&draw_packets[i].request,0,&draw_pending);
     if(dr.code){query_result=window_result(c,dr);if(!draw_pending){vector_failure=query_result;vector_failure_valid=1;}break;}++prepared;
    }
    /* A cleanly declined append can leave an earlier real prepared prefix.
     * Retire that prefix truthfully before returning the original failure. */
    if(!draw_pending&&prepared){
     struct ssx3_native_gpu_window_outcome fr=ssx3_host_native_gpu_window_draw(c->window,draw_factory,draw_resource,draw_color,draw_stage,NULL,3,&draw_pending);
     if(fr.code)query_result=window_result(c,fr);
    }
   }
   if(draw_kind==5&&!query_result.code){
    struct ssx3_native_gpu_window_outcome dr=ssx3_host_native_gpu_window_draw(c->window,draw_factory,draw_resource,draw_color,draw_stage,NULL,3,&draw_pending);
    if(dr.code)query_result=window_result(c,dr);
   }
   if(draw_kind&&draw_kind<4&&(!query_result.code||draw_kind>=2)){
    struct ssx3_native_gpu_window_outcome dr=ssx3_host_native_gpu_window_draw(c->window,draw_factory,draw_resource,draw_color,draw_stage,draw_request,(int)draw_kind-1,&draw_pending);
    if(dr.code)query_result=window_result(c,dr);
   }
   if(native_image&&(!query_result.code||image_cleanup)){
    image_profile.main_start=ssx3_frame_profile_now();
    enum ssx3_vk_status image_status=ssx3_host_native_gpu_window_native_image(c->window,native_image);
    if(ssx3_frame_profile_enabled()){image_profile.main_end=ssx3_frame_profile_now();image_profile.main_called=1;image_profile.main_status=image_status;}
    native_image->status=image_status;
    if(image_status&&!native_image->native_error.status)native_image->native_error.status=image_status;
    if(image_status)query_result=result(image_status==SSX3_VK_BUSY?SSX3_NATIVE_GRAPHICS_BUSY:
        image_status==SSX3_VK_TIMEOUT?SSX3_NATIVE_GRAPHICS_TIMEOUT:SSX3_NATIVE_GRAPHICS_NATIVE);
    native_image_handled=1;
   }
   int texture_cleanup=texture.action==SSX3_TEXTURE_DISCARD||texture.action==SSX3_TEXTURE_UNBIND;
   if(texture_kind&&(!query_result.code||texture_cleanup)){
    struct ssx3_native_gpu_window_outcome tr=ssx3_host_native_gpu_window_texture(c->window,texture_factory,&texture);
    query_result=tr.code?window_result(c,tr):result(SSX3_NATIVE_GRAPHICS_OK);
   }
   if(!query_result.code&&import_kind){
    struct ssx3_native_gpu_window_outcome ir=ssx3_host_native_gpu_window_import_initial(
     c->window,import_factory,import_resource,import_color,import_bytes,import_size);
    if(ir.code)query_result=window_result(c,ir);
   }
   if(!query_result.code&&visibility){
    Uint32 id=state.window.frame.window_id;SDL_Window *win=SDL_GetWindowFromID(id);
    if(!win)query_result=result(SSX3_NATIVE_GRAPHICS_STATE);
    else{
     Uint32 flags=SDL_GetWindowFlags(win);
     int same=c->blank_owned&&c->blank_window_id==id&&c->blank_window_generation==state.generation;
     if(visibility==1){
      if(c->blank_owned){
       if(!same||!(flags&SDL_WINDOW_HIDDEN)||(flags&(SDL_WINDOW_SHOWN|SDL_WINDOW_MINIMIZED)))
        query_result=result(SSX3_NATIVE_GRAPHICS_STATE);
      }else if(!(flags&SDL_WINDOW_SHOWN)||(flags&(SDL_WINDOW_HIDDEN|SDL_WINDOW_MINIMIZED)))
       query_result=result(SSX3_NATIVE_GRAPHICS_STATE);
      else{
       c->blank_owned=1;c->blank_window_id=id;c->blank_window_generation=state.generation;
       c->blank_input_focus=(flags&SDL_WINDOW_INPUT_FOCUS)&&SDL_GetKeyboardFocus()==win;
       SDL_HideWindow(win);SDL_PumpEvents();flags=SDL_GetWindowFlags(win);
       if(SDL_GetWindowFromID(id)!=win||!(flags&SDL_WINDOW_HIDDEN)||(flags&(SDL_WINDOW_SHOWN|SDL_WINDOW_MINIMIZED)))
        query_result=result(SSX3_NATIVE_GRAPHICS_WINDOW);

      }
     }else if(!same||!(flags&SDL_WINDOW_HIDDEN)||(flags&(SDL_WINDOW_SHOWN|SDL_WINDOW_MINIMIZED)))
      query_result=result(SSX3_NATIVE_GRAPHICS_STATE);
     else{
      SDL_ShowWindow(win);SDL_PumpEvents();flags=SDL_GetWindowFlags(win);
      if(SDL_GetWindowFromID(id)!=win||!(flags&SDL_WINDOW_SHOWN)||(flags&(SDL_WINDOW_HIDDEN|SDL_WINDOW_MINIMIZED)))
       query_result=result(SSX3_NATIVE_GRAPHICS_WINDOW);
      else{c->blank_owned=0;c->blank_input_focus=0;c->blank_window_id=0;c->blank_window_generation=0;}
     }
    }
   }
   pthread_mutex_lock(&c->mutex);unsigned gamma_kind=c->display_query.gamma_kind;
   unsigned char gamma_bytes[768];if(gamma_kind)memcpy(gamma_bytes,c->display_query.gamma_bytes,768);
   pthread_mutex_unlock(&c->mutex);
   unsigned gamma_match=0;
   if(gamma_kind){
    /* A stopped display may still owe this exact admitted gamma query its
     * committed result or original failure, even after window revocation. */
    struct ssx3_native_gpu_window_outcome gr=ssx3_host_native_gpu_window_gamma_runtime(c->window,gamma_bytes,gamma_kind==2,&gamma_match);
    query_result=gr.code?window_result(c,gr):result(SSX3_NATIVE_GRAPHICS_OK);
   }
   pthread_mutex_lock(&c->mutex);
   if(c->display_query.pending&&!c->display_query.done&&!(gamma_kind&&query_result.code==SSX3_NATIVE_GRAPHICS_BUSY)){c->direct_service_turn=1;c->display_query.outcome=query_result;c->display_query.image_profile=image_profile;c->display_query.vector_failure=vector_failure;c->display_query.vector_failure_valid=vector_failure_valid;c->display_query.value=state;c->display_query.gamma_match=gamma_match;c->display_query.draw_pending=draw_pending;c->display_query.done=1;pthread_cond_broadcast(&c->condition);}
   pthread_mutex_unlock(&c->mutex);
  }
 }
 if((c->cleanup_only||c->video_terminal)&&(cleanup_query||gamma_query)){memset(out,0,sizeof *out);struct ssx3_native_gpu_window_outcome input={0};if(c->window)input=ssx3_host_native_gpu_window_input_dispatch(c->window);return input.code?window_result(c,input):result(SSX3_NATIVE_GRAPHICS_OK);}
 if(c->video_terminal&&!queue_cleanup){memset(out,0,sizeof *out);struct ssx3_native_gpu_window_outcome input={0};if(c->window)input=ssx3_host_native_gpu_window_input_dispatch(c->window);return input.code?window_result(c,input):result(SSX3_NATIVE_GRAPHICS_OK);}
 if(native_image_handled&&!c->cleanup_only&&c->direct_pump_skip<16){
  pthread_mutex_lock(&c->mutex);
  int present_busy=c->present.active||(c->producer&&c->producer->op.active);
  input_due|=c->input_pending;c->input_pending=0;
  pthread_mutex_unlock(&c->mutex);
  if(!present_busy){
   ++c->direct_pump_skip;memset(out,0,sizeof *out);
   if(input_due){
    struct ssx3_native_gpu_window_outcome input=ssx3_host_native_gpu_window_input_dispatch(c->window);
    if(input.code)return window_result(c,input);
   }
   return result(SSX3_NATIVE_GRAPHICS_OK);
  }
 }
 c->direct_pump_skip=0;
 ssx3_native_graphics_progress p={0};struct ssx3_native_gpu_window_outcome w=c->video_resize_gate?
  ssx3_host_native_gpu_window_source_pump(c->window,&p.native):ssx3_host_native_gpu_window_pump(c->window,&p.native);
 if(c->cooperative_close&&p.native.close_observed)observe_host_close(c);
 if(p.native.gpu.readback_retained||p.native.gpu.image_retained){pthread_mutex_lock(&c->mutex);
  if(c->present.active||!c->producer||!c->producer->op.active||c->producer->op.kind!=SSX3_NATIVE_GRAPHICS_PRESENT){pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_STATE);}
  memset(&c->present,0,sizeof c->present);c->present.active=1;c->present.ticket=p.native.gpu.ticket;pthread_cond_broadcast(&c->condition);pthread_mutex_unlock(&c->mutex);}
 pthread_mutex_lock(&c->mutex);
 if(!w.code&&p.native.gpu.worked&&p.native.gpu.kind==SSX3_GRAPHICS_JOB_RETIRE&&
    c->producer&&c->producer->op.active)advance_work_locked(c);
 p.present_ready=c->present.active&&!c->present.done&&!c->present.aborted;
 if(p.present_ready)p.present_ticket=c->present.ticket;
 pthread_mutex_unlock(&c->mutex);
 *out=p;return w.code?window_result(c,w):result(SSX3_NATIVE_GRAPHICS_OK);
}
static ssx3_native_graphics_outcome present_attempt(ssx3_startup_native_graphics *c,const ssx3_graphics_job_ticket *t,unsigned acknowledge){
 if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);if(!t)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);if(c->cleanup_only)return result(SSX3_NATIVE_GRAPHICS_STATE);
 pthread_mutex_lock(&c->mutex);int ok=c->present.active&&!c->present.done&&!c->present.aborted&&ticket_same(t,&c->present.ticket);pthread_mutex_unlock(&c->mutex);if(!ok)return result(SSX3_NATIVE_GRAPHICS_STATE);
 struct ssx3_native_gpu_window_state s;struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_get_state(c->window,&s);if(w.code)return window_result(c,w);
 if(s.window.frame.candidate)w=ssx3_host_native_gpu_window_retry(c->window);
 else if(!s.window.frame.pending_ack)w=c->runtime_mode?ssx3_host_native_gpu_window_present_image(c->window,t,&c->present.receipt):ssx3_host_native_gpu_window_present_readback(c->window,t,&c->present.receipt);
 if(w.code)return window_result(c,w);
 if(!c->present.receipt.present_invoked||!c->present.receipt.publication_id||
    c->present.receipt.source.kind!=(c->runtime_mode?SSX3_FRAME_PRESENT_JOB_IMAGE:SSX3_FRAME_PRESENT_JOB_READBACK)||
    !ticket_same(&c->present.receipt.job_source.ticket,t)||
    (!c->runtime_mode&&!c->present.receipt.job_source.clear_generation))return result(SSX3_NATIVE_GRAPHICS_STATE);
 if(!acknowledge)return result(SSX3_NATIVE_GRAPHICS_OK);
 ssx3_native_window_receipt actual=c->present.receipt;w=ssx3_host_native_gpu_window_acknowledge(c->window,&c->present.receipt);if(w.code)return window_result(c,w);
 pthread_mutex_lock(&c->mutex);c->present.completed=actual;c->present.done=1;pthread_cond_broadcast(&c->condition);pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_OK);
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_present_completed_readback(ssx3_startup_native_graphics *c,const ssx3_graphics_job_ticket *t){return present_attempt(c,t,1);}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_present_before_ack(ssx3_startup_native_graphics *c,const ssx3_graphics_job_ticket *t){return present_attempt(c,t,0);}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_present_retain(ssx3_startup_native_graphics *c,const ssx3_graphics_job_ticket *t,ssx3_native_window_view *view){
 if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);if(!t||!view)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_retain(c->window,view);if(w.code)return window_result(c,w);
 if(!view->receipt||view->receipt->source.kind!=(c->runtime_mode?SSX3_FRAME_PRESENT_JOB_IMAGE:SSX3_FRAME_PRESENT_JOB_READBACK)||!ticket_same(&view->receipt->job_source.ticket,t)){
  w=ssx3_host_native_gpu_window_release(c->window,view);return w.code?window_result(c,w):result(SSX3_NATIVE_GRAPHICS_STATE);
 }
 return result(SSX3_NATIVE_GRAPHICS_OK);
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_present_release(ssx3_startup_native_graphics *c,ssx3_native_window_view *view){
 if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);if(!view)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_release(c->window,view);return w.code?window_result(c,w):result(SSX3_NATIVE_GRAPHICS_OK);
}
static ssx3_native_graphics_outcome abort_readback(ssx3_startup_native_graphics *c,const ssx3_graphics_job_ticket *t,unsigned host_close){
 if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);if(!t)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);if(c->cleanup_only)return result(SSX3_NATIVE_GRAPHICS_STATE);
 if(host_close&&(!c->cooperative_close||!c->host_closed))return result(SSX3_NATIVE_GRAPHICS_STATE);
 pthread_mutex_lock(&c->mutex);int ok=c->present.active&&!c->present.done&&!c->present.aborted&&ticket_same(t,&c->present.ticket);pthread_mutex_unlock(&c->mutex);if(!ok)return result(SSX3_NATIVE_GRAPHICS_STATE);
 struct ssx3_native_gpu_window_state s;struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_get_state(c->window,&s);if(w.code)return window_result(c,w);
 if(s.window.frame.pending_ack){
  struct ssx3_native_window_error cached={0};
  w=ssx3_host_native_gpu_window_last_window_error(c->window,&cached);if(w.code)return window_result(c,w);
  if(cached.inner.terminal.kind!=SSX3_VK_PRESENT_TERMINAL_DEVICE_LOST&&
    cached.inner.terminal.kind!=SSX3_VK_PRESENT_TERMINAL_SURFACE_LOST)return result(SSX3_NATIVE_GRAPHICS_BUSY);
  /* Explicit terminal abandonment only. The existing lower discard proves
     the exact original receipt, zero readers, real native-use disposal and
     source/ABANDONED-clock consumption. It never positively ACKs a frame. */
  w=ssx3_host_native_gpu_window_discard(c->window);
 }else w=s.window.frame.candidate?ssx3_host_native_gpu_window_discard(c->window):(c->runtime_mode?ssx3_host_native_gpu_window_decline_image(c->window,t):ssx3_host_native_gpu_window_decline_readback(c->window,t));
 if(w.code)return window_result(c,w);
 pthread_mutex_lock(&c->mutex);c->present.aborted=host_close?2:1;pthread_cond_broadcast(&c->condition);pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_OK);
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_abort_readback(ssx3_startup_native_graphics *c,const ssx3_graphics_job_ticket *t){return abort_readback(c,t,0);}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_cancel_present_on_close(ssx3_startup_native_graphics *c,const ssx3_graphics_job_ticket *t){
 if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 if(!t)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 if(!c->cooperative_close||!c->host_closed)return result(SSX3_NATIVE_GRAPHICS_STATE);
 struct ssx3_native_gpu_window_state state={0};struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_get_state(c->window,&state);
 if(w.code)return window_result(c,w);
 /* A successful present already happened: its exact receipt must be ACKed,
  * not converted into cancellation. */
 if(state.window.frame.pending_ack||state.window.frame.candidate_present_accepted)
  return ssx3_startup_native_graphics_present_completed_readback(c,t);
 return abort_readback(c,t,1);
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_work_sequence(
 ssx3_startup_native_graphics *c,uint64_t *out){
 if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 if(!out)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 if(c->cleanup_only||!c->condition_live)return result(SSX3_NATIVE_GRAPHICS_STATE);
 int e=pthread_mutex_lock(&c->mutex);if(e)return posix_error(e);
 *out=c->work_sequence;e=pthread_mutex_unlock(&c->mutex);
 return e?posix_error(e):result(SSX3_NATIVE_GRAPHICS_OK);
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_idle_wait(
 ssx3_startup_native_graphics *c,uint64_t observed){
 if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 if(c->cleanup_only||!c->condition_live)return result(SSX3_NATIVE_GRAPHICS_STATE);
 struct timespec deadline;
 int clock_error=ssx3_host_monotonic(&deadline);if(clock_error)return posix_error(clock_error);
 deadline.tv_nsec+=1000000L;
 if(deadline.tv_nsec>=1000000000L){deadline.tv_nsec-=1000000000L;++deadline.tv_sec;}
 uint64_t poll=ssx3_host_native_gpu_window_input_deadline(c->window);
 if(poll&&poll<(uint64_t)deadline.tv_sec*1000000000u+deadline.tv_nsec)
  deadline=(struct timespec){(time_t)(poll/1000000000u),(long)(poll%1000000000u)};
 int old=0,e=pthread_setcancelstate(PTHREAD_CANCEL_DISABLE,&old);
 if(e)return posix_error(e);
 e=pthread_mutex_lock(&c->mutex);
 if(!e){
  /* At saturation, timed waiting remains correct; only the prompt wake for
   * a request published just before the wait can be lost (bounded by 1 ms). */
  if(observed==UINT64_MAX||c->work_sequence==observed)
   e=ssx3_host_condition_wait_until(&c->condition,&c->mutex,&deadline);
  int unlock=pthread_mutex_unlock(&c->mutex);if(unlock)e=unlock;
 }
 int restore=pthread_setcancelstate(old,NULL);if(restore)e=restore;
 if(e==ETIMEDOUT)return result(SSX3_NATIVE_GRAPHICS_TIMEOUT);
 return e?posix_error(e):result(SSX3_NATIVE_GRAPHICS_OK);
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_owner_wait(ssx3_startup_native_graphics *c,uint32_t ms){if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);if(c->cleanup_only)return result(SSX3_NATIVE_GRAPHICS_STATE);struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_owner_wait(c->window,ms);return w.code?window_result(c,w):result(SSX3_NATIVE_GRAPHICS_OK);}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_stop(ssx3_startup_native_graphics *c,ssx3_graphics_jobs_stop_mode mode){
 if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);if(c->cleanup_only)return result(SSX3_NATIVE_GRAPHICS_STATE);
 pthread_mutex_lock(&c->mutex);
 if(c->display_query.pending||c->stopping||(c->producer&&c->producer->draw_active)){pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_BUSY);}
 c->stopping=1;pthread_mutex_unlock(&c->mutex);
 struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_stop(c->window,mode);
 pthread_mutex_lock(&c->mutex);c->stopping=0;if(!w.code)c->closing=1;pthread_mutex_unlock(&c->mutex);
 return w.code?window_result(c,w):result(SSX3_NATIVE_GRAPHICS_OK);
}
int ssx3_startup_native_graphics_owned_blank_focus(ssx3_startup_native_graphics *c,uint32_t id,unsigned *focused){
 if(!main_owner(c)||!focused||!id||c->cleanup_only)return SSX3_BLANK_FOCUS_ERROR;
 pthread_mutex_lock(&c->mutex);unsigned owned=c->blank_owned,closing=c->closing,stopping=c->stopping;
 uint32_t owned_id=c->blank_window_id;uint64_t generation=c->blank_window_generation;unsigned captured=c->blank_input_focus;
 pthread_mutex_unlock(&c->mutex);
 if(closing)return SSX3_BLANK_FOCUS_ERROR;
 if(stopping)return SSX3_BLANK_FOCUS_BUSY;
 if(!owned)return SSX3_BLANK_FOCUS_UNOWNED;
 if(owned_id!=id)return SSX3_BLANK_FOCUS_ERROR;
 struct ssx3_native_gpu_window_state state={0};
 struct ssx3_native_gpu_window_outcome q=ssx3_host_native_gpu_window_get_state(c->window,&state);
 if(q.code==SSX3_NATIVE_GPU_WINDOW_BUSY)return SSX3_BLANK_FOCUS_BUSY;
 if(q.code||state.generation!=generation||state.window.frame.window_id!=id)return SSX3_BLANK_FOCUS_ERROR;
 SDL_Window *win=SDL_GetWindowFromID(id);if(!win)return SSX3_BLANK_FOCUS_ERROR;
 Uint32 flags=SDL_GetWindowFlags(win);
 if(!(flags&SDL_WINDOW_HIDDEN)||(flags&(SDL_WINDOW_SHOWN|SDL_WINDOW_MINIMIZED)))return SSX3_BLANK_FOCUS_ERROR;
 *focused=captured;return SSX3_BLANK_FOCUS_OWNED;
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_get_state(ssx3_startup_native_graphics *c,ssx3_native_graphics_state *out){
 if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);if(!out)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);if(c->cleanup_only)return result(SSX3_NATIVE_GRAPHICS_STATE);ssx3_native_graphics_state s={0};
 if(c->window){struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_get_state(c->window,&s.native);if(w.code)return window_result(c,w);}
 pthread_mutex_lock(&c->mutex);s.generation=c->generation;s.producer_live=c->opening||(c->producer&&!c->producer->closed);s.closing=c->closing;s.present_pending=c->present.active&&!c->present.done&&!c->present.aborted;s.present_failed=c->present.aborted;s.present_ticket=c->present.ticket;s.first_cause=c->first;pthread_mutex_unlock(&c->mutex);*out=s;return result(SSX3_NATIVE_GRAPHICS_OK);
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_destroy(ssx3_startup_native_graphics **out){
 if(!out||!main_owner(*out))return result(SSX3_NATIVE_GRAPHICS_THREAD);ssx3_startup_native_graphics *c=*out;
 if(c->owner!=out)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 if(c->gamma_original||c->loading)return result(SSX3_NATIVE_GRAPHICS_BUSY);
 if(c->window&&ssx3_host_native_gpu_window_input_borrowed(c->window))return result(SSX3_NATIVE_GRAPHICS_BUSY);
 pthread_mutex_lock(&c->mutex);int busy=c->opening||c->stopping||(c->producer&&!c->producer->closed)||c->present.active||c->display_query.pending||c->loan_live||c->native_image_refs||(c->reset_allocated&&atomic_load(&c->reset.live));pthread_mutex_unlock(&c->mutex);if(busy)return result(SSX3_NATIVE_GRAPHICS_BUSY);
 if(c->video_close_seen&&c->closing&&c->window){struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_discard_events(c->window);if(w.code)return window_result(c,w);c->video_close_seen=0;}
 if(c->window){struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_destroy(&c->window);if(w.code){struct ssx3_native_gpu_window_lifecycle lifecycle={0};
   struct ssx3_native_gpu_window_outcome query=ssx3_host_native_gpu_window_get_lifecycle(c->window,&lifecycle);
   if(!query.code&&lifecycle.cleanup_only)c->cleanup_only=1;return window_result(c,w);}}
 int e=0;if(c->menu_input){e=ssx3_host_menu_input_destroy(&c->menu_input);if(e){c->cleanup_only=1;ssx3_native_graphics_outcome r=posix_error(e);remember(c,r);return r;}}
 if(c->condition_live){e=pthread_cond_destroy(&c->condition);if(e){c->cleanup_only=1;ssx3_native_graphics_outcome r=posix_error(e);remember(c,r);return r;}c->condition_live=0;}
 if(c->attributes_live){e=pthread_condattr_destroy(&c->attributes);if(e){c->cleanup_only=1;ssx3_native_graphics_outcome r=posix_error(e);remember(c,r);return r;}c->attributes_live=0;}
 if(c->mutex_live){e=pthread_mutex_destroy(&c->mutex);if(e){c->cleanup_only=1;ssx3_native_graphics_outcome r=posix_error(e);remember(c,r);return r;}c->mutex_live=0;}
 free(c->producer);*out=NULL;free(c);return result(SSX3_NATIVE_GRAPHICS_OK);
}

ssx3_frame_clock_outcome ssx3_startup_native_graphics_alarm_open(ssx3_startup_native_graphics *c,ssx3_host_clock_alarm **out){
 ssx3_frame_clock_outcome r={0};if(!main_owner(c)){r.code=SSX3_FRAME_CLOCK_THREAD;return r;}
 pthread_mutex_lock(&c->mutex);
 if(c->closing||c->cleanup_only||!c->window)r.code=SSX3_FRAME_CLOCK_STATE;
 else r=ssx3_host_native_gpu_window_alarm_open(c->window,out);
 pthread_mutex_unlock(&c->mutex);return r;
}

/* Mutating API first refusal only. Pure validation below stays silent. */
static int native_current_required(const ssx3_startup_native_graphics *c,const char *stage){
 int current=c->window&&ssx3_host_native_gpu_window_native_current(c->window);
 if(!current)fprintf(stderr,"SSX3_NATIVE_CURRENT_FIRST_REFUSAL stage=%s predicate=window_native_current actual=0 required=1\n",stage);
 return current;
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_resource_acquire(
 ssx3_startup_native_graphics *c,uint32_t role,ssx3_startup_native_graphics_loan **out){
 if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 if(!out||*out||role<SSX3_HOST_GRAPHICS_COLOR0||role>SSX3_HOST_GRAPHICS_DEPTH)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 if(!native_current_required(c,"resource_acquire"))return result(SSX3_NATIVE_GRAPHICS_STATE);
 pthread_mutex_lock(&c->mutex);
 int ready=!c->closing&&!c->cleanup_only&&c->window&&c->producer&&!c->producer->op.active&&!c->producer->draw_active&&
  !c->producer->fault&&!c->present.active&&c->producer->factory&&c->producer->resource&&
  (c->runtime_mode||(c->producer->phase==8&&
  (!c->reset_allocated||!c->reset.started||atomic_load(&c->reset.published))));
 uint64_t expected_factory=ready?c->producer->factory:0;
 uint64_t expected_resource=ready?c->producer->resource:0;
 if(!ready){pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_STATE);}
 if(c->loan_live==16||c->next_loan==UINT64_MAX){pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_RESOURCES);}
 unsigned slot=0;while(slot<16&&atomic_load_explicit(&c->loans[slot].live,memory_order_acquire))slot++;
 if(slot==16){pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_RESOURCES);}
 ssx3_startup_native_graphics_loan *l=&c->loans[slot];
 l->lower=NULL;
 /* MAIN retains the actual service lease while holding the same short lock
    that excludes producer begin; no blocking guest job runs under this lock. */
 struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_resource_acquire(c->window,role,&l->lower);
 if(w.code){pthread_mutex_unlock(&c->mutex);return window_result(c,w);}
 ssx3_graphics_service_resource_loan_info v={0};
 struct ssx3_graphics_service_outcome q=ssx3_host_graphics_service_resource_validate(l->lower,&v);
 if(!q.code&&(!v.ready||v.factory_generation!=expected_factory||v.resource_generation!=expected_resource))q.code=SSX3_GRAPHICS_SERVICE_STALE;
 /* Positive lower acquire guarantees immutable metadata. Preserve ownership
    even if an unexpected lower refusal requires explicit caller cleanup. */
 l->owner=out;l->core=c;
 l->info=(ssx3_native_graphics_resource_loan_info){.core_generation=c->generation,
  .service_generation=v.service_generation,.factory_generation=v.factory_generation,
  .resource_generation=v.resource_generation,.subresource_generation=v.subresource_generation,
  .lease_generation=++c->next_loan,.role=v.role,.ready=q.code?0:v.ready,
  .native_format=v.native_format,.width=v.width,.height=v.height,.row_stride=v.row_stride,
  .bytes=v.bytes,.actual_color_format=v.actual_color_format,.actual_depth_format=v.actual_depth_format,
  .depth_readback_conversion=v.depth_readback_conversion,.actual_allocation_bytes=v.actual_allocation_bytes,
  .actual_staging_bytes=v.actual_staging_bytes,.plan=v.plan};
 c->loan_live++;atomic_store_explicit(&l->live,1,memory_order_release);*out=l;
 pthread_mutex_unlock(&c->mutex);
 if(q.code){ssx3_native_graphics_outcome e=result(SSX3_NATIVE_GRAPHICS_WINDOW);e.window.service=q;return e;}
 return result(SSX3_NATIVE_GRAPHICS_OK);
}
ssx3_native_graphics_code ssx3_startup_native_graphics_resource_validate_code(
 const ssx3_startup_native_graphics_loan *l,ssx3_native_graphics_resource_loan_info *out){
 if(!l||!out)return SSX3_NATIVE_GRAPHICS_ARGUMENT;
 const ssx3_startup_native_graphics *c=l->core;int registered=0;
 if(!valid(c)||!ssx3_host_native_gpu_window_native_current(c->window))return SSX3_NATIVE_GRAPHICS_STATE;
 for(unsigned n=0;n<16;n++)if(l==&c->loans[n])registered=1;
 if(!registered||!atomic_load_explicit(&l->live,memory_order_acquire)||!l->owner||*l->owner!=l||!l->info.ready||l->info.core_generation!=c->generation)
  return SSX3_NATIVE_GRAPHICS_STATE;
 ssx3_graphics_service_resource_loan_info lower={0};
 enum ssx3_graphics_service_code q=ssx3_host_graphics_service_resource_validate_code(l->lower,&lower);
 if(q||lower.service_generation!=l->info.service_generation||lower.factory_generation!=l->info.factory_generation||
  lower.resource_generation!=l->info.resource_generation||lower.subresource_generation!=l->info.subresource_generation||
  lower.role!=l->info.role||lower.native_format!=l->info.native_format||lower.width!=l->info.width||
  lower.height!=l->info.height||lower.row_stride!=l->info.row_stride||lower.bytes!=l->info.bytes||
  lower.actual_color_format!=l->info.actual_color_format||lower.actual_depth_format!=l->info.actual_depth_format||
  lower.depth_readback_conversion!=l->info.depth_readback_conversion||
  lower.actual_allocation_bytes!=l->info.actual_allocation_bytes||lower.actual_staging_bytes!=l->info.actual_staging_bytes||
  memcmp(&lower.plan,&l->info.plan,sizeof lower.plan))return SSX3_NATIVE_GRAPHICS_STATE;
 *out=l->info;return SSX3_NATIVE_GRAPHICS_OK;
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_resource_validate(
 const ssx3_startup_native_graphics_loan *l,ssx3_native_graphics_resource_loan_info *out){
 return result(ssx3_startup_native_graphics_resource_validate_code(l,out));
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_resource_release(ssx3_startup_native_graphics_loan **out){
 if(!out||!*out)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 ssx3_startup_native_graphics_loan *l=*out;ssx3_startup_native_graphics *c=l->core;
 if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 if(l->owner!=out||!atomic_load(&l->live))return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 pthread_mutex_lock(&c->mutex);
 struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_resource_release(c->window,&l->lower);
 int consumed=!l->lower;
 if(consumed){atomic_store_explicit(&l->live,0,memory_order_release);c->loan_live--;*out=NULL;}
 pthread_mutex_unlock(&c->mutex);
 ssx3_native_graphics_outcome r=w.code?window_result(c,w):result(SSX3_NATIVE_GRAPHICS_OK);
 r.release_consumed=consumed;
 return r;
}

ssx3_native_graphics_outcome ssx3_startup_native_graphics_reset_open(
 ssx3_startup_native_graphics *c,ssx3_native_graphics_reset_loan **out){
 if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 if(c->runtime_mode)return result(SSX3_NATIVE_GRAPHICS_UNSUPPORTED);
 if(!out||*out)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 if(!native_current_required(c,"reset_open"))return result(SSX3_NATIVE_GRAPHICS_STATE);
 if(c->reset_allocated||c->closing||c->cleanup_only||!c->window||!c->producer||
 !c->producer->closed||c->producer->fault||c->producer->op.active||c->producer->phase!=8||c->present.active)
  return result(SSX3_NATIVE_GRAPHICS_STATE);
 ssx3_native_graphics_reset_loan *l=&c->reset;l->owner=out;l->core=c;
 atomic_init(&l->live,1);atomic_init(&l->published,0);c->reset_allocated=1;*out=l;
 return result(SSX3_NATIVE_GRAPHICS_OK);
}
static int reset_request(const ssx3_native_graphics_reset_request *q){
 static const uint32_t expected[16]={640,480,0x12,1,0x11,1,0,0,1,0x2a,0,0,0,0,0,0};
 if(!q||q->version!=1||q->mode_index)return 0;
 for(unsigned i=0;i<16;i++)if(i!=12&&q->parameters[i]!=expected[i])return 0;
 return q->parameters[12]==1||q->parameters[12]==0x80000000u;
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_reset_execute(
 ssx3_native_graphics_reset_loan *l,const ssx3_native_graphics_reset_request *request,
 ssx3_native_graphics_reset_receipt *out){
 if(!l||!l->core)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 ssx3_startup_native_graphics *c=l->core;
 if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 if(l!=&c->reset||!l->owner||*l->owner!=l||!atomic_load(&l->live)||!out||!reset_request(request))
  return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 if(!native_current_required(c,"reset_execute"))return result(SSX3_NATIVE_GRAPHICS_STATE);
 if(l->started||c->closing||c->cleanup_only)return result(SSX3_NATIVE_GRAPHICS_STATE);
 if(c->loan_live)return result(SSX3_NATIVE_GRAPHICS_BUSY);
 struct ssx3_native_gpu_window_state state={0};
 struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_get_state(c->window,&state);
 if(w.code)return window_result(c,w);
 /* Original selected mode supplies LINEAR A8R8G8B8(0x12). The lower
    factory schema6 selects our explicit RGBA8 native plan; it is not the raw
    reset tuple or an Xbox device/header representation. */
 const struct ssx3_host_graphics_options *factory=&c->options.native.service.factory;
 struct ssx3_host_graphics_configuration q={factory->surface_width?factory->surface_width:640,factory->surface_height?factory->surface_height:480,VK_FORMAT_R8G8B8A8_UNORM,VK_FORMAT_D32_SFLOAT_S8_UINT,VK_SAMPLE_COUNT_1_BIT};
 struct ssx3_graphics_service_reset_receipt lower={0};
 w=ssx3_host_native_gpu_window_reset(c->window,&q,&lower);
 if(!lower.service_generation)return w.code?window_result(c,w):result(SSX3_NATIVE_GRAPHICS_STATE);
 l->started=1;l->original=out;
 ssx3_native_graphics_reset_receipt v={0};
 v.reset_generation=1;v.core_generation=c->generation;v.service_generation=lower.service_generation;
 v.factory_generation=lower.factory_generation;v.window_generation=state.generation;v.window_preserved=1;
 v.old_resource_generation=lower.old_resource.resource_generation;
 v.new_resource_generation=lower.new_resource.resource_generation;
 memcpy(v.old_color_generation,lower.old_resource.color_generation,sizeof v.old_color_generation);
 memcpy(v.new_color_generation,lower.new_resource.color_generation,sizeof v.new_color_generation);
 v.old_depth_generation=lower.old_resource.depth_generation;v.new_depth_generation=lower.new_resource.depth_generation;
 v.effects=lower.effects;v.request=*request;
 if(!w.code&&(lower.effects&7)==7){
  c->producer->resource=v.new_resource_generation;v.effects|=SSX3_NATIVE_RESET_COMPLETE;v.complete=1;
 }
 l->snapshot=v;*out=v;
 if(v.complete)atomic_store_explicit(&l->published,1,memory_order_release);
 return w.code?window_result(c,w):v.complete?result(SSX3_NATIVE_GRAPHICS_OK):result(SSX3_NATIVE_GRAPHICS_STATE);
}
int ssx3_startup_native_graphics_reset_validate(const ssx3_native_graphics_reset_loan *l,
 const ssx3_native_graphics_reset_receipt *out){
 if(!l||!out||!valid(l->core)||!ssx3_host_native_gpu_window_native_current(l->core->window)||l!=&l->core->reset||!atomic_load_explicit(&l->live,memory_order_acquire)||
 !atomic_load_explicit(&l->published,memory_order_acquire)||!l->owner||*l->owner!=l||l->original!=out)return 0;
 return !memcmp(out,&l->snapshot,sizeof *out);
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_reset_close(ssx3_native_graphics_reset_loan **out){
 if(!out||!*out)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 ssx3_native_graphics_reset_loan *l=*out;
 if(!main_owner(l->core))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 if(l!=&l->core->reset||l->owner!=out||!atomic_load(&l->live))return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 atomic_store_explicit(&l->live,0,memory_order_release);*out=NULL;
 ssx3_native_graphics_outcome r=result(SSX3_NATIVE_GRAPHICS_OK);r.release_consumed=1;return r;
}

int ssx3_startup_native_graphics_reset_current(const ssx3_startup_native_graphics *c,
 const ssx3_native_graphics_reset_receipt *out){
 return valid(c)&&c->reset_allocated&&ssx3_startup_native_graphics_reset_validate(&c->reset,out);
}
/* Pure verification of the actual completed command receipt. The viewport
 * and depth snapshots are recorded arguments, never queried persistent state. */
static int viewport_completed_detail(const struct ssx3_gpu_gl_viewport_receipt *v,
 uint32_t width,uint32_t height,const char **predicate,uint64_t *actual,uint64_t *required){
 const uint32_t effects=SSX3_GPU_VIEWPORT_ATTEMPTED|SSX3_GPU_VIEWPORT_SET|
  SSX3_GPU_VIEWPORT_DEPTH_SET|SSX3_GPU_VIEWPORT_RECORDED|
  SSX3_GPU_VIEWPORT_SUBMITTED|SSX3_GPU_VIEWPORT_COMPLETED;
#define VP_EQ(a,b) do{uint64_t x=(uint64_t)(a),y=(uint64_t)(b);if(x!=y){if(predicate)*predicate=#a;if(actual)*actual=x;if(required)*required=y;return 0;}}while(0)
 VP_EQ(v!=NULL,1);VP_EQ(v->owner_generation!=0,1);VP_EQ(v->resource_generation!=0,1);
 VP_EQ(v->color_generation!=0,1);VP_EQ(v->depth_generation!=0,1);
 VP_EQ(v->complete,1);VP_EQ(v->resource_associated,1);VP_EQ(v->command_recorded,1);
 VP_EQ(v->queue_submitted,1);VP_EQ(v->fence_completed,1);VP_EQ(v->effects,effects);
 VP_EQ(v->has_vk_result,1);VP_EQ(v->vk_result,0);
 VP_EQ(v->viewport[0],0);VP_EQ(v->viewport[1],0);VP_EQ(v->viewport[2],width);VP_EQ(v->viewport[3],height);
 uint64_t depth0,depth1,one;const double one_value=1.0;
 memcpy(&depth0,&v->depth_range[0],sizeof depth0);memcpy(&depth1,&v->depth_range[1],sizeof depth1);
 memcpy(&one,&one_value,sizeof one);VP_EQ(depth0,0);VP_EQ(depth1,one);
#undef VP_EQ
 return 1;
}
static int viewport_completed(const ssx3_startup_native_graphics *c,const struct ssx3_gpu_gl_viewport_receipt *v){
 const struct ssx3_host_graphics_options *o=&c->options.native.service.factory;
 return viewport_completed_detail(v,o->surface_width?o->surface_width:640,o->surface_height?o->surface_height:480,NULL,NULL,NULL);
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_viewport(
 ssx3_startup_native_graphics *c,const ssx3_startup_native_graphics_loan *color,
 const ssx3_startup_native_graphics_loan *depth,const struct ssx3_gpu_gl_viewport_request *q,
 ssx3_native_graphics_viewport_receipt *out){
 if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 if(c->runtime_mode)return result(SSX3_NATIVE_GRAPHICS_UNSUPPORTED);
 if(!q||!out||!color||!depth)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 if(q->x||q->y||q->width!=640||q->height!=480||q->min_depth_bits||q->max_depth_bits!=0x3f800000u)
  return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 if(c->closing||c->cleanup_only||c->viewport_used||!c->reset_allocated||
 !ssx3_startup_native_graphics_reset_current(c,c->reset.original))return result(SSX3_NATIVE_GRAPHICS_STATE);
 ssx3_native_graphics_resource_loan_info a={0},b={0};
 if(color->core!=c||depth->core!=c||ssx3_startup_native_graphics_resource_validate_code(color,&a)||
 ssx3_startup_native_graphics_resource_validate_code(depth,&b)||a.role!=SSX3_HOST_GRAPHICS_COLOR0||
 b.role!=SSX3_HOST_GRAPHICS_DEPTH||a.resource_generation!=b.resource_generation||
 a.resource_generation!=c->reset.snapshot.new_resource_generation||a.factory_generation!=b.factory_generation||
 a.service_generation!=b.service_generation||a.subresource_generation!=c->reset.snapshot.new_color_generation[0]||
 b.subresource_generation!=c->reset.snapshot.new_depth_generation)return result(SSX3_NATIVE_GRAPHICS_STATE);
 struct ssx3_gpu_gl_viewport_receipt actual={0};
 struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_viewport(c->window,a.resource_generation,q,&actual);
 if(!actual.owner_generation)return w.code?window_result(c,w):result(SSX3_NATIVE_GRAPHICS_STATE);
 c->viewport_used=1;
 ssx3_native_graphics_viewport_receipt v={.core_generation=c->generation,.service_generation=a.service_generation,
 .factory_generation=a.factory_generation,.resource_generation=a.resource_generation,.color_generation=a.subresource_generation,
 .depth_generation=b.subresource_generation,.actual=actual};
 if(!w.code&&viewport_completed(c,&actual)&&actual.resource_generation==a.resource_generation&&
 actual.color_generation==a.subresource_generation&&actual.depth_generation==b.subresource_generation){
  v.state_epoch=1;atomic_store_explicit(&c->viewport_epoch,1,memory_order_release);
 }
 if(!w.code&&!v.state_epoch){
  const char *predicate="generation_join";uint64_t observed=0,required=1;
  const struct ssx3_host_graphics_options *o=&c->options.native.service.factory;
  uint32_t width=o->surface_width?o->surface_width:640,height=o->surface_height?o->surface_height:480;
  if(viewport_completed_detail(&actual,width,height,&predicate,&observed,&required)){
   if(actual.resource_generation!=a.resource_generation){predicate="resource_generation";observed=actual.resource_generation;required=a.resource_generation;}
   else if(actual.color_generation!=a.subresource_generation){predicate="color_generation";observed=actual.color_generation;required=a.subresource_generation;}
   else {predicate="depth_generation";observed=actual.depth_generation;required=b.subresource_generation;}
  }
  fprintf(stderr,"SSX3_VULKAN_VIEWPORT_FIRST_REFUSAL predicate=%s actual=%llu required=%llu\n",predicate,(unsigned long long)observed,(unsigned long long)required);
  fprintf(stderr,
  "SSX3_VULKAN_VIEWPORT_REFUSED complete=%u/1 associated=%u/1 recorded=%u/1 submitted=%u/1 fence=%u/1 effects=%u/246 result_valid=%u/1 result=%d/0 resource=%llu/%llu color=%llu/%llu depth=%llu/%llu viewport=%d,%d,%d,%d/0,0,%u,%u depth_range=%.17g,%.17g/0,1\n",
  actual.complete,actual.resource_associated,actual.command_recorded,actual.queue_submitted,
  actual.fence_completed,actual.effects,actual.has_vk_result,actual.vk_result,
  (unsigned long long)actual.resource_generation,(unsigned long long)a.resource_generation,
  (unsigned long long)actual.color_generation,(unsigned long long)a.subresource_generation,
  (unsigned long long)actual.depth_generation,(unsigned long long)b.subresource_generation,
  actual.viewport[0],actual.viewport[1],actual.viewport[2],actual.viewport[3],width,height,actual.depth_range[0],actual.depth_range[1]);
 }
 *out=v;return w.code?window_result(c,w):v.state_epoch?result(SSX3_NATIVE_GRAPHICS_OK):result(SSX3_NATIVE_GRAPHICS_STATE);
}
int ssx3_startup_native_graphics_viewport_current(const ssx3_startup_native_graphics *c,
 const ssx3_native_graphics_viewport_receipt *v){
 return valid(c)&&v&&v->core_generation==c->generation&&v->state_epoch&&
 atomic_load_explicit(&c->viewport_epoch,memory_order_acquire)==v->state_epoch&&viewport_completed(c,&v->actual)&&
 v->actual.resource_generation==v->resource_generation&&v->actual.color_generation==v->color_generation&&
 v->actual.depth_generation==v->depth_generation&&
 c->reset_allocated&&ssx3_startup_native_graphics_reset_current(c,c->reset.original)&&
 v->service_generation==c->reset.snapshot.service_generation&&v->factory_generation==c->reset.snapshot.factory_generation&&
 v->resource_generation==c->reset.snapshot.new_resource_generation&&
 v->color_generation==c->reset.snapshot.new_color_generation[0]&&v->depth_generation==c->reset.snapshot.new_depth_generation;
}

ssx3_input_window_outcome ssx3_startup_native_graphics_input_parent(ssx3_startup_native_graphics *c,ssx3_input_window_parent_callbacks *out){
 if(!main_owner(c))return (ssx3_input_window_outcome){.code=SSX3_INPUT_WINDOW_THREAD};
 if(c->closing||c->cleanup_only||!c->window)return (ssx3_input_window_outcome){.code=SSX3_INPUT_WINDOW_STATE};
 return ssx3_host_native_gpu_window_input_parent(c->window,out);
}
int ssx3_startup_native_graphics_input_borrowed(const ssx3_startup_native_graphics *c){return c&&c->window&&ssx3_host_native_gpu_window_input_borrowed(c->window);}

ssx3_native_graphics_outcome ssx3_startup_native_graphics_gamma_install(
 ssx3_startup_native_graphics *c,uint64_t generation,const unsigned char bytes[768],
 struct ssx3_frame_gamma_receipt *out){
 if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 if(c->closing||c->cleanup_only||!c->window||c->generation!=generation)
  return result(SSX3_NATIVE_GRAPHICS_STATE);
 if(c->gamma_original||c->loading)return result(SSX3_NATIVE_GRAPHICS_BUSY);
 struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_gamma_install(c->window,bytes,out);
 if(w.code)return window_result(c,w);
 c->gamma_original=out;return result(SSX3_NATIVE_GRAPHICS_OK);
}
int ssx3_startup_native_graphics_gamma_current(const ssx3_startup_native_graphics *c,
 uint64_t generation,const struct ssx3_frame_gamma_receipt *r){
 return valid(c)&&!c->cleanup_only&&c->generation==generation&&c->gamma_original==r&&
  c->window&&ssx3_host_native_gpu_window_gamma_current(c->window,r);
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_gamma_release(
 ssx3_startup_native_graphics *c,struct ssx3_frame_gamma_receipt *r){
 if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 if(!c->gamma_original||c->gamma_original!=r||!c->window)
  return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_gamma_release(c->window,r);
 if(w.code)return window_result(c,w);
 c->gamma_original=NULL;return result(SSX3_NATIVE_GRAPHICS_OK);
}

/* Loading uses a second, retained SOURCE endpoint in the existing queue. The
 * mutex publishes immutable source copies; MAIN never calls binding.current. */
struct loading_slot {
 unsigned state,published,retired,failed,present_done;
 uint64_t token;SourceOpcodeFrameRequest request;
 ssx3_graphics_job_request envelope;ssx3_graphics_job_ticket ticket;
 struct ssx3_loading_native_receipt receipt;
 struct ssx3_host_graphics_outcome native_outcome;
};
struct ssx3_startup_loading_producer {
 ssx3_startup_loading_producer **owner;ssx3_startup_loading_graphics *child;
 pthread_t thread;uint64_t birth;ssx3_host_graphics_producer *endpoint;
 unsigned closed,submitted,acquired,released,acked;
 struct loading_slot *slot;ssx3_graphics_job_result_view view;
 ssx3_graphics_job_result result;
};
struct ssx3_startup_loading_graphics {
 ssx3_startup_loading_graphics **owner;ssx3_startup_native_graphics *core;
 const struct ssx3_loading_source_binding *binding;
 struct ssx3_loading_source_binding binding_snapshot;
 struct ssx3_loading_registration registration;
 ssx3_graphics_service_resource_loan *resources[3];
 ssx3_loading_material_native_hold *materials[2];
 ssx3_startup_loading_producer *producer;
 atomic_uint live;uint64_t generation,frame_epoch,next_token;
 unsigned current_color,closing,cleanup_only,registered,opening,slot_cursor;
 struct ssx3_loading_content content;
 struct loading_slot slots[8];
 struct {unsigned active,aborted;struct loading_slot *slot;ssx3_native_window_receipt receipt;} present;
 ssx3_native_graphics_outcome first,current_cleanup;
};
static atomic_uint_fast64_t loading_generations=ATOMIC_VAR_INIT(1);
static ssx3_native_graphics_outcome loading_refusal(const char *stage,const char *predicate,uint64_t actual,uint64_t required){
 fprintf(stderr,"SSX3_LOADING_FIRST_REFUSAL stage=%s predicate=%s actual=%llu required=%llu\n",stage,predicate,(unsigned long long)actual,(unsigned long long)required);return result(SSX3_NATIVE_GRAPHICS_STATE);
}

static int loading_valid(const ssx3_startup_loading_graphics *l){return l&&l->owner&&*l->owner==l&&valid(l->core)&&l->core->loading==l;}
static int loading_source(const ssx3_startup_loading_producer *p){return p&&p->owner&&*p->owner==p&&!p->closed&&loading_valid(p->child)&&p->birth==thread_birth&&p->birth&&pthread_equal(p->thread,pthread_self())&&!ssx3_host_is_main_thread();}
static void loading_remember(ssx3_startup_loading_graphics *l,ssx3_native_graphics_outcome r){
 if(!r.code||r.code==SSX3_NATIVE_GRAPHICS_BUSY||r.code==SSX3_NATIVE_GRAPHICS_TIMEOUT)return;
 pthread_mutex_lock(&l->core->mutex);if(!l->first.code)l->first=r;pthread_mutex_unlock(&l->core->mutex);
}
static int loading_native(void *opaque,const struct ssx3_loading_registration *reg){
 ssx3_startup_loading_graphics *l=opaque;
 if(!ssx3_loading_material_native_validate||!loading_valid(l)||reg!=&l->registration||!atomic_load_explicit(&l->live,memory_order_acquire)||reg->owner!=l||reg->original_slot!=reg||reg->generation!=l->generation||reg->core_generation!=l->core->generation||!ssx3_host_native_gpu_window_native_current(l->core->window))return 0;
 for(unsigned n=0;n<3;n++){ssx3_graphics_service_resource_loan_info i={0};if(ssx3_host_graphics_service_resource_validate_code(l->resources[n],&i)||i.service_generation!=reg->service_generation||i.factory_generation!=reg->factory_generation||i.resource_generation!=reg->resource_generation)return 0;}
 for(unsigned n=0;n<2;n++){struct ssx3_loading_material_view m={0};if(!ssx3_loading_material_native_validate(l->materials[n],&m))return 0;}
 return 1;
}
static struct loading_slot *loading_find(ssx3_startup_loading_graphics *l,uint64_t token){for(unsigned n=0;n<8;n++)if(l->slots[n].state&&l->slots[n].token==token)return &l->slots[n];return NULL;}
static enum ssx3_loading_registry_code loading_resolve(void *opaque,const struct ssx3_loading_registration *reg,uint64_t token,const ssx3_graphics_job_request *q,const SourceOpcodeFrameRequest **out,struct ssx3_loading_material_view materials[2]){
 ssx3_startup_loading_graphics *l=opaque;if(!main_owner(l->core)||!out||!q||!materials||!loading_native(l,reg))return SSX3_LOADING_REGISTRY_STALE;
 pthread_mutex_lock(&l->core->mutex);struct loading_slot *s=loading_find(l,token);
 if(!s||s->state!=1||s->published||memcmp(q,&s->envelope,sizeof *q)){pthread_mutex_unlock(&l->core->mutex);return SSX3_LOADING_REGISTRY_STALE;}
 for(unsigned n=0;n<2;n++)if(!ssx3_loading_material_native_validate(l->materials[n],&materials[n])){pthread_mutex_unlock(&l->core->mutex);return SSX3_LOADING_REGISTRY_STALE;}
 *out=&s->request;pthread_mutex_unlock(&l->core->mutex);return SSX3_LOADING_REGISTRY_OK;
}
static void loading_publish(void *opaque,const struct ssx3_loading_registration *reg,uint64_t token,const ssx3_graphics_job_ticket *ticket,const struct ssx3_loading_native_receipt *receipt,const struct ssx3_host_graphics_outcome *outcome){
 ssx3_startup_loading_graphics *l=opaque;if(!main_owner(l->core)||reg!=&l->registration||!ticket||!receipt||!outcome)return;
 pthread_mutex_lock(&l->core->mutex);struct loading_slot *s=loading_find(l,token);
 if(s&&!s->published&&!s->retired&&ticket_same(&s->ticket,ticket)){s->receipt=*receipt;s->receipt.child_generation=l->generation;s->receipt.frame_epoch=s->request.frame_epoch;s->receipt.token=token;s->receipt.source_sequence=s->request.source.sequence;s->receipt.opcode=s->request.opcode;s->receipt.color_index=s->request.color_index;s->receipt.complete=0;
  s->native_outcome=*outcome;s->failed=outcome->code!=0;s->published=1;
  if(!outcome->code)l->content=receipt->after;
  pthread_cond_broadcast(&l->core->condition);
 }else if(s&&s->published&&!s->retired&&outcome->code&&ticket_same(&s->ticket,ticket)){
  /* A genuinely consumed cleanup failure cannot erase an earlier source /
   * presentation receipt or become positive native completion. */
  s->failed=1;s->receipt.complete=0;s->receipt.cleanup_result=receipt->cleanup_result;s->receipt.has_cleanup_result=receipt->has_cleanup_result;
  if(!s->native_outcome.code)s->native_outcome=*outcome;
  pthread_cond_broadcast(&l->core->condition);
 }
 pthread_mutex_unlock(&l->core->mutex);
}
static enum ssx3_loading_registry_code loading_retire(void *opaque,const struct ssx3_loading_registration *reg,uint64_t token){
 ssx3_startup_loading_graphics *l=opaque;if(!main_owner(l->core)||reg!=&l->registration)return SSX3_LOADING_REGISTRY_STALE;
 pthread_mutex_lock(&l->core->mutex);struct loading_slot *s=loading_find(l,token);
 if(!s||s->retired||!l->producer||l->producer->slot!=s||!l->producer->submitted||!l->producer->acked){pthread_mutex_unlock(&l->core->mutex);return SSX3_LOADING_REGISTRY_STALE;}
 if(!s->published&&l->producer->result.code!=SSX3_GRAPHICS_JOB_CANCELLED_CODE){pthread_mutex_unlock(&l->core->mutex);return SSX3_LOADING_REGISTRY_STALE;}
 s->retired=1;s->receipt.effects|=SSX3_LOADING_JOB_RETIRED;
 if(s->published&&!s->failed&&(s->request.opcode!=SSX3_LOADING_PRESENT_PREVIOUS||s->present_done))s->receipt.complete=1;
 pthread_cond_broadcast(&l->core->condition);pthread_mutex_unlock(&l->core->mutex);return SSX3_LOADING_REGISTRY_OK;
}
ssx3_native_graphics_outcome ssx3_startup_loading_graphics_create(ssx3_startup_loading_graphics **out,ssx3_startup_native_graphics *c,const struct ssx3_loading_source_binding *binding){
 if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 if(c->runtime_mode)return result(SSX3_NATIVE_GRAPHICS_UNSUPPORTED);
 if(!out||*out||!binding||!binding->owner||!binding->original_slot||!binding->generation||!binding->current||!binding->quiet||!binding->materials[0]||!binding->materials[1])return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
#define LOADING_CREATE_EQ(a,b) do{uint64_t actual=(uint64_t)(a);if(actual!=(uint64_t)(b))return loading_refusal("create",#a,actual,(uint64_t)(b));}while(0)
 LOADING_CREATE_EQ(ssx3_loading_material_native_retain!=NULL,1);LOADING_CREATE_EQ(ssx3_loading_material_native_validate!=NULL,1);LOADING_CREATE_EQ(ssx3_loading_material_native_release!=NULL,1);
 LOADING_CREATE_EQ(c->loading!=NULL,0);LOADING_CREATE_EQ(c->closing,0);LOADING_CREATE_EQ(c->cleanup_only,0);LOADING_CREATE_EQ(c->producer!=NULL,1);
 LOADING_CREATE_EQ(c->producer->closed,1);LOADING_CREATE_EQ(c->producer->fault,0);LOADING_CREATE_EQ(c->producer->phase,8);LOADING_CREATE_EQ(c->producer->op.active,0);LOADING_CREATE_EQ(c->present.active,0);LOADING_CREATE_EQ(c->reset_allocated,1);LOADING_CREATE_EQ(atomic_load_explicit(&c->reset.published,memory_order_acquire),1);LOADING_CREATE_EQ(c->reset.snapshot.complete,1);
#undef LOADING_CREATE_EQ
 ssx3_startup_loading_graphics *l=calloc(1,sizeof *l);if(!l)return posix_error(errno);
 l->owner=out;l->core=c;l->binding=binding;l->binding_snapshot=*binding;l->generation=identity(&loading_generations);l->frame_epoch=1;l->next_token=1;
 if(!l->generation){free(l);return result(SSX3_NATIVE_GRAPHICS_RESOURCES);}atomic_init(&l->live,0);*out=l;c->loading=l;
 ssx3_native_graphics_outcome r=result(SSX3_NATIVE_GRAPHICS_OK);ssx3_graphics_service_resource_loan_info first={0};
 for(unsigned n=0;n<3;n++){
  struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_resource_acquire(c->window,n+1,&l->resources[n]);if(w.code){r=window_result(c,w);goto fail;}
  ssx3_graphics_service_resource_loan_info i={0};struct ssx3_graphics_service_outcome v=ssx3_host_graphics_service_resource_validate(l->resources[n],&i);
  if(v.code||i.resource_generation!=c->reset.snapshot.new_resource_generation||!i.ready){r=result(SSX3_NATIVE_GRAPHICS_STATE);goto fail;}
  if(!n){first=i;l->content=i.content;}else if(memcmp(&i.content,&first.content,sizeof i.content)){r=result(SSX3_NATIVE_GRAPHICS_STATE);goto fail;}
 }
 for(unsigned n=0;n<2;n++){struct ssx3_loading_material_outcome m=ssx3_loading_material_native_retain(binding->materials[n],&l->materials[n]);if(m.code){r=result(SSX3_NATIVE_GRAPHICS_NATIVE);r.native_error=m.native_error;goto fail;}}
 l->registration=(struct ssx3_loading_registration){.owner=l,.original_slot=&l->registration,.generation=l->generation,.core_generation=c->generation,.service_generation=first.service_generation,.factory_generation=first.factory_generation,.resource_generation=first.resource_generation,.request_slots=8,.native_current=loading_native,.resolve=loading_resolve,.publish=loading_publish,.retire=loading_retire,.opaque=l};
 atomic_store_explicit(&l->live,1,memory_order_release);
 {struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_loading_register(c->window,&l->registration);if(w.code){r=window_result(c,w);goto fail;}}
 l->registered=1;return r;
fail:
 l->cleanup_only=1;l->first=r;return r;
}
ssx3_native_graphics_outcome ssx3_startup_loading_graphics_producer_open(ssx3_startup_loading_graphics *l,ssx3_startup_loading_producer **out){
 if(!loading_valid(l)||!out||*out)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);if(ssx3_host_is_main_thread())return result(SSX3_NATIVE_GRAPHICS_THREAD);
 pthread_mutex_lock(&l->core->mutex);if(l->producer||l->opening||l->closing||l->cleanup_only||!l->registered){pthread_mutex_unlock(&l->core->mutex);return result(SSX3_NATIVE_GRAPHICS_BUSY);}l->opening=1;pthread_mutex_unlock(&l->core->mutex);
 if(!thread_birth)thread_birth=identity(&next_birth);
 ssx3_startup_loading_producer *p=thread_birth?calloc(1,sizeof *p):NULL;ssx3_native_graphics_outcome r=result(SSX3_NATIVE_GRAPHICS_OK);
 if(!p)r=result(SSX3_NATIVE_GRAPHICS_RESOURCES);
 else {ssx3_graphics_jobs_outcome q=ssx3_host_native_gpu_window_producer_open(l->core->window,&p->endpoint);if(q.code)r=queue_result(l->core,q);}
 pthread_mutex_lock(&l->core->mutex);l->opening=0;if(!r.code){p->owner=out;p->child=l;p->thread=pthread_self();p->birth=thread_birth;l->producer=p;*out=p;}else free(p);pthread_mutex_unlock(&l->core->mutex);return r;
}
static int loading_deadline(ssx3_startup_loading_graphics *l,struct timespec *deadline){
 uint32_t ms=l->core->options.wait_ms;if(ms==UINT32_MAX||!ms)return 0;int clock_error=ssx3_host_monotonic(deadline);if(clock_error)return clock_error;
 deadline->tv_sec+=ms/1000;deadline->tv_nsec+=(long)(ms%1000)*1000000;if(deadline->tv_nsec>=1000000000){deadline->tv_nsec-=1000000000;deadline->tv_sec++;}return 0;
}
/* Source wait releases the child/core mutex and permits real MAIN progress. */
static ssx3_native_graphics_outcome loading_wait(ssx3_startup_loading_producer *p,unsigned retirement){
 ssx3_startup_loading_graphics *l=p->child;struct timespec deadline={0};int e=loading_deadline(l,&deadline);if(e)return posix_error(e);
 pthread_mutex_lock(&l->core->mutex);
 while(retirement?!p->slot->retired:(!p->slot->present_done&&!p->slot->failed)){
  if(!l->core->options.wait_ms){pthread_mutex_unlock(&l->core->mutex);return result(SSX3_NATIVE_GRAPHICS_TIMEOUT);}
  e=l->core->options.wait_ms==UINT32_MAX?pthread_cond_wait(&l->core->condition,&l->core->mutex):ssx3_host_condition_wait_until(&l->core->condition,&l->core->mutex,&deadline);
  if(e){pthread_mutex_unlock(&l->core->mutex);return e==ETIMEDOUT?result(SSX3_NATIVE_GRAPHICS_TIMEOUT):posix_error(e);}
 }
 pthread_mutex_unlock(&l->core->mutex);return result(SSX3_NATIVE_GRAPHICS_OK);
}
ssx3_native_graphics_outcome ssx3_startup_loading_graphics_resume(ssx3_startup_loading_producer *p,struct ssx3_loading_native_receipt *out){
 if(!loading_source(p))return result(SSX3_NATIVE_GRAPHICS_THREAD);if(!out||!p->slot)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 ssx3_startup_loading_graphics *l=p->child;struct loading_slot *s=p->slot;ssx3_native_graphics_outcome r=result(SSX3_NATIVE_GRAPHICS_OK);ssx3_graphics_jobs_outcome q;
 if(!p->submitted){
  q=ssx3_host_graphics_jobs_submit(p->endpoint,&s->envelope,&s->ticket);
  if(s->ticket.job_generation){p->submitted=1;queued_work(l->core);}
  if(q.code){r=queue_result(l->core,q);goto done;}
 }
 if(!p->acquired){q=ssx3_host_graphics_jobs_wait(p->endpoint,&s->ticket,SSX3_GRAPHICS_WAIT_RESULT,l->core->options.wait_ms);if(q.code){r=queue_result(l->core,q);goto done;}q=ssx3_host_graphics_jobs_result_acquire(p->endpoint,&s->ticket,&p->view);if(q.code){r=queue_result(l->core,q);goto done;}p->acquired=1;p->result=p->view.result;}
 if(!p->result.code&&s->request.opcode==SSX3_LOADING_PRESENT_PREVIOUS&&!p->released){r=loading_wait(p,0);if(r.code)goto done;}
 if(!p->released){q=ssx3_host_native_gpu_window_result_release(l->core->window,&p->view);if(q.code){r=queue_result(l->core,q);goto done;}p->released=1;}
 if(!p->acked){q=ssx3_host_graphics_jobs_wait(p->endpoint,&s->ticket,SSX3_GRAPHICS_WAIT_ACKABLE,l->core->options.wait_ms);if(q.code){r=queue_result(l->core,q);goto done;}pthread_mutex_lock(&l->core->mutex);q=ssx3_host_graphics_jobs_ack(p->endpoint,&s->ticket);
  if(!q.code||q.consumed){p->acked=1;queued_work_locked(l->core);}
  pthread_mutex_unlock(&l->core->mutex);if(q.code){r=queue_result(l->core,q);goto done;}}
 r=loading_wait(p,1);if(r.code)goto done;
 pthread_mutex_lock(&l->core->mutex);*out=s->receipt;
 if(p->result.code||s->failed||!s->receipt.complete){r=result(SSX3_NATIVE_GRAPHICS_NATIVE);r.native_result=p->result;l->cleanup_only=1;}
 memset(s,0,sizeof *s);p->slot=NULL;p->submitted=p->acquired=p->released=p->acked=0;memset(&p->result,0,sizeof p->result);pthread_mutex_unlock(&l->core->mutex);loading_remember(l,r);return r;
done:
 pthread_mutex_lock(&l->core->mutex);*out=s->receipt;pthread_mutex_unlock(&l->core->mutex);loading_remember(l,r);return r;
}
ssx3_native_graphics_outcome ssx3_startup_loading_graphics_submit(ssx3_startup_loading_producer *p,const SourceOpcodeFrameRequest *q,struct ssx3_loading_native_receipt *out){
 if(!loading_source(p))return result(SSX3_NATIVE_GRAPHICS_THREAD);if(!q||!out)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 ssx3_startup_loading_graphics *l=p->child;
 if(p->slot)return result(SSX3_NATIVE_GRAPHICS_BUSY);
 /* Invoke only on this genuine SOURCE actor, before immutable publication. */
 if(memcmp(l->binding,&l->binding_snapshot,sizeof l->binding_snapshot)||!l->binding->current(l->binding->opaque,l->binding,q)){
  fprintf(stderr,"SSX3_LOADING_FIRST_REFUSAL stage=submit predicate=source_current actual=0 required=1 target=%08x sequence=%llu\n",q->source.target,(unsigned long long)q->source.sequence);return result(SSX3_NATIVE_GRAPHICS_STATE);}
 pthread_mutex_lock(&l->core->mutex);
#define LOADING_SUBMIT_EQ(a,b) do{uint64_t actual=(uint64_t)(a),required=(uint64_t)(b);if(actual!=required){pthread_mutex_unlock(&l->core->mutex);return loading_refusal("submit",#a,actual,required);}}while(0)
 LOADING_SUBMIT_EQ(l->closing,0);LOADING_SUBMIT_EQ(l->cleanup_only,0);LOADING_SUBMIT_EQ(l->registered,1);LOADING_SUBMIT_EQ(l->next_token==UINT64_MAX,0);
 LOADING_SUBMIT_EQ(q->version,1);LOADING_SUBMIT_EQ(q->profile,1);LOADING_SUBMIT_EQ(q->frame_epoch,l->frame_epoch);LOADING_SUBMIT_EQ(q->color_index,l->current_color);
 LOADING_SUBMIT_EQ(q->expected.resource_generation,l->content.resource_generation);LOADING_SUBMIT_EQ(q->expected.depth_generation,l->content.depth_generation);
 LOADING_SUBMIT_EQ(q->expected.content_epoch,l->content.content_epoch);LOADING_SUBMIT_EQ(q->expected.depth_epoch,l->content.depth_epoch);LOADING_SUBMIT_EQ(q->expected.clear_generation,l->content.clear_generation);LOADING_SUBMIT_EQ(q->expected.draw_generation,l->content.draw_generation);
 for(unsigned n=0;n<2;n++){LOADING_SUBMIT_EQ(q->expected.color_generation[n],l->content.color_generation[n]);LOADING_SUBMIT_EQ(q->expected.color_epoch[n],l->content.color_epoch[n]);LOADING_SUBMIT_EQ(q->expected.color_initialized[n],l->content.color_initialized[n]);}
 LOADING_SUBMIT_EQ(q->expected.depth_initialized,l->content.depth_initialized);LOADING_SUBMIT_EQ(q->expected.uncertain,l->content.uncertain);
#undef LOADING_SUBMIT_EQ
 struct loading_slot *s=&l->slots[l->slot_cursor];if(s->state){pthread_mutex_unlock(&l->core->mutex);return result(SSX3_NATIVE_GRAPHICS_BUSY);}l->slot_cursor=(l->slot_cursor+1)%8;
 memset(s,0,sizeof *s);s->token=l->next_token++;s->request=*q;
 s->envelope=(ssx3_graphics_job_request){.schema=1,.operation=7,.correlation=s->token,.parent_generation=l->registration.factory_generation,.resource_generation=l->registration.resource_generation,.arguments={1,(uint32_t)s->token,(uint32_t)(s->token>>32),q->opcode,q->color_index}};
 s->state=1;p->slot=s;pthread_mutex_unlock(&l->core->mutex);return ssx3_startup_loading_graphics_resume(p,out);
}
ssx3_native_graphics_outcome ssx3_startup_loading_graphics_pump(ssx3_startup_loading_graphics *l,ssx3_native_graphics_progress *out){
 if(!loading_valid(l)||!main_owner(l->core))return result(SSX3_NATIVE_GRAPHICS_THREAD);if(!out)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 ssx3_native_graphics_progress p={0};struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_pump(l->core->window,&p.native);
 if(p.native.gpu.readback_retained){pthread_mutex_lock(&l->core->mutex);struct loading_slot *s=NULL;for(unsigned n=0;n<8;n++)if(l->slots[n].state&&ticket_same(&l->slots[n].ticket,&p.native.gpu.ticket))s=&l->slots[n];
  if(!s||s->request.opcode!=SSX3_LOADING_PRESENT_PREVIOUS||l->present.active){pthread_mutex_unlock(&l->core->mutex);*out=p;return result(SSX3_NATIVE_GRAPHICS_STATE);}
  memset(&l->present,0,sizeof l->present);l->present.active=1;l->present.slot=s;pthread_mutex_unlock(&l->core->mutex);
 }
 if(w.code){*out=p;ssx3_native_graphics_outcome r=window_result(l->core,w);loading_remember(l,r);return r;}
 if(l->present.active&&!l->present.aborted){
  struct loading_slot *s=l->present.slot;struct ssx3_native_gpu_window_state st={0};w=ssx3_host_native_gpu_window_get_state(l->core->window,&st);
  if(!w.code){if(st.window.frame.candidate)w=ssx3_host_native_gpu_window_retry(l->core->window);else if(!st.window.frame.pending_ack)w=ssx3_host_native_gpu_window_present_readback(l->core->window,&s->ticket,&l->present.receipt);}
  if(!w.code){ssx3_native_window_receipt *v=&l->present.receipt;
   if(!v->present_invoked||!v->publication_id||!v->vulkan_present_accepted||!v->vulkan_present_retired||v->source.kind!=SSX3_FRAME_PRESENT_JOB_READBACK||!ticket_same(&v->job_source.ticket,&s->ticket)){*out=p;return result(SSX3_NATIVE_GRAPHICS_STATE);}
   ssx3_native_window_receipt actual=*v;w=ssx3_host_native_gpu_window_acknowledge(l->core->window,v);
   if(!w.code){pthread_mutex_lock(&l->core->mutex);s->present_done=1;s->receipt.effects|=SSX3_LOADING_PRESENT_ACCEPTED|SSX3_LOADING_PRESENT_RETIRED|SSX3_LOADING_WINDOW_ACK;s->receipt.present_publication=actual.publication_id;s->receipt.pacing_frame=actual.pacing.schedule_index;
    s->receipt.pixel_defined=actual.pixel_defined;s->receipt.pixel_oracle_checked=actual.pixel_oracle_checked;l->current_color^=1u;l->present.active=0;pthread_cond_broadcast(&l->core->condition);pthread_mutex_unlock(&l->core->mutex);}
  }
 }
 *out=p;ssx3_native_graphics_outcome r=w.code?window_result(l->core,w):result(SSX3_NATIVE_GRAPHICS_OK);loading_remember(l,r);return r;
}
ssx3_native_graphics_outcome ssx3_startup_loading_graphics_discard(ssx3_startup_loading_graphics *l,uint64_t token){
 if(!loading_valid(l)||!main_owner(l->core))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 pthread_mutex_lock(&l->core->mutex);struct loading_slot *s=loading_find(l,token);pthread_mutex_unlock(&l->core->mutex);if(!s)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 if(!(l->present.active&&l->present.slot==s)){
  struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_loading_discard(l->core->window,&l->registration,token);
  if(w.code)return window_result(l->core,w);
  pthread_mutex_lock(&l->core->mutex);s->failed=1;pthread_cond_broadcast(&l->core->condition);pthread_mutex_unlock(&l->core->mutex);return result(SSX3_NATIVE_GRAPHICS_OK);
 }
 if(l->present.active&&l->present.slot==s){struct ssx3_native_gpu_window_state st={0};struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_get_state(l->core->window,&st);if(w.code)return window_result(l->core,w);
  if(st.window.frame.pending_ack){struct ssx3_native_window_error e={0};w=ssx3_host_native_gpu_window_last_window_error(l->core->window,&e);if(w.code)return window_result(l->core,w);if(e.inner.terminal.kind!=SSX3_VK_PRESENT_TERMINAL_DEVICE_LOST&&e.inner.terminal.kind!=SSX3_VK_PRESENT_TERMINAL_SURFACE_LOST)return result(SSX3_NATIVE_GRAPHICS_BUSY);}
  w=st.window.frame.candidate||st.window.frame.pending_ack?ssx3_host_native_gpu_window_discard(l->core->window):ssx3_host_native_gpu_window_decline_readback(l->core->window,&s->ticket);if(w.code)return window_result(l->core,w);
  pthread_mutex_lock(&l->core->mutex);l->present.active=0;l->present.aborted=1;s->failed=1;pthread_cond_broadcast(&l->core->condition);pthread_mutex_unlock(&l->core->mutex);
 }
 return result(SSX3_NATIVE_GRAPHICS_OK);
}
ssx3_native_graphics_outcome ssx3_startup_loading_graphics_next_epoch(ssx3_startup_loading_producer *p,uint64_t previous,uint64_t *out){
 if(!loading_source(p))return result(SSX3_NATIVE_GRAPHICS_THREAD);if(!out)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);ssx3_startup_loading_graphics *l=p->child;
 if(!l->binding->quiet(l->binding->opaque,l->binding))return result(SSX3_NATIVE_GRAPHICS_STATE);
 pthread_mutex_lock(&l->core->mutex);if(p->slot||l->present.active||l->closing||l->cleanup_only||previous!=l->frame_epoch||previous==UINT64_MAX){pthread_mutex_unlock(&l->core->mutex);return result(SSX3_NATIVE_GRAPHICS_BUSY);}l->frame_epoch++;*out=l->frame_epoch;pthread_mutex_unlock(&l->core->mutex);return result(SSX3_NATIVE_GRAPHICS_OK);
}
ssx3_native_graphics_outcome ssx3_startup_loading_graphics_get_state(ssx3_startup_loading_graphics *l,struct ssx3_loading_graphics_state *out){
 if(!loading_valid(l)||!out)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);if(!main_owner(l->core)&&!(l->producer&&loading_source(l->producer)))return result(SSX3_NATIVE_GRAPHICS_THREAD);
 pthread_mutex_lock(&l->core->mutex);struct ssx3_loading_graphics_state s={.child_generation=l->generation,.frame_epoch=l->frame_epoch,.next_token=l->next_token,.producer_live=l->opening||(l->producer&&!l->producer->closed),.current_color=l->current_color,.closing=l->closing,.cleanup_only=l->cleanup_only,.content=l->content,.first_cause=l->first,.current_cleanup=l->current_cleanup};
 if(l->producer&&l->producer->slot){s.pending=1;s.pending_token=l->producer->slot->token;}*out=s;pthread_mutex_unlock(&l->core->mutex);return result(SSX3_NATIVE_GRAPHICS_OK);
}
ssx3_native_graphics_outcome ssx3_startup_loading_graphics_producer_close(ssx3_startup_loading_producer **out){
 if(!out||!loading_source(*out))return result(SSX3_NATIVE_GRAPHICS_THREAD);ssx3_startup_loading_producer *p=*out;if(p->owner!=out)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);if(p->slot)return result(SSX3_NATIVE_GRAPHICS_BUSY);
 if(!p->child->binding->quiet(p->child->binding->opaque,p->child->binding))return result(SSX3_NATIVE_GRAPHICS_STATE);
 ssx3_graphics_jobs_outcome q=ssx3_host_graphics_jobs_producer_close(&p->endpoint);if(q.code)return queue_result(p->child->core,q);
 pthread_mutex_lock(&p->child->core->mutex);p->closed=1;p->owner=NULL;*out=NULL;pthread_mutex_unlock(&p->child->core->mutex);return result(SSX3_NATIVE_GRAPHICS_OK);
}
ssx3_native_graphics_outcome ssx3_startup_loading_graphics_destroy(ssx3_startup_loading_graphics **out){
 if(!out||!loading_valid(*out)||!main_owner((*out)->core))return result(SSX3_NATIVE_GRAPHICS_THREAD);ssx3_startup_loading_graphics *l=*out;if(l->owner!=out)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 if(l->opening||(l->producer&&!l->producer->closed)||l->present.active)return result(SSX3_NATIVE_GRAPHICS_BUSY);
 for(unsigned n=0;n<8;n++)if(l->slots[n].state)return result(SSX3_NATIVE_GRAPHICS_BUSY);
 l->closing=1;ssx3_native_graphics_outcome r=result(SSX3_NATIVE_GRAPHICS_OK);
 if(l->registered){struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_loading_unregister(l->core->window,&l->registration);if(w.code){r=window_result(l->core,w);goto failed;}l->registered=0;}
 atomic_store_explicit(&l->live,0,memory_order_release);
 for(unsigned n=0;n<2;n++)if(l->materials[n]){struct ssx3_loading_material_outcome m=ssx3_loading_material_native_release(&l->materials[n]);if(m.code){r=result(SSX3_NATIVE_GRAPHICS_NATIVE);r.native_error=m.native_error;goto failed;}}
 for(unsigned n=0;n<3;n++)if(l->resources[n]){struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_resource_release(l->core->window,&l->resources[n]);if(w.code){r=window_result(l->core,w);goto failed;}}
 l->core->loading=NULL;free(l->producer);free(l);*out=NULL;r.release_consumed=1;return r;
failed:
 l->cleanup_only=1;l->current_cleanup=r;loading_remember(l,r);return r;
}

/* Source waits for MAIN to execute the exact typed image operation. Timeout is
 * a real Vulkan outcome, not queue completion: partial texture/transfer owners
 * remain in the caller's slot for the matching finish/release operation. */
int ssx3_startup_native_graphics_bind_targets(ssx3_startup_native_graphics_producer *p,void *context,int (*action)(void *,unsigned,uint32_t,uint32_t))
{
 if(!producer_owner(p)||!context||!action)return EINVAL;
 ssx3_startup_native_graphics *c=p->core;int e=pthread_mutex_lock(&c->mutex);if(e)return e;
 int valid=!p->targets_action||(p->targets_action==action&&p->targets_context==context);
 if(valid){p->targets_context=context;p->targets_action=action;}
 e=pthread_mutex_unlock(&c->mutex);return !valid?EBUSY:e;
}
int ssx3_startup_native_graphics_unbind_targets(ssx3_startup_native_graphics_producer *p,void *context)
{
 if(!producer_owner(p)||!context)return EINVAL;
 ssx3_startup_native_graphics *c=p->core;int e=pthread_mutex_lock(&c->mutex);if(e)return e;
 if(p->targets_context&&p->targets_context!=context)e=EINVAL;
 else if(c->source_requested&&!c->video_terminal&&!c->host_closed&&!c->closing)e=EBUSY;
 else{p->targets_action=NULL;p->targets_context=NULL;}
 int other=pthread_mutex_unlock(&c->mutex);return e?e:other;
}
int ssx3_startup_native_graphics_bind_frame(ssx3_startup_native_graphics_producer *p,struct ssx3_graphics *g,ssx3_native_graphics_outcome (*flush)(struct ssx3_graphics *,unsigned)){
 if(!producer_owner(p)||!g||!flush||(p->frame_owner&&(p->frame_owner!=g||p->frame_flush!=flush)))return 0;
 p->frame_owner=g;p->frame_flush=flush;return 1;
}
int ssx3_startup_native_graphics_unbind_frame(ssx3_startup_native_graphics_producer *p,struct ssx3_graphics *g){
 if(!producer_owner(p)||!g||p->frame_owner!=g||!p->frame_flush)return 0;
 p->frame_owner=NULL;p->frame_flush=NULL;return 1;
}
static ssx3_native_graphics_outcome image_call_profiled(
 ssx3_startup_native_graphics_producer *p, struct ssx3_native_image_call *q,struct image_profile_observation *profile)
{
 if(!producer_owner(p)||!q)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 if(q->operation>SSX3_IMAGE_TARGETS ||
    (q->shadow_count&&(q->operation!=SSX3_IMAGE_BATCH_DRAW||!q->shadows||q->shadow_count>SSX3_VK_SHADOW_PASS_LIMIT||q->shadow_released)) ||
    (q->operation==SSX3_IMAGE_TARGETS&&(!q->targets||q->targets->acquired||q->targets->released||q->targets->switched)) ||
    (q->operation==SSX3_IMAGE_AA_BEGIN&&(!q->color_surface||q->aa_index>=2||(q->aa_mode!=1&&q->aa_mode!=2))) ||
    ((q->operation==SSX3_IMAGE_COPY_COLOR)&&(!q->readback_transfer||!q->color_surface||!q->depth_surface)) ||
    ((q->operation==SSX3_IMAGE_READBACK||q->operation==SSX3_IMAGE_READBACK_FINISH||q->operation==SSX3_IMAGE_READBACK_CLOSE)&&(!q->readback_transfer||!q->color_surface)) ||
    ((q->operation==SSX3_IMAGE_FRAME_BEGIN||q->operation==SSX3_IMAGE_FRAME_ABORT)&&!q->frame_slot) ||
    ((q->operation<=SSX3_IMAGE_LEVEL||q->operation==SSX3_IMAGE_ADOPT_DEFAULT||q->operation==SSX3_IMAGE_UPDATE_LEVEL) && !q->texture_slot) ||
    (q->operation==SSX3_IMAGE_UPDATE_LEVEL&&(!*q->texture_slot||!q->upload_levels)) ||
    ((q->operation==SSX3_IMAGE_LEVEL||q->operation==SSX3_IMAGE_SURFACE_RELEASE||q->operation==SSX3_IMAGE_SURFACE_RETAIN||q->operation==SSX3_IMAGE_SURFACE_INFO)&&!q->surface_slot) ||
    ((q->operation==SSX3_IMAGE_CLEAR_BEGIN||q->operation==SSX3_IMAGE_CLEAR_FINISH||q->operation==SSX3_IMAGE_CLEAR_CLOSE)&&!q->clear_work))
  return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 ssx3_startup_native_graphics *c=p->core;
 int had_texture=q->texture_slot&&*q->texture_slot;
 int had_surface=q->surface_slot&&*q->surface_slot;
 memset(&q->native_error,0,sizeof q->native_error);q->status=SSX3_VK_NOT_READY;
 int cleanup=ssx3_native_image_operation_is_cleanup(q->operation);
 int e=pthread_mutex_lock(&c->mutex);if(e)return posix_error(e);
 /* Retaining an existing object is needed to finish ownership transfers
  * already in progress during close; it does not admit a new image. */
 if(c->host_closed&&((q->operation==SSX3_IMAGE_RETAIN&&had_texture)||
    (q->operation==SSX3_IMAGE_SURFACE_RETAIN&&had_surface)))cleanup=1;
 if(!c->runtime_mode||!c->window||(p->op.active||p->draw_active)||c->display_query.pending||
    (!cleanup&&(c->closing||c->stopping||c->cleanup_only||p->fault||!p->resource||
      c->native_image_refs==UINT64_MAX))){
  pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_BUSY);
 }
 if(c->host_closed&&!cleanup){pthread_mutex_unlock(&c->mutex);return host_closed();}
 pthread_mutex_unlock(&c->mutex);
 if(p->frame_owner&&q->operation!=SSX3_IMAGE_BATCH_DRAW&&q->operation!=SSX3_IMAGE_BATCH_CLOSE&&q->operation!=SSX3_IMAGE_TARGETS&&
    (p->frame_batch_pending||(q->operation!=SSX3_IMAGE_RETAIN&&q->operation!=SSX3_IMAGE_SURFACE_RETAIN&&q->operation!=SSX3_IMAGE_SURFACE_INFO))){ssx3_native_graphics_outcome flush=p->frame_flush(p->frame_owner,cleanup);if(flush.code)return flush;}
 e=pthread_mutex_lock(&c->mutex);if(e)return posix_error(e);
 if(!c->runtime_mode||!c->window||(p->op.active||p->draw_active)||c->display_query.pending||
    (!cleanup&&(c->closing||c->stopping||c->cleanup_only||p->fault||!p->resource||c->native_image_refs==UINT64_MAX))){
  pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_BUSY);
 }
 if(c->host_closed&&!cleanup){pthread_mutex_unlock(&c->mutex);return host_closed();}
 if(q->shadow_count>c->native_image_refs){pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_STATE);}
 if(q->operation==SSX3_IMAGE_TARGETS&&(c->native_image_refs>UINT64_MAX-2||
    c->native_image_refs<(uint64_t)!!q->targets->previous_color+!!q->targets->previous_depth)){
  pthread_mutex_unlock(&c->mutex);return result(SSX3_NATIVE_GRAPHICS_STATE);
 }
 if(q->operation==SSX3_IMAGE_BATCH_DRAW&&q->batch_overlap)
  q->batch_overlap=atomic_load_explicit(&c->frame_limit,memory_order_acquire)>60&&!c->display_enabled&&!c->closing&&!c->video_resize_gate&&!c->video_resize_wanted;
 q->back_index=p->color;
 profile->source_start=ssx3_frame_profile_now();profile->transported=1;
 memset(&c->display_query,0,sizeof c->display_query);request_enqueued_locked(c);
 c->display_query.native_image=q;pthread_cond_broadcast(&c->condition);
 int wait_error=0;
 while(!c->display_query.done){
  e=pthread_cond_wait(&c->condition,&c->mutex);
  if(e){
   if(!wait_error)wait_error=e;
   /* MAIN still owns the borrowed request. Keep the rendezvous alive until
    * it really returns, then report the first native wait failure. */
   pthread_mutex_unlock(&c->mutex);sched_yield();pthread_mutex_lock(&c->mutex);
  }
 }
 ssx3_native_graphics_outcome outcome=c->display_query.outcome;
 profile->main_start=c->display_query.image_profile.main_start;profile->main_end=c->display_query.image_profile.main_end;
 profile->main_called=c->display_query.image_profile.main_called;profile->main_status=c->display_query.image_profile.main_status;
 if(q->operation==SSX3_IMAGE_BATCH_DRAW||q->operation==SSX3_IMAGE_BATCH_CLOSE)p->frame_batch_pending=q->batch_pending;
 if ((q->operation==SSX3_IMAGE_CREATE||q->operation==SSX3_IMAGE_ADOPT_DEFAULT) &&
     !had_texture && q->texture_slot && *q->texture_slot) ++c->native_image_refs;
 if ((q->operation==SSX3_IMAGE_RETAIN||q->operation==SSX3_IMAGE_SURFACE_RETAIN) && !q->status) ++c->native_image_refs;
 if(q->shadow_count)c->native_image_refs-=q->shadow_released;
 if(q->operation==SSX3_IMAGE_TARGETS)c->native_image_refs+=q->targets->acquired;
 if(q->operation==SSX3_IMAGE_TARGETS)c->native_image_refs-=q->targets->released;
 if (q->operation==SSX3_IMAGE_LEVEL && !had_surface && q->surface_slot && *q->surface_slot) ++c->native_image_refs;
 if (q->operation==SSX3_IMAGE_RELEASE && had_texture && !*q->texture_slot) --c->native_image_refs;
 if (q->operation==SSX3_IMAGE_SURFACE_RELEASE && had_surface && !*q->surface_slot) --c->native_image_refs;
 memset(&c->display_query,0,sizeof c->display_query);pthread_mutex_unlock(&c->mutex);
 profile->source_end=ssx3_frame_profile_now();
 return wait_error?posix_error(wait_error):outcome;
}

ssx3_native_graphics_outcome ssx3_startup_native_graphics_display_enable(ssx3_startup_native_graphics *c){
 if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);if(c->cleanup_only||!c->window)return result(SSX3_NATIVE_GRAPHICS_STATE);
 struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_display_enable(c->window);
 if(!w.code){pthread_mutex_lock(&c->mutex);c->display_enabled=1;pthread_mutex_unlock(&c->mutex);}
 return w.code?window_result(c,w):result(SSX3_NATIVE_GRAPHICS_OK);
}
ssx3_native_graphics_outcome ssx3_startup_native_graphics_display_pump(ssx3_startup_native_graphics *c){
 if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);if(c->cleanup_only||!c->window)return result(SSX3_NATIVE_GRAPHICS_STATE);
 if(c->video_terminal)return host_closed();
 if(c->video_resize_gate&&!c->closing){struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_display_drain(c->window);return w.code?window_result(c,w):result(SSX3_NATIVE_GRAPHICS_OK);}
 if(c->direct_service_turn){
  unsigned owned=0;struct ssx3_native_gpu_window_outcome q=ssx3_host_native_gpu_window_display_command_owned(c->window,&owned);
  if(q.code)return window_result(c,q);
  /* An already submitted replay still owns its real completion. Only defer
   * a new replay; Source is then allowed to publish its next native request
   * through the existing condition-variable wake, with no fabricated ACK. */
  if(!owned)return result(SSX3_NATIVE_GRAPHICS_OK);
 }
 struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_display_pump(c->window);return w.code?window_result(c,w):result(SSX3_NATIVE_GRAPHICS_OK);
}

static void video_quality_publish(ssx3_startup_native_graphics *c,const struct ssx3_host_video_quality *q)
{atomic_store_explicit(&c->texture_quality,q->anisotropy|(((uint32_t)q->mip_bias_quarters&255u)<<8)|((uint32_t)q->terrain_detail<<16)|((uint32_t)q->antialiasing<<24),memory_order_release);}
void ssx3_startup_native_graphics_texture_quality(const ssx3_startup_native_graphics_producer *p,struct ssx3_host_video_quality *q)
{
 *q=ssx3_host_video_quality_defaults();
 if(!p||!p->core)return;
 uint32_t packed=atomic_load_explicit(&p->core->texture_quality,memory_order_acquire);
 q->anisotropy=packed&31u;q->mip_bias_quarters=(int32_t)((packed>>8)&255u);
 if(q->mip_bias_quarters>=128)q->mip_bias_quarters-=256;
 q->terrain_detail=(enum ssx3_host_terrain_detail)((packed>>16)&255u);
 q->antialiasing=(enum ssx3_host_antialiasing)((packed>>24)&255u);
}
int ssx3_startup_native_graphics_video_observe(void *context,struct ssx3_host_video_observation *out)
{
 ssx3_startup_native_graphics *c=context;
 if(!c||!out)return EINVAL;if(!main_owner(c))return EPERM;
 if(c->video_terminal||c->host_closed||c->closing){memset(out,0,sizeof *out);out->closing=1;return 0;}
 if(!c->window||c->cleanup_only)return ECANCELED;
 int error=ssx3_host_native_gpu_window_video_observe(c->window,out);
 if(!error&&!out->resize_pending){
  video_quality_publish(c,&out->current.quality);
  atomic_store_explicit(&c->frame_limit,out->current.frame_limit,memory_order_release);
 }
 if(!error&&c->source_phase>=2&&c->video_resize_wanted)out->resize_pending=1;
 if(!error){int e=pthread_mutex_lock(&c->mutex);if(e)return e;out->render_ready=c->producer&&c->producer->targets_action;pthread_mutex_unlock(&c->mutex);}
 if(!error&&c->video_terminal)out->closing=1;
 if(!error&&out->closing)video_terminal_handoff(c);
 else if(!error&&c->video_resize_gate&&!out->resize_pending)video_gate_release(c);
 else if(error){struct ssx3_native_window_error detail={0};
  struct ssx3_native_gpu_window_outcome q=ssx3_host_native_gpu_window_last_window_error(c->window,&detail);
  if(!q.code&&detail.inner.terminal.kind!=SSX3_VK_PRESENT_TERMINAL_NONE)video_terminal_handoff(c);}
 return error;
}
static int video_request_equal(const struct ssx3_host_video_preferences *a,const struct ssx3_host_video_preferences *b)
{
 return a->physics_hz==b->physics_hz&&a->frame_limit==b->frame_limit&&ssx3_host_video_quality_equal(&a->quality,&b->quality)&&a->version==b->version&&a->width==b->width&&a->height==b->height&&a->aspect==b->aspect&&a->render_width==b->render_width&&a->render_height==b->render_height&&a->mode==b->mode&&a->presentation==b->presentation&&
  a->refresh==b->refresh&&a->format==b->format&&a->display.name_hash==b->display.name_hash&&
  !strncmp(a->display.name,b->display.name,sizeof a->display.name)&&a->display.x==b->display.x&&
  a->display.y==b->display.y&&a->display.width==b->display.width&&a->display.height==b->display.height&&a->display.ordinal==b->display.ordinal&&
  a->window_x==b->window_x&&a->window_y==b->window_y&&a->window_width==b->window_width&&
  a->window_height==b->window_height&&a->window_positioned==b->window_positioned;
}
static int source_command(ssx3_startup_native_graphics *c,unsigned action,uint32_t w,uint32_t h)
{
 int e=pthread_mutex_lock(&c->mutex);if(e)return e;
 if(!c->source_command){c->source_command=action;c->source_command_width=w;c->source_command_height=h;c->source_command_done=0;
  atomic_store_explicit(&c->source_dispatch,1,memory_order_release);pthread_cond_broadcast(&c->condition);pthread_mutex_unlock(&c->mutex);return EAGAIN;}
 if(c->source_command!=action||c->source_command_width!=w||c->source_command_height!=h){pthread_mutex_unlock(&c->mutex);return EINVAL;}
 if(!c->source_command_done){pthread_mutex_unlock(&c->mutex);return EAGAIN;}
 e=c->source_result;c->source_command=c->source_command_done=0;
 pthread_mutex_unlock(&c->mutex);return e;
}
static int source_terminal(ssx3_startup_native_graphics *c)
{
 struct ssx3_native_gpu_window_state state={0};
 struct ssx3_native_gpu_window_outcome query=ssx3_host_native_gpu_window_get_state(c->window,&state);
 if(!query.code&&(state.service.device_lost||state.service.resource_device_lost||state.closing||state.window.closing||state.window.frame.closing||state.window.events.close_requested)){
  video_terminal_handoff(c);return 1;
 }
 struct ssx3_native_window_error detail={0};
 struct ssx3_native_gpu_window_outcome error=ssx3_host_native_gpu_window_last_window_error(c->window,&detail);
 if(!error.code&&detail.inner.terminal.kind!=SSX3_VK_PRESENT_TERMINAL_NONE){video_terminal_handoff(c);return 1;}
 return 0;
}
static int source_native_error(ssx3_startup_native_graphics *c,struct ssx3_native_gpu_window_outcome o)
{
 if(!o.code)return 0;
 if(o.service.factory.backend_status==SSX3_GPU_GL_DEVICE_LOST){video_terminal_handoff(c);return ENODEV;}
 if(source_terminal(c))return ENODEV;
 if(o.code==SSX3_NATIVE_GPU_WINDOW_BUSY||o.service.code==SSX3_GRAPHICS_SERVICE_BUSY||o.service.factory.code==SSX3_HOST_GRAPHICS_BUSY||
    o.service.factory.backend_status==SSX3_GPU_GL_BUSY||o.service.factory.backend_status==SSX3_GPU_GL_TIMEOUT)return EAGAIN;
 return o.service.factory.code==SSX3_HOST_GRAPHICS_NOMEM?ENOMEM:EIO;
}
static int source_plan(ssx3_startup_native_graphics *c,struct ssx3_host_graphics_configuration *q)
{
 uint32_t w,h;int e=ssx3_host_video_render_extent(&c->video_request,&w,&h);if(e)return e;
 unsigned samples=c->video_request.quality.antialiasing==SSX3_HOST_AA_MSAA_2X?2u:c->video_request.quality.antialiasing==SSX3_HOST_AA_MSAA_4X?4u:1u;
 *q=(struct ssx3_host_graphics_configuration){w,h,VK_FORMAT_R8G8B8A8_UNORM,VK_FORMAT_D32_SFLOAT_S8_UINT,(VkSampleCountFlagBits)samples};return 0;
}
static int source_select(ssx3_startup_native_graphics *c,unsigned old)
{
 struct ssx3_host_graphics_configuration q;int e=source_plan(c,&q);if(e)return e;
 e=source_native_error(c,ssx3_host_native_gpu_window_source_change(c->window,&q,old?SSX3_GRAPHICS_SOURCE_SELECT_OLD:SSX3_GRAPHICS_SOURCE_SELECT_NEW,&c->source_receipt));if(e)return e;
 const struct ssx3_host_graphics_resource_info *r=&c->source_receipt.current;
 if(!r->ready||!r->resource_generation)return EIO;
 e=pthread_mutex_lock(&c->mutex);if(e)return e;c->producer->resource=r->resource_generation;
 pthread_mutex_unlock(&c->mutex);
 unsigned scale=old?c->source_old_scale:c->video_request.quality.antialiasing==SSX3_HOST_AA_SSAA_2X?2u:1u;
 e=ssx3_host_native_gpu_window_source_configuration(c->window,r->plan.config.width,r->plan.config.height,scale,(unsigned)r->plan.config.samples);
 if(e)return e;
 e=pthread_mutex_lock(&c->mutex);if(e)return e;
 c->options.native.service.factory.surface_width=r->plan.config.width;c->options.native.service.factory.surface_height=r->plan.config.height;
 c->source_scale=scale;c->source_samples=(unsigned)r->plan.config.samples;
 return pthread_mutex_unlock(&c->mutex);
}
static int source_step(ssx3_startup_native_graphics *c)
{
 if(c->source_phase==1){
  if(!atomic_load_explicit(&c->source_parked,memory_order_acquire))return EAGAIN;
  struct ssx3_native_gpu_window_state state={0};
  int pending=source_native_error(c,ssx3_host_native_gpu_window_get_state(c->window,&state));
  if(pending)return pending;
  if(state.window.frame.resize_pending)return EAGAIN;
  int e=pthread_mutex_lock(&c->mutex);if(e)return e;
  int busy=!c->producer||!c->producer->targets_action||c->opening||c->stopping||c->loading||c->display_query.pending||c->present.active||c->producer->op.active||c->producer->draw_active;
  if(!busy){c->video_resize_gate=1;c->source_old_width=c->options.native.service.factory.surface_width;c->source_old_height=c->options.native.service.factory.surface_height;c->source_old_scale=c->source_scale;c->source_phase=11;}
  pthread_mutex_unlock(&c->mutex);if(busy)return EAGAIN;
 }
 struct ssx3_host_graphics_configuration q;int e=source_plan(c,&q);if(e)return e;
 if(c->source_phase==11){
  e=ssx3_host_native_gpu_window_source_quiesce(c->window);
  if(e==EAGAIN||e==EBUSY)return EAGAIN;
  if(e){if(source_terminal(c))return ENODEV;c->source_error=e;c->source_phase=7;return e;}
  c->source_phase=12;
 }
 if(c->source_phase==12){
  e=source_command(c,SSX3_NATIVE_TARGETS_DISPOSE_AA,0,0);
  if(e==EAGAIN||e==EBUSY)return EAGAIN;
  if(e){if(c->video_terminal||source_terminal(c))return ENODEV;c->source_error=e;c->source_phase=7;return e;}
  c->source_phase=2;
 }
 if(c->source_phase==2){
  e=source_native_error(c,ssx3_host_native_gpu_window_source_change(c->window,&q,SSX3_GRAPHICS_SOURCE_PREPARE,&c->source_receipt));
  if(e==EAGAIN||e==EBUSY)return EAGAIN;
  if(c->video_terminal)return e?e:ENODEV;
  if(e){c->source_error=e;c->source_phase=6;}else if(!c->source_receipt.ready)return EAGAIN;else c->source_phase=3;
 }
 if(c->source_phase==3||c->source_phase==8){
  unsigned rollback=c->source_phase==8;e=source_command(c,SSX3_NATIVE_TARGETS_DETACH,0,0);
  if(e==EAGAIN||e==EBUSY)return EAGAIN;
  if(e){if(c->video_terminal||source_terminal(c))return ENODEV;if(!c->source_error)c->source_error=e;c->source_phase=8;return EAGAIN;}
  c->source_phase=rollback?9:4;
 }
 if(c->source_phase==4||c->source_phase==9){
  unsigned rollback=c->source_phase==9;e=source_select(c,rollback);
  if(e==EAGAIN||e==EBUSY)return EAGAIN;
  if(e){if(c->video_terminal||source_terminal(c))return ENODEV;if(!c->source_error)c->source_error=e;c->source_phase=9;return EAGAIN;}
  c->source_phase=rollback?10:5;
 }
 if(c->source_phase==5||c->source_phase==10){
  unsigned rollback=c->source_phase==10;
  uint32_t w=rollback?c->source_old_width:q.width,h=rollback?c->source_old_height:q.height;
  e=source_command(c,SSX3_NATIVE_TARGETS_ATTACH,w,h);
  if(e==EAGAIN||e==EBUSY)return EAGAIN;
  if(e){if(c->video_terminal||source_terminal(c))return ENODEV;if(!c->source_error)c->source_error=e;c->source_phase=8;return EAGAIN;}
  c->source_phase=6;
 }
 if(c->source_phase==6){
  e=source_native_error(c,ssx3_host_native_gpu_window_source_change(c->window,&q,SSX3_GRAPHICS_SOURCE_FINISH,&c->source_receipt));if(e)return e==EBUSY?EAGAIN:e;
  c->source_phase=7;
 }
 return c->source_phase==7?c->source_error:EAGAIN;
}
int ssx3_startup_native_graphics_video_apply(void *context,const struct ssx3_host_video_preferences *request,unsigned *restored)
{
 ssx3_startup_native_graphics *c=context;
 if(!c||!request||!restored)return EINVAL;if(!main_owner(c))return EPERM;
 *restored=0;
 int request_error=ssx3_host_video_preferences_validate(request);if(request_error)return request_error;
 uint32_t render_width,render_height;int extent_error=ssx3_host_video_render_extent(request,&render_width,&render_height);if(extent_error)return extent_error;
 if(!c->window||c->closing||c->cleanup_only||c->video_terminal){video_gate_release(c);return ECANCELED;}
 if(c->video_resize_wanted&&!video_request_equal(&c->video_request,request))return video_apply_wait(c,EBUSY);
 if(!c->video_resize_wanted){
  int e=pthread_mutex_lock(&c->mutex);if(e)return e;c->video_request=*request;c->video_resize_wanted=1;
  unsigned scale=request->quality.antialiasing==SSX3_HOST_AA_SSAA_2X?2u:1u;
  unsigned samples=request->quality.antialiasing==SSX3_HOST_AA_MSAA_2X?2u:request->quality.antialiasing==SSX3_HOST_AA_MSAA_4X?4u:1u;
  if(samples!=c->source_samples||render_width!=c->options.native.service.factory.surface_width||render_height!=c->options.native.service.factory.surface_height||scale!=c->source_scale){c->source_requested=1;c->source_phase=1;}
  pthread_mutex_unlock(&c->mutex);
 }
 if(c->source_phase){int e=source_step(c);if(e){if(c->source_phase==7)video_gate_release(c);return video_apply_wait(c,e);}}
 if(!c->video_resize_gate){
  int e=pthread_mutex_lock(&c->mutex);if(e)return e;
  c->video_resize_wanted=1;c->video_request=*request;
  int busy=c->opening||c->stopping||c->loading||c->display_query.pending||c->present.active||
   (c->producer&&(c->producer->op.active||c->producer->draw_active));
  if(!busy)c->video_resize_gate=1;
  e=pthread_mutex_unlock(&c->mutex);if(e)return e;if(busy)return video_apply_wait(c,EAGAIN);
 }
 int error=ssx3_host_native_gpu_window_video_apply(c->window,request,restored);
 if(!error){if(!*restored){
  video_quality_publish(c,&request->quality);
  atomic_store_explicit(&c->frame_limit,request->frame_limit,memory_order_release);
 }video_gate_release(c);return 0;}
 struct ssx3_native_gpu_window_state state={0};
 struct ssx3_native_gpu_window_outcome query=ssx3_host_native_gpu_window_get_state(c->window,&state);
 if(!query.code&&(state.closing||state.window.closing||state.window.frame.closing||state.window.events.close_requested)){
  video_terminal_handoff(c);return error;
 }
 if(query.code){struct ssx3_native_window_error detail={0};
  struct ssx3_native_gpu_window_outcome q=ssx3_host_native_gpu_window_last_window_error(c->window,&detail);
  if(!q.code&&detail.inner.terminal.kind!=SSX3_VK_PRESENT_TERMINAL_NONE){video_terminal_handoff(c);return error;}}
 if(!query.code&&(!state.window.frame.resize_pending||state.window.frame.resize_observed)){
  if(error==EAGAIN||error==EBUSY)video_gate_unreserve(c);else video_gate_release(c);
 }
 return video_apply_wait(c,error);
}
int ssx3_startup_native_graphics_video_capabilities(void *context,struct ssx3_host_video_capabilities *out)
{
 ssx3_startup_native_graphics *c=context;
 if(!c||!out)return EINVAL;if(!main_owner(c))return EPERM;
 if(!c->window||c->closing||c->cleanup_only||c->video_terminal)return ECANCELED;
 return ssx3_host_native_gpu_window_video_capabilities(c->window,out);
}
int ssx3_startup_native_graphics_video_cancel_wait(void *context)
{
 ssx3_startup_native_graphics *c=context;if(!c)return EINVAL;if(!main_owner(c))return EPERM;
 int e=pthread_mutex_lock(&c->mutex);if(e)return e;
 if(c->video_resize_gate){pthread_mutex_unlock(&c->mutex);return EBUSY;}
 c->video_resize_wanted=0;c->source_requested=0;c->source_phase=0;c->source_command=c->source_command_done=0;c->video_wait_started=c->video_wait_last=0;
 pthread_cond_broadcast(&c->condition);
 return pthread_mutex_unlock(&c->mutex);
}

ssx3_native_graphics_outcome ssx3_startup_native_graphics_display_stop(ssx3_startup_native_graphics *c){
 if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);if(!c->window)return result(SSX3_NATIVE_GRAPHICS_OK);
 struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_display_stop(c->window);
 if(!w.code){pthread_mutex_lock(&c->mutex);c->display_enabled=0;pthread_mutex_unlock(&c->mutex);}
 return w.code?window_result(c,w):result(SSX3_NATIVE_GRAPHICS_OK);
}

ssx3_native_graphics_outcome ssx3_startup_native_graphics_display_command_owned(ssx3_startup_native_graphics *c,unsigned *out){
 if(!main_owner(c))return result(SSX3_NATIVE_GRAPHICS_THREAD);if(!c->window||!out)return result(SSX3_NATIVE_GRAPHICS_ARGUMENT);
 struct ssx3_native_gpu_window_outcome w=ssx3_host_native_gpu_window_display_command_owned(c->window,out);return w.code?window_result(c,w):result(SSX3_NATIVE_GRAPHICS_OK);
}

int ssx3_startup_native_graphics_display_active(const ssx3_startup_native_graphics_producer *p){
 if(!producer_owner(p))return 0;
 ssx3_startup_native_graphics *c=p->core;
 pthread_mutex_lock(&c->mutex);
 int enabled=c->display_enabled!=0;
 pthread_mutex_unlock(&c->mutex);
 return enabled;
}

ssx3_native_graphics_outcome ssx3_startup_native_graphics_image_call(
 ssx3_startup_native_graphics_producer *p,struct ssx3_native_image_call *q)
{
 struct image_profile_observation observation={0};
 int collect=ssx3_frame_profile_enabled()&&producer_owner(p)&&q&&(unsigned)q->operation<=SSX3_IMAGE_TARGETS;
 unsigned operation=collect?(unsigned)q->operation:0;
 ssx3_native_graphics_outcome outcome=image_call_profiled(p,q,&observation);
 if(collect){
  struct image_profile_totals *t=&p->image_profile[operation];
  unsigned sv=ssx3_frame_profile_valid(observation.source_start,observation.source_end);
  unsigned mv=ssx3_frame_profile_valid(observation.main_start,observation.main_end);
  t->source_calls=ssx3_frame_profile_sum(t->source_calls,1);
  if(sv&1){t->source_wall_valid=ssx3_frame_profile_sum(t->source_wall_valid,1);t->source_wall_ns=ssx3_frame_profile_sum(t->source_wall_ns,ssx3_frame_profile_delta(observation.source_start.wall_ns,observation.source_end.wall_ns));}
  if(sv&2){t->source_cpu_valid=ssx3_frame_profile_sum(t->source_cpu_valid,1);t->source_cpu_ns=ssx3_frame_profile_sum(t->source_cpu_ns,ssx3_frame_profile_delta(observation.source_start.cpu_ns,observation.source_end.cpu_ns));}
  if(observation.main_called){t->main_calls=ssx3_frame_profile_sum(t->main_calls,1);
   if(mv&1){t->main_wall_valid=ssx3_frame_profile_sum(t->main_wall_valid,1);t->main_wall_ns=ssx3_frame_profile_sum(t->main_wall_ns,ssx3_frame_profile_delta(observation.main_start.wall_ns,observation.main_end.wall_ns));}
   if(mv&2){t->main_cpu_valid=ssx3_frame_profile_sum(t->main_cpu_valid,1);t->main_cpu_ns=ssx3_frame_profile_sum(t->main_cpu_ns,ssx3_frame_profile_delta(observation.main_start.cpu_ns,observation.main_end.cpu_ns));}
   if(observation.main_status)t->main_status_nonzero=ssx3_frame_profile_sum(t->main_status_nonzero,1);
  }
  if(observation.transported&&q->status)t->status_nonzero=ssx3_frame_profile_sum(t->status_nonzero,1);
  if(outcome.code)t->transport_errors=ssx3_frame_profile_sum(t->transport_errors,1);
  if(observation.transported&&operation==SSX3_IMAGE_BATCH_DRAW)t->packets=ssx3_frame_profile_sum(t->packets,q->batch_count);
 }
 return outcome;
}
void ssx3_startup_native_graphics_profile_snapshot(ssx3_startup_native_graphics_producer *p,const void *renderer,uint32_t cycle)
{
 if(!ssx3_frame_profile_enabled()||!producer_owner(p))return;
 struct ssx3_frame_profile_stamp now=ssx3_frame_profile_now();
 for(unsigned i=0;i<=SSX3_IMAGE_TARGETS;i++){
  struct image_profile_totals *t=&p->image_profile[i];if(t->source_calls==t->reported_calls)continue;
  ssx3_frame_profile_log("NATIVE_IMAGE_TOTALS core=%llu core_generation=%llu factory=%llu renderer=%llu cycle=%u operation=%u monotonic_ns=%llu source_calls=%llu source_wall_valid=%llu source_cpu_valid=%llu source_wall_ns=%llu source_cpu_ns=%llu main_calls=%llu main_wall_valid=%llu main_cpu_valid=%llu main_wall_ns=%llu main_cpu_ns=%llu status_nonzero=%llu transport_errors=%llu main_status_nonzero=%llu packets=%llu\n",
   (unsigned long long)(uintptr_t)p->core,(unsigned long long)p->core->generation,(unsigned long long)p->factory,(unsigned long long)(uintptr_t)renderer,cycle,i,(unsigned long long)now.wall_ns,
   (unsigned long long)t->source_calls,(unsigned long long)t->source_wall_valid,(unsigned long long)t->source_cpu_valid,(unsigned long long)t->source_wall_ns,(unsigned long long)t->source_cpu_ns,
   (unsigned long long)t->main_calls,(unsigned long long)t->main_wall_valid,(unsigned long long)t->main_cpu_valid,(unsigned long long)t->main_wall_ns,(unsigned long long)t->main_cpu_ns,
   (unsigned long long)t->status_nonzero,(unsigned long long)t->transport_errors,(unsigned long long)t->main_status_nonzero,(unsigned long long)t->packets);
  t->reported_calls=t->source_calls;
 }
}
