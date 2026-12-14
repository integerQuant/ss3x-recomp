#include "native_renderer_numeric.h"
#include "startup_native_graphics.h"
#include "gpu_vulkan_runtime_draw.h"
#include "runtime_sdk_device_worker.h"
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <stdatomic.h>
#include <errno.h>
enum {OPEN=1,CREATE,CLEAR,PRESENT,DESTROY,RESUME,CLOSE,QUERY,BIND_CLOCK,WAIT_CLOCK,QUERY_DISPLAY,RESET,RESOURCE_RETIRE,RESOURCE_CREATE,BLANK,GAMMA,IMPORT,TEXTURE,DRAW,DRAW_DISCARD,DRAW_READBACK,DRAW_FLUSH,DRAW_VECTOR};
struct ssx3_sdk_device_worker {
 ssx3_sdk_device_worker **slot;ssx3_startup_native_graphics *core;
 ssx3_startup_native_graphics_producer *producer;pthread_mutex_t mutex;pthread_cond_t changed;
 pthread_t thread,pending_actor;unsigned mutex_live,cond_live,thread_live,started,busy,command,exited,pending,pending_kind;
 struct ssx3_host_graphics_configuration create;ssx3_native_graphics_clear clear;uint32_t flags;uint64_t actual_factory,actual_resource;uint32_t actual_color,actual_digital;
 ssx3_native_graphics_outcome native;ssx3_native_graphics_receipt receipt;
 struct ssx3_texture_request texture;uint64_t texture_factory,texture_serial;
 struct ssx3_vk_runtime_draw_request draw;float *draw_vertices;void *draw_rgba,*draw_depth;size_t draw_bytes;uint64_t draw_factory,draw_resource;uint32_t draw_color,draw_stage;
 unsigned char *import_bytes;size_t import_size;uint64_t import_factory,import_resource;uint32_t import_color;
 struct ssx3_native_gpu_window_state display_state;unsigned char gamma_bytes[768];unsigned gamma_apply,gamma_match;
 ssx3_host_clock_alarm **clock_slot;unsigned clock_bound;ssx3_frame_clock_outcome clock_result;
 ssx3_sdk_device_mutation_guard shadow_guard;void *shadow_guard_opaque;_Atomic unsigned shadow_guard_users;
 ssx3_sdk_readback_stage *staged_ticket;
 const void *packet_reservation;uint64_t packet_serial;const struct ssx3_sdk_draw_packet *packet_vector;unsigned packet_count;
};
static ssx3_sdk_device_outcome out(ssx3_sdk_device_code c,int e){ssx3_sdk_device_outcome r={0};r.code=c;r.native_error=e;return r;}
static void lock(ssx3_sdk_device_worker*w){if(pthread_mutex_lock(&w->mutex))abort();}
static void unlock(ssx3_sdk_device_worker*w){if(pthread_mutex_unlock(&w->mutex))abort();}
static void texture_changed(ssx3_sdk_device_worker*w){if(w->texture_serial){if(w->texture_serial==UINT64_MAX)w->texture_serial=0;else ++w->texture_serial;}}
static void signal_all(ssx3_sdk_device_worker*w){if(pthread_cond_broadcast(&w->changed))abort();}
static void wait_cond(ssx3_sdk_device_worker*w){if(pthread_cond_wait(&w->changed,&w->mutex))abort();}
static ssx3_sdk_device_outcome snapshot(ssx3_sdk_device_worker*w){
 ssx3_sdk_device_outcome r=out(w->native.code?SSX3_SDK_DEVICE_NATIVE:SSX3_SDK_DEVICE_OK,0);
 r.native=w->native;r.receipt=w->receipt;r.clock=w->clock_result;r.pending=w->pending;return r;
}
static void *worker_main(void *p){
 ssx3_sdk_device_worker*w=p;
 ssx3_native_graphics_outcome n={0};
 if(!ssx3_native_numeric_thread_init()){n.code=SSX3_NATIVE_GRAPHICS_NATIVE;n.native_error=EIO;}
 else n=ssx3_startup_native_graphics_producer_open(w->core,&w->producer);
 lock(w);w->native=n;w->started=1;if(n.code)w->exited=1;signal_all(w);
 if(w->exited){unlock(w);return NULL;}
 for(;;){
  while(!w->command)wait_cond(w);unsigned cmd=w->command;w->command=0;unlock(w);
  if(cmd!=BIND_CLOCK&&cmd!=WAIT_CLOCK&&cmd!=CLOSE)memset(&w->clock_result,0,sizeof w->clock_result);
  switch(cmd){
   case DRAW_VECTOR:n=ssx3_startup_native_graphics_draw_vector(w->producer,w->draw_factory,w->draw_resource,w->draw_color,w->draw_stage,w->packet_vector,w->packet_count);break;
   case DRAW_FLUSH:n=ssx3_startup_native_graphics_draw_runtime(w->producer,w->draw_factory,w->draw_resource,w->draw_color,w->draw_stage,NULL,3);break;
   case DRAW_READBACK:n=ssx3_startup_native_graphics_draw_readback(w->producer,w->draw_factory,w->draw_resource,w->draw_color,w->draw_rgba,w->draw_depth,w->draw_bytes);break;
   case DRAW_DISCARD:n=ssx3_startup_native_graphics_draw_runtime(w->producer,w->draw_factory,w->draw_resource,w->draw_color,w->draw_stage,NULL,2);break;
   case DRAW:n=ssx3_startup_native_graphics_draw_runtime(w->producer,w->draw_factory,w->draw_resource,w->draw_color,w->draw_stage,&w->draw,0);break;
   case TEXTURE:n=ssx3_startup_native_graphics_texture(w->producer,w->texture_factory,&w->texture);break;
   case IMPORT:n=ssx3_startup_native_graphics_import_initial(w->producer,w->import_factory,
     w->import_resource,w->import_color,w->import_bytes,w->import_size);break;
   case GAMMA:n=ssx3_startup_native_graphics_gamma_runtime(w->producer,w->gamma_bytes,w->gamma_apply,&w->gamma_match);break;
   case BLANK:n=ssx3_startup_native_graphics_blank_runtime(w->producer,w->flags);break;
   case RESOURCE_RETIRE:n=ssx3_startup_native_graphics_resource_retire_runtime(w->producer,&w->receipt);break;
   case RESOURCE_CREATE:n=ssx3_startup_native_graphics_resource_create_runtime(w->producer,&w->create,&w->receipt);break;
   case RESET:n=ssx3_startup_native_graphics_reset_runtime(w->producer,&w->create,&w->receipt);break;
   case CREATE:n=ssx3_startup_native_graphics_device_create(w->producer,&w->create,&w->receipt);break;
   case CLEAR:n=ssx3_startup_native_graphics_clear(w->producer,&w->clear,&w->receipt);break;
   case PRESENT:n=ssx3_startup_native_graphics_present(w->producer,w->flags,&w->receipt);break;
   case DESTROY:n=ssx3_startup_native_graphics_device_destroy(w->producer,&w->receipt);break;
   case RESUME:n=ssx3_startup_native_graphics_resume(w->producer,&w->receipt);break;
   case QUERY_DISPLAY:{int prior=0,e=pthread_setcancelstate(PTHREAD_CANCEL_DISABLE,&prior);
    if(e){memset(&n,0,sizeof n);n.code=SSX3_NATIVE_GRAPHICS_NATIVE;n.native_error=e;break;}
    n=ssx3_startup_native_graphics_producer_display_state(w->producer,&w->display_state);
    if(pthread_setcancelstate(prior,NULL))abort();break;}
   case BIND_CLOCK:
    memset(&n,0,sizeof n);
    w->clock_result=ssx3_host_clock_alarm_bind_runtime(*w->clock_slot);
    if(w->clock_result.code){n.code=SSX3_NATIVE_GRAPHICS_NATIVE;n.native_error=w->clock_result.native_error;w->clock_slot=NULL;}
    else w->clock_bound=1;break;
   case WAIT_CLOCK:
    memset(&n,0,sizeof n);
    if(!w->clock_bound||!w->clock_slot||!*w->clock_slot){n.code=SSX3_NATIVE_GRAPHICS_STATE;break;}
    {int prior=0,e=pthread_setcancelstate(PTHREAD_CANCEL_DISABLE,&prior);
     if(e){n.code=SSX3_NATIVE_GRAPHICS_NATIVE;n.native_error=e;break;}
     w->clock_result=ssx3_host_clock_alarm_wait_next(*w->clock_slot);
     if(pthread_setcancelstate(prior,NULL))abort();
     if(w->clock_result.code){n.code=SSX3_NATIVE_GRAPHICS_NATIVE;n.native_error=w->clock_result.native_error;}}
    break;
   case CLOSE:
    memset(&n,0,sizeof n);
    if(w->clock_bound&&w->clock_slot&&*w->clock_slot){
     w->clock_result=ssx3_host_clock_alarm_cancel_runtime(*w->clock_slot);
     if(!w->clock_result.code)w->clock_result=ssx3_host_clock_alarm_destroy_runtime(w->clock_slot);
     if(w->clock_result.code){n.code=SSX3_NATIVE_GRAPHICS_NATIVE;n.native_error=w->clock_result.native_error;break;}
     w->clock_bound=0;w->clock_slot=NULL;
    }
    n=ssx3_startup_native_graphics_producer_close(&w->producer);break;
   case QUERY:memset(&n,0,sizeof n);if(!ssx3_startup_native_graphics_producer_resources(w->producer,&w->actual_factory,&w->actual_resource,&w->actual_color,&w->actual_digital))n.code=SSX3_NATIVE_GRAPHICS_STATE;break;
   default:abort();
  }
  int pending=cmd==CLOSE?0:ssx3_startup_native_graphics_operation_pending(w->producer);
  if(pending<0)abort();
  lock(w);w->native=n;w->pending=(unsigned)pending;w->busy=0;
  if(cmd==CLOSE&&(!n.code||n.release_consumed))w->exited=1;
  signal_all(w);if(w->exited){unlock(w);return NULL;}
 }
}
static int cancel_off(int*old){return pthread_setcancelstate(PTHREAD_CANCEL_DISABLE,old);}
static void cancel_restore(int old){if(pthread_setcancelstate(old,NULL))abort();}
ssx3_sdk_device_outcome ssx3_sdk_device_worker_create(ssx3_sdk_device_worker **slot,ssx3_startup_native_graphics *core){
 if(!slot||*slot||!core)return out(SSX3_SDK_DEVICE_ARGUMENT,0);
 int old,e;if((e=cancel_off(&old)))return out(SSX3_SDK_DEVICE_POSIX,e);
 ssx3_sdk_device_worker*w=calloc(1,sizeof*w);if(!w){cancel_restore(old);return out(SSX3_SDK_DEVICE_POSIX,12);}
 w->slot=slot;w->core=core;w->texture_serial=1;*slot=w;
 if((e=pthread_mutex_init(&w->mutex,NULL))){cancel_restore(old);return out(SSX3_SDK_DEVICE_POSIX,e);}w->mutex_live=1;
 if((e=pthread_cond_init(&w->changed,NULL))){cancel_restore(old);return out(SSX3_SDK_DEVICE_POSIX,e);}w->cond_live=1;
 if((e=pthread_create(&w->thread,NULL,worker_main,w))){cancel_restore(old);return out(SSX3_SDK_DEVICE_POSIX,e);}w->thread_live=1;
 lock(w);while(!w->started)wait_cond(w);ssx3_sdk_device_outcome r=snapshot(w);unlock(w);cancel_restore(old);return r;
}
ssx3_sdk_device_outcome ssx3_sdk_device_set_mutation_guard(
 ssx3_sdk_device_worker*w,ssx3_sdk_device_mutation_guard guard,void*opaque){
 if(!w||!w->slot||*w->slot!=w||!w->thread_live||!w->cond_live||
    (!guard&&opaque)||(guard&&!opaque))return out(SSX3_SDK_DEVICE_ARGUMENT,0);
 int old,e;if((e=cancel_off(&old)))return out(SSX3_SDK_DEVICE_POSIX,e);
 lock(w);
 if(w->busy||w->staged_ticket||w->pending||w->exited||w->shadow_guard_users||w->packet_reservation){unlock(w);cancel_restore(old);return out(SSX3_SDK_DEVICE_BUSY,0);}
 w->shadow_guard=guard;w->shadow_guard_opaque=opaque;
 unlock(w);cancel_restore(old);return out(SSX3_SDK_DEVICE_OK,0);
}
static void shadow_guard_release(ssx3_sdk_device_worker*w,unsigned held){
 if(held&&!atomic_fetch_sub_explicit(&w->shadow_guard_users,1,memory_order_acq_rel))abort();
}
/* No waiting before admission. A nonzero guard-user count pins the callback
 * while it performs its own real try-gate check outside the worker mutex. */
static int shadow_guard_try_kind(ssx3_sdk_device_worker*w,ssx3_sdk_device_mutation kind,uint64_t factory,uint64_t resource,uint32_t color,const void*input,unsigned*held){
 *held=0;int e=pthread_mutex_trylock(&w->mutex);if(e)return e==EBUSY?0:-1;
 ssx3_sdk_device_mutation_guard guard=w->shadow_guard;void*opaque=w->shadow_guard_opaque;
 if(!guard||w->exited||w->shadow_guard_users==UINT_MAX){pthread_mutex_unlock(&w->mutex);return -1;}
 ++w->shadow_guard_users;*held=1;if(pthread_mutex_unlock(&w->mutex))abort();
 int ok=guard(opaque,kind,factory,resource,color,input);
 if(ok<=0){shadow_guard_release(w,*held);*held=0;}return ok;
}
static int shadow_guard(ssx3_sdk_device_worker*w,ssx3_sdk_device_mutation kind,
 uint64_t factory,uint64_t resource,uint32_t color,const void*input,unsigned*held){
 ssx3_sdk_device_mutation_guard guard;void*opaque;*held=0;
 lock(w);guard=w->shadow_guard;opaque=w->shadow_guard_opaque;
 if(guard&&w->shadow_guard_users==UINT_MAX){unlock(w);return 0;}
 if(guard){++w->shadow_guard_users;*held=1;}unlock(w);
 if(!guard)return 1;
 int ok=guard(opaque,kind,factory,resource,color,input);
 if(!ok){shadow_guard_release(w,*held);*held=0;}
 return ok;
}
static ssx3_sdk_device_outcome execute(ssx3_sdk_device_worker*w,unsigned cmd,const void*input,uint32_t flags){
 if(!w||!w->slot||*w->slot!=w||!w->thread_live||!w->cond_live)return out(SSX3_SDK_DEVICE_ARGUMENT,0);
 int old,e;if((e=cancel_off(&old)))return out(SSX3_SDK_DEVICE_POSIX,e);
 ssx3_sdk_device_mutation kind=SSX3_SDK_MUTATE_CREATE;int guarded=1;unsigned guard_held=0;
 if(cmd==CLEAR)kind=SSX3_SDK_MUTATE_CLEAR;
 else if(cmd==RESET||cmd==RESOURCE_RETIRE||cmd==DESTROY)kind=SSX3_SDK_MUTATE_RETIRE;
 else if(cmd==CREATE||cmd==RESOURCE_CREATE)kind=SSX3_SDK_MUTATE_CREATE;
 else guarded=0;
 if(cmd==RESUME||cmd==DRAW_DISCARD){
  lock(w);unsigned attached=w->shadow_guard!=NULL,pk=w->pending_kind;
  int own=w->pending&&pthread_equal(w->pending_actor,pthread_self());unlock(w);
  if(attached){
   uint32_t category=pk==DRAW_READBACK?1u:pk==DRAW?2u:3u;
   if(!own||!shadow_guard(w,SSX3_SDK_MUTATE_CONTINUE,0,0,category,NULL,&guard_held)){
    cancel_restore(old);return out(SSX3_SDK_DEVICE_BUSY,0);
   }
  }
 }
 if(guarded&&!shadow_guard(w,kind,0,0,0,input,&guard_held)){cancel_restore(old);return out(SSX3_SDK_DEVICE_BUSY,0);}
 lock(w);
 if(w->busy||w->staged_ticket||w->exited||(w->packet_reservation&&cmd!=RESUME&&cmd!=DRAW_DISCARD&&cmd!=WAIT_CLOCK&&cmd!=QUERY)||((cmd==RESUME||cmd==DRAW_DISCARD)?!w->pending:w->pending)||
    (w->shadow_guard&&(cmd==RESUME||cmd==DRAW_DISCARD)&&w->pending&&
     (!pthread_equal(w->pending_actor,pthread_self())||
      (cmd==DRAW_DISCARD&&w->pending_kind!=DRAW&&w->pending_kind!=DRAW_READBACK)))){
  unlock(w);shadow_guard_release(w,guard_held);cancel_restore(old);return out(SSX3_SDK_DEVICE_BUSY,0);
 }
 if(cmd==CREATE||cmd==RESET||cmd==RESOURCE_CREATE){if(!input){unlock(w);shadow_guard_release(w,guard_held);cancel_restore(old);return out(SSX3_SDK_DEVICE_ARGUMENT,0);}w->create=*(const struct ssx3_host_graphics_configuration*)input;}
 if(cmd==CLEAR){if(!input){unlock(w);shadow_guard_release(w,guard_held);cancel_restore(old);return out(SSX3_SDK_DEVICE_ARGUMENT,0);}w->clear=*(const ssx3_native_graphics_clear*)input;}
 if(cmd==CREATE||cmd==RESET||cmd==RESOURCE_RETIRE||cmd==RESOURCE_CREATE||cmd==DESTROY)texture_changed(w);
 if(cmd!=RESUME)memset(&w->receipt,0,sizeof w->receipt);
 if(cmd!=RESUME&&cmd!=DRAW_DISCARD){w->pending_actor=pthread_self();w->pending_kind=cmd;}
 w->flags=flags;w->busy=1;w->command=cmd;signal_all(w);while(w->busy)wait_cond(w);
 ssx3_sdk_device_outcome r=snapshot(w);unlock(w);shadow_guard_release(w,guard_held);cancel_restore(old);return r;
}
ssx3_sdk_device_outcome ssx3_sdk_device_wait_idle(ssx3_sdk_device_worker*w){
 if(!w||!w->slot||*w->slot!=w||!w->thread_live||!w->cond_live)return out(SSX3_SDK_DEVICE_ARGUMENT,0);
 int old,e;if((e=cancel_off(&old)))return out(SSX3_SDK_DEVICE_POSIX,e);
 lock(w);while(w->busy&&!w->exited)wait_cond(w);
 ssx3_sdk_device_outcome r=w->exited?out(SSX3_SDK_DEVICE_BUSY,0):out(SSX3_SDK_DEVICE_OK,0);
 if(!w->exited&&(w->pending||w->staged_ticket)){r.code=SSX3_SDK_DEVICE_BUSY;r.pending=w->pending;}
 unlock(w);cancel_restore(old);return r;
}
ssx3_sdk_device_outcome ssx3_sdk_device_wait_batch_available(ssx3_sdk_device_worker*w){
 if(!w||!w->slot||*w->slot!=w||!w->thread_live||!w->cond_live)return out(SSX3_SDK_DEVICE_ARGUMENT,0);
 int old,e;if((e=cancel_off(&old)))return out(SSX3_SDK_DEVICE_POSIX,e);
 lock(w);while(!w->exited&&(w->busy||w->pending||w->staged_ticket)){
  if((w->pending||w->staged_ticket)&&pthread_equal(w->pending_actor,pthread_self())){unlock(w);cancel_restore(old);return out(SSX3_SDK_DEVICE_BUSY,0);}
  wait_cond(w);
 }
 ssx3_sdk_device_outcome r=w->exited?out(SSX3_SDK_DEVICE_BUSY,0):out(SSX3_SDK_DEVICE_OK,0);
 unlock(w);cancel_restore(old);return r;
}
ssx3_sdk_device_outcome ssx3_sdk_device_worker_attach_clock(ssx3_sdk_device_worker*w,ssx3_host_clock_alarm **slot){
 if(!w||!w->slot||*w->slot!=w||!slot||!*slot||!w->thread_live||!w->cond_live)return out(SSX3_SDK_DEVICE_ARGUMENT,0);
 int old,e;if((e=cancel_off(&old)))return out(SSX3_SDK_DEVICE_POSIX,e);
 lock(w);if(w->busy||w->staged_ticket||w->exited||w->pending||w->clock_slot){
  unlock(w);cancel_restore(old);return out(SSX3_SDK_DEVICE_BUSY,0);}
 w->clock_slot=slot;w->busy=1;w->command=BIND_CLOCK;signal_all(w);while(w->busy)wait_cond(w);
 ssx3_sdk_device_outcome r=snapshot(w);unlock(w);cancel_restore(old);return r;
}
ssx3_sdk_device_outcome ssx3_sdk_device_wait_next(ssx3_sdk_device_worker*w){return execute(w,WAIT_CLOCK,NULL,0);}
ssx3_sdk_device_outcome ssx3_sdk_device_blank(ssx3_sdk_device_worker*w,unsigned blank){return execute(w,BLANK,NULL,blank);}
ssx3_sdk_device_outcome ssx3_sdk_device_resource_retire(ssx3_sdk_device_worker*w){return execute(w,RESOURCE_RETIRE,NULL,0);}
ssx3_sdk_device_outcome ssx3_sdk_device_resource_create(ssx3_sdk_device_worker*w,const struct ssx3_host_graphics_configuration*q){return execute(w,RESOURCE_CREATE,q,0);}
ssx3_sdk_device_outcome ssx3_sdk_device_reset(ssx3_sdk_device_worker*w,const struct ssx3_host_graphics_configuration*q){return execute(w,RESET,q,0);}
ssx3_sdk_device_outcome ssx3_sdk_device_create(ssx3_sdk_device_worker*w,const struct ssx3_host_graphics_configuration*q){return execute(w,CREATE,q,0);}
ssx3_sdk_device_outcome ssx3_sdk_device_clear(ssx3_sdk_device_worker*w,const ssx3_native_graphics_clear*q){return execute(w,CLEAR,q,0);}
ssx3_sdk_device_outcome ssx3_sdk_device_color_import(
 ssx3_sdk_device_worker*w,uint64_t factory,uint64_t resource,uint32_t color,const unsigned char*rgba,size_t bytes){
 if(!w||!w->slot||*w->slot!=w||!w->thread_live||!w->cond_live||
    !factory||!resource||color>1||!rgba||!bytes||bytes>16u*1024u*1024u)
  return out(SSX3_SDK_DEVICE_ARGUMENT,0);
 unsigned char *copy=malloc(bytes);if(!copy)return out(SSX3_SDK_DEVICE_POSIX,12);
 memcpy(copy,rgba,bytes);int old,e;if((e=cancel_off(&old))){free(copy);return out(SSX3_SDK_DEVICE_POSIX,e);}
 unsigned guard_held=0;
 if(!shadow_guard(w,SSX3_SDK_MUTATE_IMPORT,factory,resource,color,NULL,&guard_held)){free(copy);cancel_restore(old);return out(SSX3_SDK_DEVICE_BUSY,0);}
 lock(w);if(w->busy||w->staged_ticket||w->exited||w->pending||w->packet_reservation){unlock(w);shadow_guard_release(w,guard_held);free(copy);cancel_restore(old);return out(SSX3_SDK_DEVICE_BUSY,0);}
 w->import_bytes=copy;w->import_size=bytes;w->import_factory=factory;w->import_resource=resource;w->import_color=color;
 memset(&w->receipt,0,sizeof w->receipt);w->pending_actor=pthread_self();w->pending_kind=IMPORT;w->busy=1;w->command=IMPORT;signal_all(w);while(w->busy)wait_cond(w);
 ssx3_sdk_device_outcome r=snapshot(w);w->import_bytes=NULL;w->import_size=0;unlock(w);shadow_guard_release(w,guard_held);free(copy);cancel_restore(old);return r;
}
ssx3_sdk_device_outcome ssx3_sdk_device_present(ssx3_sdk_device_worker*w,uint32_t flags){return execute(w,PRESENT,NULL,flags);}
ssx3_sdk_device_outcome ssx3_sdk_device_destroy(ssx3_sdk_device_worker*w){return execute(w,DESTROY,NULL,0);}
ssx3_sdk_device_outcome ssx3_sdk_device_resume(ssx3_sdk_device_worker*w){return execute(w,RESUME,NULL,0);}
ssx3_sdk_device_outcome ssx3_sdk_device_gamma(ssx3_sdk_device_worker*w,const unsigned char bytes[768],unsigned apply,unsigned *match){
 if(!w||!w->slot||*w->slot!=w||!bytes||!match||apply>1||!w->thread_live||!w->cond_live)return out(SSX3_SDK_DEVICE_ARGUMENT,0);
 int old,e;if((e=cancel_off(&old)))return out(SSX3_SDK_DEVICE_POSIX,e);
 lock(w);if(w->busy||w->staged_ticket||w->exited||w->pending){unlock(w);cancel_restore(old);return out(SSX3_SDK_DEVICE_BUSY,0);}
 memcpy(w->gamma_bytes,bytes,768);w->gamma_apply=apply;w->gamma_match=0;w->pending_actor=pthread_self();w->pending_kind=GAMMA;w->busy=1;w->command=GAMMA;signal_all(w);
 while(w->busy)wait_cond(w);ssx3_sdk_device_outcome r=snapshot(w);if(!r.code)*match=w->gamma_match;
 unlock(w);cancel_restore(old);return r;
}
ssx3_sdk_device_outcome ssx3_sdk_device_display_state(ssx3_sdk_device_worker*w,struct ssx3_native_gpu_window_state*out_state){
 if(!w||!out_state||!w->slot||*w->slot!=w||!w->thread_live||!w->cond_live)return out(SSX3_SDK_DEVICE_ARGUMENT,0);
 int old,e;if((e=cancel_off(&old)))return out(SSX3_SDK_DEVICE_POSIX,e);
 lock(w);if(w->busy||w->staged_ticket||w->exited||w->pending){unlock(w);cancel_restore(old);return out(SSX3_SDK_DEVICE_BUSY,0);}
 w->busy=1;w->command=QUERY_DISPLAY;signal_all(w);while(w->busy)wait_cond(w);
 ssx3_sdk_device_outcome r=snapshot(w);if(!r.code)*out_state=w->display_state;
 unlock(w);cancel_restore(old);return r;
}
ssx3_sdk_device_outcome ssx3_sdk_device_resources(ssx3_sdk_device_worker*w,uint64_t*factory,uint64_t*resource,uint32_t*color,uint32_t*digital){
 if(!w||!factory||!resource||!color||!digital||!w->slot||*w->slot!=w||!w->thread_live||!w->cond_live)
  return out(SSX3_SDK_DEVICE_ARGUMENT,0);
 int old,e;if((e=cancel_off(&old)))return out(SSX3_SDK_DEVICE_POSIX,e);
 lock(w);
 if(w->busy||w->staged_ticket||w->exited){unlock(w);cancel_restore(old);return out(SSX3_SDK_DEVICE_BUSY,0);}
 w->busy=1;w->command=QUERY;signal_all(w);while(w->busy)wait_cond(w);
 ssx3_sdk_device_outcome r=snapshot(w);
 if(!r.code){*factory=w->actual_factory;*resource=w->actual_resource;*color=w->actual_color;*digital=w->actual_digital;}
 unlock(w);cancel_restore(old);return r;
}
ssx3_sdk_device_outcome ssx3_sdk_device_worker_close(ssx3_sdk_device_worker **slot){
 if(!slot||!*slot||(*slot)->slot!=slot)return out(SSX3_SDK_DEVICE_ARGUMENT,0);
 ssx3_sdk_device_worker*w=*slot;ssx3_sdk_device_outcome r=out(SSX3_SDK_DEVICE_OK,0);
 int old,e;if((e=cancel_off(&old)))return out(SSX3_SDK_DEVICE_POSIX,e);
 if(w->thread_live){
  lock(w);if(w->busy||w->staged_ticket||w->pending||w->shadow_guard_users||w->shadow_guard||w->packet_reservation){unlock(w);cancel_restore(old);return out(SSX3_SDK_DEVICE_BUSY,0);}
  if(!w->exited){w->busy=1;w->command=CLOSE;signal_all(w);while(w->busy)wait_cond(w);}
  r=snapshot(w);if(!w->exited){unlock(w);cancel_restore(old);return r;}unlock(w);
  if((e=pthread_join(w->thread,NULL))){cancel_restore(old);return out(SSX3_SDK_DEVICE_POSIX,e);}w->thread_live=0;
 }
 if(!w->thread_live)r=snapshot(w);
 if(w->cond_live){if((e=pthread_cond_destroy(&w->changed))){cancel_restore(old);return out(SSX3_SDK_DEVICE_POSIX,e);}w->cond_live=0;}
 if(w->mutex_live){if((e=pthread_mutex_destroy(&w->mutex))){cancel_restore(old);return out(SSX3_SDK_DEVICE_POSIX,e);}w->mutex_live=0;}
 *slot=NULL;free(w);r.consumed=1;cancel_restore(old);return r;
}

int ssx3_sdk_device_packet_reserve(ssx3_sdk_device_worker*w,const void*owner,uint64_t serial){
 if(!w||!owner||!w->slot||*w->slot!=w||!w->thread_live)return 0;
 lock(w);int stale=serial&&serial!=w->texture_serial;
 int ok=!w->exited&&!w->busy&&!w->staged_ticket&&!w->pending&&
  (!w->packet_reservation||w->packet_reservation==owner)&&!stale&&
  (!w->packet_reservation||w->packet_serial==serial);
 if(ok){w->packet_reservation=owner;w->packet_serial=serial;}unlock(w);return stale?-1:ok;
}
int ssx3_sdk_device_packet_release(ssx3_sdk_device_worker*w,const void*owner){
 if(!w||!owner)return 0;lock(w);
 int ok=w->packet_reservation==owner&&!w->busy&&!w->staged_ticket&&!w->pending;
 if(ok){w->packet_reservation=NULL;w->packet_serial=0;signal_all(w);}unlock(w);return ok;
}
static ssx3_sdk_device_outcome texture_call(ssx3_sdk_device_worker*w,uint64_t factory,const struct ssx3_texture_request*q,uint64_t*serial){
 if(serial)*serial=0;
 if(!w||!w->slot||*w->slot!=w||!w->thread_live||!w->cond_live||!factory||!q||
    q->stage>=4||q->action<SSX3_TEXTURE_PREPARE||q->action>
#ifdef SSX3_TEXTURE_TEST
    SSX3_TEXTURE_READBACK
#else
    SSX3_TEXTURE_UNBIND
#endif
    ||
    (q->action==SSX3_TEXTURE_PREPARE&&(!q->rgba||!q->bytes)))return out(SSX3_SDK_DEVICE_ARGUMENT,0);
 unsigned char*copy=NULL;
 if(q->action==SSX3_TEXTURE_PREPARE
#ifdef SSX3_TEXTURE_TEST
 ||q->action==SSX3_TEXTURE_READBACK
#endif
 ){if(!q->rgba||!q->bytes)return out(SSX3_SDK_DEVICE_ARGUMENT,0);
  copy=malloc(q->bytes);if(!copy)return out(SSX3_SDK_DEVICE_POSIX,12);
  if(q->action==SSX3_TEXTURE_PREPARE)memcpy(copy,q->rgba,q->bytes);
 }
 int old,e;if((e=cancel_off(&old))){free(copy);return out(SSX3_SDK_DEVICE_POSIX,e);}
 lock(w);if(w->busy||w->staged_ticket||w->exited||w->pending||w->packet_reservation){unlock(w);free(copy);cancel_restore(old);return out(SSX3_SDK_DEVICE_BUSY,0);}
 texture_changed(w);
 w->texture=*q;w->texture.rgba=copy;w->texture_factory=factory;
 w->pending_actor=pthread_self();w->pending_kind=TEXTURE;w->busy=1;w->command=TEXTURE;signal_all(w);while(w->busy)wait_cond(w);
 ssx3_sdk_device_outcome r=snapshot(w);if(serial)*serial=w->texture_serial;
#ifdef SSX3_TEXTURE_TEST
 if(!r.code&&q->action==SSX3_TEXTURE_READBACK)memcpy((void*)q->rgba,copy,q->bytes);
#endif
 memset(&w->texture,0,sizeof w->texture);
 w->texture_factory=0;unlock(w);free(copy);cancel_restore(old);return r;
}

ssx3_sdk_device_outcome ssx3_sdk_device_texture(ssx3_sdk_device_worker*w,uint64_t factory,const struct ssx3_texture_request*q){return texture_call(w,factory,q,NULL);}
ssx3_sdk_device_outcome ssx3_sdk_device_texture_with_serial(ssx3_sdk_device_worker*w,uint64_t factory,const struct ssx3_texture_request*q,uint64_t*serial){if(!serial)return out(SSX3_SDK_DEVICE_ARGUMENT,0);return texture_call(w,factory,q,serial);}
int ssx3_sdk_device_texture_serial(ssx3_sdk_device_worker*w,uint64_t*serial){
 if(!w||!w->slot||*w->slot!=w||!w->thread_live||!w->cond_live||!serial)return -1;
 lock(w);if(w->busy||w->staged_ticket||w->exited||w->pending){unlock(w);return -1;}
 *serial=w->texture_serial;unlock(w);return 0;
}
static ssx3_sdk_device_outcome draw_call(ssx3_sdk_device_worker*w,uint64_t factory,uint64_t resource,uint32_t color,uint32_t stage,const struct ssx3_vk_runtime_draw_request*q,uint64_t serial){
 if(!w||!w->slot||*w->slot!=w||!w->thread_live||!w->cond_live||!factory||!resource||color>1||stage>=4||
    !q||q->fragment_kind>1u||!q->vertices||q->vertex_count<3||q->vertex_count>65536)return out(SSX3_SDK_DEVICE_ARGUMENT,0);
 size_t bytes=(size_t)q->vertex_count*(q->fragment_kind?16u:12u)*sizeof(float);float *copy=malloc(bytes);if(!copy)return out(SSX3_SDK_DEVICE_POSIX,12);
 memcpy(copy,q->vertices,bytes);int old,e;if((e=cancel_off(&old))){free(copy);return out(SSX3_SDK_DEVICE_POSIX,e);}
 unsigned guard_held=0;
 if(!shadow_guard(w,SSX3_SDK_MUTATE_DRAW,factory,resource,color,q,&guard_held)){free(copy);cancel_restore(old);return out(SSX3_SDK_DEVICE_BUSY,0);}
 lock(w);if(w->busy||w->staged_ticket||w->exited||w->pending||w->packet_reservation){unlock(w);shadow_guard_release(w,guard_held);free(copy);cancel_restore(old);return out(SSX3_SDK_DEVICE_BUSY,0);}
 if(serial&&serial!=w->texture_serial){unlock(w);shadow_guard_release(w,guard_held);free(copy);cancel_restore(old);return out(SSX3_SDK_DEVICE_STALE_TEXTURE,0);}
 w->draw=*q;w->draw.vertices=copy;w->draw_vertices=copy;w->draw_factory=factory;w->draw_resource=resource;w->draw_color=color;w->draw_stage=stage;
 memset(&w->receipt,0,sizeof w->receipt);w->pending_actor=pthread_self();w->pending_kind=DRAW;w->busy=1;w->command=DRAW;signal_all(w);while(w->busy)wait_cond(w);
 ssx3_sdk_device_outcome r=snapshot(w);if(!r.pending&&r.native.window.service.factory.backend_status==SSX3_GPU_GL_BATCH_FLUSH_REQUIRED)r.code=SSX3_SDK_DEVICE_BATCH_FLUSH_REQUIRED;w->draw.vertices=NULL;w->draw_vertices=NULL;unlock(w);shadow_guard_release(w,guard_held);free(copy);cancel_restore(old);return r;
}

ssx3_sdk_device_outcome ssx3_sdk_device_draw(ssx3_sdk_device_worker*w,uint64_t factory,uint64_t resource,uint32_t color,uint32_t stage,const struct ssx3_vk_runtime_draw_request*q){return draw_call(w,factory,resource,color,stage,q,0);}
ssx3_sdk_device_outcome ssx3_sdk_device_draw_checked(ssx3_sdk_device_worker*w,uint64_t factory,uint64_t resource,uint32_t color,uint32_t stage,const struct ssx3_vk_runtime_draw_request*q,uint64_t serial){if(!serial)return out(SSX3_SDK_DEVICE_ARGUMENT,0);return draw_call(w,factory,resource,color,stage,q,serial);}
ssx3_sdk_device_outcome ssx3_sdk_device_draw_flush(ssx3_sdk_device_worker*w,uint64_t factory,uint64_t resource,uint32_t color,uint32_t stage){
 if(!w||!w->slot||*w->slot!=w||!w->thread_live||!w->cond_live||!factory||!resource||color>1||stage>=4)return out(SSX3_SDK_DEVICE_ARGUMENT,0);
 int old,e;if((e=cancel_off(&old)))return out(SSX3_SDK_DEVICE_POSIX,e);
 unsigned held=0;if(!shadow_guard(w,SSX3_SDK_MUTATE_CONTINUE,0,0,2,NULL,&held)){cancel_restore(old);return out(SSX3_SDK_DEVICE_BUSY,0);}
 lock(w);if(w->busy||w->staged_ticket||w->exited||w->pending||w->packet_reservation){unlock(w);shadow_guard_release(w,held);cancel_restore(old);return out(SSX3_SDK_DEVICE_BUSY,0);}
 w->draw_factory=factory;w->draw_resource=resource;w->draw_color=color;w->draw_stage=stage;
 memset(&w->receipt,0,sizeof w->receipt);w->pending_actor=pthread_self();w->pending_kind=DRAW;w->busy=1;w->command=DRAW_FLUSH;signal_all(w);while(w->busy)wait_cond(w);
 ssx3_sdk_device_outcome r=snapshot(w);unlock(w);shadow_guard_release(w,held);cancel_restore(old);return r;
}
ssx3_sdk_device_outcome ssx3_sdk_device_draw_discard(ssx3_sdk_device_worker*w){return execute(w,DRAW_DISCARD,NULL,0);}

static ssx3_sdk_device_outcome readback_call(ssx3_sdk_device_worker*w,uint64_t factory,uint64_t resource,uint32_t color,void*rgba,void*depth,size_t bytes,int no_wait){
 if(!w||!w->slot||*w->slot!=w||!w->thread_live||!w->cond_live||!factory||!resource||color>1||!rgba||!depth||!bytes||bytes>64u*1024u*1024u||
    (uintptr_t)rgba>UINTPTR_MAX-bytes||(uintptr_t)depth>UINTPTR_MAX-bytes||
    ((uintptr_t)rgba<(uintptr_t)depth+bytes&&(uintptr_t)depth<(uintptr_t)rgba+bytes))return out(SSX3_SDK_DEVICE_ARGUMENT,0);
 unsigned char*a=malloc(bytes),*b=malloc(bytes);if(!a||!b){free(a);free(b);return out(SSX3_SDK_DEVICE_POSIX,12);}
 int old,e;if((e=cancel_off(&old))){free(a);free(b);return out(SSX3_SDK_DEVICE_POSIX,e);}
 unsigned guard_held=0;
 int admitted=no_wait?shadow_guard_try_kind(w,SSX3_SDK_MUTATE_READBACK_TRY,factory,resource,color,NULL,&guard_held):
  shadow_guard(w,SSX3_SDK_MUTATE_READBACK,factory,resource,color,NULL,&guard_held);
 if(admitted<=0){free(a);free(b);cancel_restore(old);return admitted<0?out(SSX3_SDK_DEVICE_POSIX,EINVAL):out(SSX3_SDK_DEVICE_BUSY,0);}
 if(no_wait){e=pthread_mutex_trylock(&w->mutex);if(e){shadow_guard_release(w,guard_held);free(a);free(b);cancel_restore(old);return e==EBUSY?out(SSX3_SDK_DEVICE_BUSY,0):out(SSX3_SDK_DEVICE_POSIX,e);}}
 else lock(w);
 if(w->busy||w->staged_ticket||w->exited||w->pending||w->packet_reservation){unlock(w);shadow_guard_release(w,guard_held);free(a);free(b);cancel_restore(old);return out(SSX3_SDK_DEVICE_BUSY,0);}
 w->draw_factory=factory;w->draw_resource=resource;w->draw_color=color;w->draw_stage=0;w->draw_rgba=a;w->draw_depth=b;w->draw_bytes=bytes;
 memset(&w->receipt,0,sizeof w->receipt);w->pending_actor=pthread_self();w->pending_kind=DRAW_READBACK;w->busy=1;w->command=DRAW_READBACK;signal_all(w);while(w->busy)wait_cond(w);
 ssx3_sdk_device_outcome r=snapshot(w);if(!r.code&&!r.pending){memcpy(rgba,a,bytes);memcpy(depth,b,bytes);}
 w->draw_rgba=NULL;w->draw_depth=NULL;w->draw_bytes=0;unlock(w);shadow_guard_release(w,guard_held);free(a);free(b);cancel_restore(old);return r;
}
int ssx3_sdk_device_batch_stage_try(ssx3_sdk_device_worker*w,uint64_t f,uint64_t r,uint32_t c,uint32_t stage,const void*batch,const struct ssx3_sdk_draw_packet*packets,unsigned count,ssx3_sdk_readback_stage*t){
 if(!w||!w->slot||*w->slot!=w||!w->thread_live||!w->cond_live||!f||!r||c>1||stage>=4||!batch||!packets||!count||count>SSX3_SDK_PACKET_LIMIT||!t||t->active||t->worker||t->original_slot||t->rgba||t->bytes||t->reservation||t->guard_held||t->has_outcome)return -1;
 unsigned held=0;int guard=shadow_guard_try_kind(w,SSX3_SDK_MUTATE_BATCH_STAGE,f,r,c,batch,&held);if(guard<=0)return guard;
 int e=pthread_mutex_trylock(&w->mutex);if(e){shadow_guard_release(w,held);return e==EBUSY?0:-1;}
 if(w->exited){unlock(w);shadow_guard_release(w,held);return -1;}
 if(w->packet_reservation!=batch){unlock(w);shadow_guard_release(w,held);return -1;}
 if(w->busy||w->staged_ticket||w->pending){unlock(w);shadow_guard_release(w,held);return 0;}
 w->draw_factory=f;w->draw_resource=r;w->draw_color=c;w->draw_stage=stage;
 memset(&w->receipt,0,sizeof w->receipt);w->pending_actor=pthread_self();w->pending_kind=DRAW;
 w->busy=1;w->staged_ticket=t;*t=(ssx3_sdk_readback_stage){.worker=w,.original_slot=t,.reservation=batch,.rgba=(void*)packets,.bytes=count,.active=1,.guard_held=held};
 unlock(w);return 1;
}
ssx3_sdk_device_outcome ssx3_sdk_device_batch_stage_finish(ssx3_sdk_readback_stage*t,const struct ssx3_sdk_draw_packet*packets,unsigned count){
 if(!t||!t->active||t->original_slot!=t||!t->worker||!t->reservation||!packets||!count||count>SSX3_SDK_PACKET_LIMIT)return out(SSX3_SDK_DEVICE_ARGUMENT,0);
 ssx3_sdk_device_worker*w=t->worker;int old,e;if((e=cancel_off(&old)))return out(SSX3_SDK_DEVICE_POSIX,e);
 lock(w);if(w->staged_ticket!=t||!w->busy||w->command||!pthread_equal(w->pending_actor,pthread_self())){unlock(w);cancel_restore(old);return out(SSX3_SDK_DEVICE_ARGUMENT,0);}
 int valid=t->rgba==(const void*)packets&&t->bytes==count&&w->packet_reservation==t->reservation&&
  (!w->packet_serial||w->packet_serial==w->texture_serial);
 for(unsigned i=0;i<count&&valid;i++)valid=packets[i].request.vertices&&packets[i].request.defer_submit==1&&
  !packets[i].request.source_readback&&packets[i].texture_serial==w->packet_serial;
 if(!valid){w->busy=0;w->staged_ticket=NULL;signal_all(w);unsigned held=t->guard_held;memset(t,0,sizeof *t);
  unlock(w);shadow_guard_release(w,held);cancel_restore(old);return out(SSX3_SDK_DEVICE_STALE_TEXTURE,0);}
 w->packet_vector=packets;w->packet_count=count;w->command=DRAW_VECTOR;signal_all(w);while(w->busy)wait_cond(w);
 ssx3_sdk_device_outcome r=snapshot(w);w->packet_vector=NULL;w->packet_count=0;w->staged_ticket=NULL;signal_all(w);unsigned held=t->guard_held;memset(t,0,sizeof *t);unlock(w);shadow_guard_release(w,held);cancel_restore(old);return r;
}
/* Stage only claims the worker and never signals or waits while the caller
 * owns the RAM gate. The guard proves the exact retained reservation. */
int ssx3_sdk_device_readback_stage_try(ssx3_sdk_device_worker*w,uint64_t f,uint64_t r,uint32_t c,
 void*a,void*b,size_t n,const void*reservation,ssx3_sdk_readback_stage*t){
 if(!w||!w->slot||*w->slot!=w||!w->thread_live||!w->cond_live||!f||!r||c>1||!a||!b||!n||n>64u*1024u*1024u||
    !reservation||!t||t->active||t->worker||t->original_slot||t->rgba||t->depth||t->reservation||t->bytes||t->guard_held||t->has_outcome||
    (uintptr_t)a>UINTPTR_MAX-n||(uintptr_t)b>UINTPTR_MAX-n||
    ((uintptr_t)a<(uintptr_t)b+n&&(uintptr_t)b<(uintptr_t)a+n))return -1;
 unsigned held=0;int guard=shadow_guard_try_kind(w,SSX3_SDK_MUTATE_READBACK_STAGE,f,r,c,reservation,&held);
 if(guard<=0)return guard;
 int e=pthread_mutex_trylock(&w->mutex);
 if(e){shadow_guard_release(w,held);return e==EBUSY?0:-1;}
 if(w->exited){pthread_mutex_unlock(&w->mutex);shadow_guard_release(w,held);return -1;}
 if(w->busy||w->staged_ticket||w->pending||w->packet_reservation){pthread_mutex_unlock(&w->mutex);shadow_guard_release(w,held);return 0;}
 w->draw_factory=f;w->draw_resource=r;w->draw_color=c;w->draw_stage=0;w->draw_rgba=a;w->draw_depth=b;w->draw_bytes=n;
 memset(&w->receipt,0,sizeof w->receipt);w->pending_actor=pthread_self();w->pending_kind=DRAW_READBACK;
 w->busy=1;w->staged_ticket=t;*t=(ssx3_sdk_readback_stage){.worker=w,.original_slot=t,.rgba=a,.depth=b,.reservation=reservation,.bytes=n,.active=1,.guard_held=held};
 if(pthread_mutex_unlock(&w->mutex))abort();return 1;
}
ssx3_sdk_device_outcome ssx3_sdk_device_readback_stage_finish(ssx3_sdk_readback_stage*t){
 if(!t||!t->active||t->original_slot!=t||!t->worker)return out(SSX3_SDK_DEVICE_ARGUMENT,0);
 ssx3_sdk_device_worker*w=t->worker;int old,e;if((e=cancel_off(&old)))return out(SSX3_SDK_DEVICE_POSIX,e);
 lock(w);
 if(w->staged_ticket!=t||!w->busy||w->command||!pthread_equal(w->pending_actor,pthread_self())){
  unlock(w);cancel_restore(old);return out(SSX3_SDK_DEVICE_ARGUMENT,0);
 }
 w->command=DRAW_READBACK;signal_all(w);while(w->busy)wait_cond(w);
 ssx3_sdk_device_outcome r=snapshot(w);w->draw_rgba=NULL;w->draw_depth=NULL;w->draw_bytes=0;w->staged_ticket=NULL;signal_all(w);
 unsigned held=t->guard_held;memset(t,0,sizeof *t);unlock(w);shadow_guard_release(w,held);cancel_restore(old);return r;
}
ssx3_sdk_device_outcome ssx3_sdk_device_draw_readback(ssx3_sdk_device_worker*w,uint64_t f,uint64_t r,uint32_t c,void*a,void*b,size_t n){return readback_call(w,f,r,c,a,b,n,0);}
ssx3_sdk_device_outcome ssx3_sdk_device_draw_readback_try(ssx3_sdk_device_worker*w,uint64_t f,uint64_t r,uint32_t c,void*a,void*b,size_t n){return readback_call(w,f,r,c,a,b,n,1);}

