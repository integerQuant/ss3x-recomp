#include "platform/common/audio_host.h"
#include "services/numeric/renderer_numeric.h"
#include "miniaudio.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdatomic.h>
#if defined(__linux__) && defined(MA_SUPPORT_PULSEAUDIO)
#include <dlfcn.h>
#include <pulse/pulseaudio.h>
#endif

/* Device API only: no miniaudio engine, voice, spatializer or effect graph.
 * The callbacks see exactly 48 kHz, stereo, signed 16-bit output. */
struct ssx3_native_audio_host {
 ma_context context;ma_device device;ma_mutex control,state;
 ssx3_native_audio_render render;ssx3_native_audio_commit commit;void *owner;
 ssx3_native_audio_abort abort;
 uint64_t rendered,underflows;
 size_t pending_frames;int pending_error;
 _Atomic uint64_t accepted_frames;
 _Atomic uint64_t submission_epoch;
 _Atomic unsigned submission_sequence;
 _Atomic uint64_t submission_origin;
 _Atomic int submission_origin_valid;
 _Atomic unsigned snapshot_sequence;
 _Atomic uint64_t snapshot_played,snapshot_queued,snapshot_read,snapshot_write;
 _Atomic uint64_t snapshot_position_epoch;
 _Atomic int snapshot_timing,snapshot_positions,snapshot_fault;
 int running,closing,closed,fault,native_error,context_live,device_live;
#if defined(__linux__) && defined(MA_SUPPORT_PULSEAUDIO)
 void *pulse_library;
 int (*pulse_get_time)(pa_stream *,pa_usec_t *);
 int (*pulse_get_latency)(pa_stream *,pa_usec_t *,int *);
 const pa_timing_info *(*pulse_get_info)(pa_stream *);
 pa_operation *(*pulse_update)(pa_stream *,pa_stream_success_cb_t,void *);
 void (*pulse_unref)(pa_operation *);
 void (*pulse_cancel)(pa_operation *);
 pa_operation_state_t (*pulse_op_state)(const pa_operation *);
 int (*pulse_iterate)(pa_mainloop *,int,int *);
 void (*pulse_set_underflow)(pa_stream *,pa_stream_notify_cb_t,void *);
 uint64_t playback_frames;
 uint64_t queued_frames;
 uint64_t stream_read_frames,stream_write_frames;
 uint64_t pulse_timing_epoch;
 uint32_t timing_request_frames;
 int timing_valid,latency_valid,stream_positions_valid,pulse_timing_pending;
#endif
};
#if defined(__linux__) && defined(MA_SUPPORT_PULSEAUDIO)
struct origin_capture { ssx3_native_audio_host *host;int done,success;uint64_t frame; };
static void origin_ready(pa_stream *stream,int success,void *owner)
{
 struct origin_capture *capture=owner;ssx3_native_audio_host *h=capture->host;
 const pa_timing_info *info=success?h->pulse_get_info(stream):NULL;
 unsigned bpf=ma_get_bytes_per_frame(h->device.playback.internalFormat,h->device.playback.internalChannels);
 /* Stop corks rather than draining. The fresh write boundary is still real
  * when older queued samples precede it; those older samples are not part of
  * this new epoch and cannot be mapped by its origin. */
 capture->success=info&&bpf&&!info->write_index_corrupt&&
  info->write_index>=0&&
  (uint64_t)info->write_index%bpf==0;
 if(capture->success)capture->frame=(uint64_t)info->write_index/bpf;
 capture->done=1;
}
/* This runs before device start, while miniaudio's stream is corked and its
 * Pulse mainloop has no concurrent playback writer. */
static int prepare_submission_origin(ssx3_native_audio_host *h)
{
 if(!h->pulse_update||!h->pulse_unref||!h->pulse_cancel||!h->pulse_op_state||!h->pulse_iterate||!h->pulse_get_info)
  return SSX3_NATIVE_HOST_UNSUPPORTED;
 if(atomic_load_explicit(&h->accepted_frames,memory_order_acquire)!=0)return SSX3_NATIVE_HOST_BUSY;
 struct origin_capture capture={.host=h};
 pa_stream *stream=(pa_stream *)h->device.pulse.pStreamPlayback;
 pa_operation *operation=h->pulse_update(stream,origin_ready,&capture);
 if(!operation)return SSX3_NATIVE_HOST_DEVICE;
 while(h->pulse_op_state(operation)==PA_OPERATION_RUNNING){
  if(h->pulse_iterate((pa_mainloop *)h->device.pulse.pMainLoop,1,NULL)<0){
   h->pulse_cancel(operation);h->pulse_unref(operation);return SSX3_NATIVE_HOST_DEVICE;
  }
 }
 h->pulse_unref(operation);
 if(!capture.done||!capture.success)return SSX3_NATIVE_CURSOR_NOT_READY;
 atomic_fetch_add_explicit(&h->submission_sequence,1,memory_order_acq_rel);
 atomic_store_explicit(&h->submission_origin,capture.frame,memory_order_relaxed);
 atomic_store_explicit(&h->submission_origin_valid,1,memory_order_relaxed);
 atomic_fetch_add_explicit(&h->submission_sequence,1,memory_order_release);
 return SSX3_NATIVE_HOST_OK;
}
void ssx3_native_audio_pulse_discontinuity(void *owner)
{
 ssx3_native_audio_host *h=owner;if(!h)return;ma_mutex_lock(&h->state);
 if(h->pending_frames){h->abort(h->owner);h->pending_frames=0;h->fault=1;
  h->native_error=SSX3_NATIVE_HOST_FAULT;atomic_store(&h->snapshot_fault,SSX3_NATIVE_HOST_FAULT);}
 atomic_fetch_add_explicit(&h->submission_sequence,1,memory_order_acq_rel);
 atomic_fetch_add_explicit(&h->submission_epoch,1,memory_order_relaxed);
 atomic_store_explicit(&h->accepted_frames,0,memory_order_relaxed);
 atomic_store_explicit(&h->submission_origin_valid,0,memory_order_relaxed);
 atomic_fetch_add_explicit(&h->submission_sequence,1,memory_order_release);
 atomic_fetch_add_explicit(&h->snapshot_sequence,1,memory_order_acq_rel);
 atomic_store_explicit(&h->snapshot_positions,0,memory_order_relaxed);
 atomic_fetch_add_explicit(&h->snapshot_sequence,1,memory_order_release);
 ma_mutex_unlock(&h->state);
}
static void pulse_underflow(pa_stream *stream,void *owner)
{(void)stream;ssx3_native_audio_pulse_discontinuity(owner);}
int ssx3_native_audio_pulse_cancel_write(void *owner,void *stream)
{
 ssx3_native_audio_host *h=owner;
 if(!h||!h->pulse_library)return -1;
 int (*cancel)(pa_stream *)=(int (*)(pa_stream *))dlsym(h->pulse_library,"pa_stream_cancel_write");
 return cancel?cancel(stream):-1;
}
void ssx3_native_audio_pulse_short_write(void *owner,int cancel_result)
{
 ssx3_native_audio_host *h=owner;if(!h)return;
 ma_mutex_lock(&h->state);
 if(h->pending_frames){h->abort(h->owner);h->pending_frames=0;h->pending_error=0;}
 h->fault=1;
 h->native_error=cancel_result<0?cancel_result:SSX3_NATIVE_HOST_UNSUPPORTED;
 atomic_store(&h->snapshot_fault,SSX3_NATIVE_HOST_FAULT);
 ma_mutex_unlock(&h->state);
}
void ssx3_native_audio_pulse_backend_failure(void *owner)
{
 ssx3_native_audio_host *h=owner;if(!h)return;
 ma_mutex_lock(&h->state);
 if(h->pending_frames){h->abort(h->owner);h->pending_frames=0;h->pending_error=0;}
 h->fault=1;h->native_error=SSX3_NATIVE_HOST_DEVICE;
 atomic_store(&h->snapshot_fault,SSX3_NATIVE_HOST_FAULT);ma_mutex_unlock(&h->state);
}
static void fresh_timing_ready(pa_stream *stream,int success,void *owner)
{
 ssx3_native_audio_host *h=owner;ma_mutex_lock(&h->state);
 const pa_timing_info *info=success?h->pulse_get_info(stream):NULL;
 unsigned bpf=ma_get_bytes_per_frame(h->device.playback.internalFormat,h->device.playback.internalChannels);
 int valid=info&&bpf&&!info->read_index_corrupt&&info->read_index>=0&&
  !info->write_index_corrupt&&info->write_index>=0&&
  (uint64_t)info->read_index%bpf==0&&(uint64_t)info->write_index%bpf==0&&
  h->pulse_timing_epoch==atomic_load_explicit(&h->submission_epoch,memory_order_relaxed);
 h->pulse_timing_pending=0;
 atomic_fetch_add_explicit(&h->snapshot_sequence,1,memory_order_acq_rel);
 if(valid){
  atomic_store_explicit(&h->snapshot_read,(uint64_t)info->read_index/bpf,memory_order_relaxed);
  atomic_store_explicit(&h->snapshot_write,(uint64_t)info->write_index/bpf,memory_order_relaxed);
  atomic_store_explicit(&h->snapshot_position_epoch,atomic_load_explicit(&h->submission_epoch,memory_order_relaxed),memory_order_relaxed);
 }
 atomic_store_explicit(&h->snapshot_positions,valid,memory_order_relaxed);
 atomic_fetch_add_explicit(&h->snapshot_sequence,1,memory_order_release);
 ma_mutex_unlock(&h->state);
}
/* Called only on miniaudio's Pulse mainloop thread, before application render.
 * Pulse's timing reports hardware playback, not the amount handed to it. */
static void sample_playback_position(ssx3_native_audio_host *h,uint32_t frames)
{
 if(!h->pulse_get_time)return;
 pa_stream *stream=(pa_stream *)h->device.pulse.pStreamPlayback;
 pa_usec_t usec;int sampled=0;h->timing_valid=0;
 if(stream&&h->pulse_get_time(stream,&usec)==0&&usec<=UINT64_MAX/48000u){
  h->playback_frames=(uint64_t)usec*48000u/1000000u;h->timing_valid=1;sampled=1;
 }
 pa_usec_t latency;int negative=0;h->latency_valid=0;
 if(stream&&sampled&&h->pulse_get_latency(stream,&latency,&negative)==0&&!negative&&latency<=(UINT64_MAX-999999u)/48000u){
  h->queued_frames=((uint64_t)latency*48000u+999999u)/1000000u;h->latency_valid=1;
 }
 /* Publish only actual sampled host facts, without requiring the source
  * actor to acquire the callback's state/control mutexes. */
 atomic_fetch_add_explicit(&h->snapshot_sequence,1,memory_order_acq_rel);
 if(h->timing_valid&&h->latency_valid){
  atomic_store_explicit(&h->snapshot_played,h->playback_frames,memory_order_relaxed);
  atomic_store_explicit(&h->snapshot_queued,h->queued_frames,memory_order_relaxed);
 }
 atomic_store_explicit(&h->snapshot_timing,h->timing_valid&&h->latency_valid?1:0,memory_order_relaxed);
 atomic_fetch_add_explicit(&h->snapshot_sequence,1,memory_order_release);
 /* The host remains alive until device teardown joins the detached timing
  * callback. Frame requests throttle queries only; they do not signal audio
  * completion or substitute for a measured position. */
 if(stream&&frames>=h->timing_request_frames&&!h->pulse_timing_pending){
  h->pulse_timing_epoch=atomic_load_explicit(&h->submission_epoch,memory_order_relaxed);
  h->pulse_timing_pending=1;
  pa_operation *op=h->pulse_update(stream,fresh_timing_ready,h);
  if(op){h->pulse_unref(op);h->timing_request_frames=1024;}
  else{h->pulse_timing_pending=0;h->timing_request_frames=0;}
 }else if(stream&&frames<h->timing_request_frames){
  h->timing_request_frames-=frames;
 }
}
#endif
static void host_callback(ma_device *device,void *output,const void *input,ma_uint32 frames){
 /* Miniaudio owns this thread. Establish the same fixed native policy once
  * before its first game mixer call, without callback save/restore windows. */
 static _Thread_local int numeric_policy;
 (void)input;
 ssx3_native_audio_host *h=device?device->pUserData:NULL;
 if(!h||!output||!frames)return;
 memset(output,0,(size_t)frames*4u);
 ma_mutex_lock(&h->state);
 if(h->closed||!h->running||h->fault){ma_mutex_unlock(&h->state);return;}
 if(!numeric_policy)numeric_policy=ssx3_native_numeric_thread_init()?1:-1;
 if(numeric_policy<0){h->fault=1;h->native_error=SSX3_NATIVE_HOST_FAULT;
  atomic_store(&h->snapshot_fault,SSX3_NATIVE_HOST_FAULT);ma_mutex_unlock(&h->state);return;}
#if defined(__linux__) && defined(MA_SUPPORT_PULSEAUDIO)
 sample_playback_position(h,frames);
#endif
 size_t at=0;
 if(h->pending_frames){
  /* Pulse reentered without completing the previous transaction. This is
   * still its owning backend thread: release the real uncommitted loans. */
  h->abort(h->owner);h->pending_frames=0;h->pending_error=0;
  h->fault=1;h->native_error=SSX3_NATIVE_HOST_BUSY;atomic_store(&h->snapshot_fault,SSX3_NATIVE_HOST_FAULT);ma_mutex_unlock(&h->state);return;
 }
 /* The engine admits exactly one block per actual Pulse write. */
 if(frames!=256){h->fault=1;h->native_error=SSX3_NATIVE_HOST_UNSUPPORTED;
  atomic_store(&h->snapshot_fault,SSX3_NATIVE_HOST_FAULT);ma_mutex_unlock(&h->state);return;}
 while(at<frames){
  size_t n=(size_t)frames-at;if(n>256)n=256;
  if(UINT64_MAX-h->rendered<n){h->fault=1;h->native_error=SSX3_NATIVE_HOST_FAULT;atomic_store(&h->snapshot_fault,SSX3_NATIVE_HOST_FAULT);break;}
  int16_t pcm[512];size_t done=0;int r=h->render(h->owner,pcm,n,&done);
  if(done>n){h->abort(h->owner);h->fault=1;h->native_error=SSX3_NATIVE_HOST_INVALID;atomic_store(&h->snapshot_fault,SSX3_NATIVE_HOST_FAULT);break;}
  if(r==SSX3_NATIVE_RENDER_IDLE){
   if(done){h->abort(h->owner);h->fault=1;h->native_error=SSX3_NATIVE_HOST_INVALID;atomic_store(&h->snapshot_fault,SSX3_NATIVE_HOST_FAULT);}
   break;
  }
  if(done){
   memcpy((unsigned char *)output+at*4u,pcm,done*4u);h->pending_frames=done;at+=done;
   /* A transaction keeps the engine's source/effect ownership until the
    * backend reports this buffer's actual pa_stream_write result. */
   h->pending_error=r;
  }
 if(r){if(!h->pending_frames){h->fault=1;h->native_error=r;atomic_store(&h->snapshot_fault,SSX3_NATIVE_HOST_FAULT);}break;}
  if(done<n){if(h->underflows!=UINT64_MAX)h->underflows++;break;}
 }
 ma_mutex_unlock(&h->state);
}
/* Called by the private pinned Pulse backend immediately after its actual
 * pa_stream_write. It runs on the same backend thread as host_callback. */
void ssx3_native_audio_pulse_submission(void *owner,ma_uint32 frames,int result)
{
 ssx3_native_audio_host *h=owner;if(!h)return;
 ma_mutex_lock(&h->state);
 if(result<0){
  if(h->pending_frames){h->abort(h->owner);h->pending_frames=0;}
  h->fault=1;h->native_error=result;atomic_store(&h->snapshot_fault,SSX3_NATIVE_HOST_FAULT);
 }else{
  uint64_t old=atomic_load_explicit(&h->accepted_frames,memory_order_relaxed);
  if(old>UINT64_MAX-frames){
   if(h->pending_frames){h->abort(h->owner);h->pending_frames=0;}
   h->fault=1;h->native_error=SSX3_NATIVE_HOST_FAULT;atomic_store(&h->snapshot_fault,SSX3_NATIVE_HOST_FAULT);
  }else{
   atomic_fetch_add_explicit(&h->submission_sequence,1,memory_order_acq_rel);
   atomic_store_explicit(&h->accepted_frames,old+frames,memory_order_relaxed);
   atomic_fetch_add_explicit(&h->submission_sequence,1,memory_order_release);
   if(h->pending_frames){
    size_t done=h->pending_frames;h->pending_frames=0;
    int error=h->commit(h->owner,done);if(!error)error=h->pending_error;h->pending_error=0;
    if(error){h->fault=1;h->native_error=error;atomic_store(&h->snapshot_fault,SSX3_NATIVE_HOST_FAULT);}
    else h->rendered+=done;
   }
  }
 }
 ma_mutex_unlock(&h->state);
}
int ssx3_native_audio_host_accepted_frames(ssx3_native_audio_host *h,uint64_t *frames)
{
 uint64_t epoch;return ssx3_native_audio_host_submission_position(h,&epoch,frames);
}
int ssx3_native_audio_host_submission_position(ssx3_native_audio_host *h,uint64_t *epoch,uint64_t *frames)
{
 if(!h||!epoch||!frames)return SSX3_NATIVE_HOST_INVALID;
 if(atomic_load_explicit(&h->snapshot_fault,memory_order_acquire))return SSX3_NATIVE_HOST_FAULT;
 unsigned before=atomic_load_explicit(&h->submission_sequence,memory_order_acquire);
 if(before&1u)return SSX3_NATIVE_CURSOR_NOT_READY;
 uint64_t e=atomic_load_explicit(&h->submission_epoch,memory_order_relaxed);
 uint64_t n=atomic_load_explicit(&h->accepted_frames,memory_order_relaxed);
 unsigned after=atomic_load_explicit(&h->submission_sequence,memory_order_acquire);
 if(before!=after)return SSX3_NATIVE_CURSOR_NOT_READY;
 *epoch=e;*frames=n;return SSX3_NATIVE_HOST_OK;
}
int ssx3_native_audio_host_submission_origin(ssx3_native_audio_host *h,uint64_t *epoch,uint64_t *frame)
{
 if(!h||!epoch||!frame)return SSX3_NATIVE_HOST_INVALID;
 if(atomic_load_explicit(&h->snapshot_fault,memory_order_acquire))return SSX3_NATIVE_HOST_FAULT;
 unsigned before=atomic_load_explicit(&h->submission_sequence,memory_order_acquire);
 if(before&1u)return SSX3_NATIVE_CURSOR_NOT_READY;
 int valid=atomic_load_explicit(&h->submission_origin_valid,memory_order_relaxed);
 uint64_t e=atomic_load_explicit(&h->submission_epoch,memory_order_relaxed);
 uint64_t origin=atomic_load_explicit(&h->submission_origin,memory_order_relaxed);
 unsigned after=atomic_load_explicit(&h->submission_sequence,memory_order_acquire);
 if(before!=after||!valid)return SSX3_NATIVE_CURSOR_NOT_READY;
 *epoch=e;*frame=origin;return SSX3_NATIVE_HOST_OK;
}
int ssx3_native_audio_host_fresh_read_position(ssx3_native_audio_host *h,uint64_t *epoch,uint64_t *frame)
{
 if(!h||!epoch||!frame)return SSX3_NATIVE_HOST_INVALID;
 if(atomic_load_explicit(&h->snapshot_fault,memory_order_acquire))return SSX3_NATIVE_HOST_FAULT;
 unsigned before=atomic_load_explicit(&h->snapshot_sequence,memory_order_acquire);
 if(before&1u)return SSX3_NATIVE_CURSOR_NOT_READY;
 int valid=atomic_load_explicit(&h->snapshot_positions,memory_order_relaxed);
 uint64_t e=atomic_load_explicit(&h->snapshot_position_epoch,memory_order_relaxed);
 uint64_t position=atomic_load_explicit(&h->snapshot_read,memory_order_relaxed);
 unsigned after=atomic_load_explicit(&h->snapshot_sequence,memory_order_acquire);
 if(before!=after||!valid)return SSX3_NATIVE_CURSOR_NOT_READY;
 *epoch=e;*frame=position;return SSX3_NATIVE_HOST_OK;
}
int ssx3_native_audio_host_create(ssx3_native_audio_host **out,ssx3_native_audio_render render,ssx3_native_audio_commit commit,ssx3_native_audio_abort abort,void *owner){
 if(!out||*out||!render||!commit||!abort||!owner)return SSX3_NATIVE_HOST_INVALID;
 ssx3_native_audio_host *h=calloc(1,sizeof(*h));if(!h)return SSX3_NATIVE_HOST_NOMEM;
 atomic_init(&h->accepted_frames,0);atomic_init(&h->submission_epoch,0);atomic_init(&h->submission_sequence,0);
 atomic_init(&h->submission_origin,0);atomic_init(&h->submission_origin_valid,0);
 atomic_init(&h->snapshot_sequence,0);atomic_init(&h->snapshot_played,0);atomic_init(&h->snapshot_queued,0);
 atomic_init(&h->snapshot_read,0);atomic_init(&h->snapshot_write,0);atomic_init(&h->snapshot_timing,0);
 atomic_init(&h->snapshot_position_epoch,0);
 atomic_init(&h->snapshot_positions,0);atomic_init(&h->snapshot_fault,0);
 int failure=SSX3_NATIVE_HOST_DEVICE;
 ma_result r=ma_mutex_init(&h->control);if(r!=MA_SUCCESS){free(h);return SSX3_NATIVE_HOST_DEVICE;}
 r=ma_mutex_init(&h->state);if(r!=MA_SUCCESS){ma_mutex_uninit(&h->control);free(h);return SSX3_NATIVE_HOST_DEVICE;}
 h->render=render;h->commit=commit;h->abort=abort;h->owner=owner;
#ifdef SSX3_NATIVE_AUDIO_TEST_SINK
 ma_backend backend=ma_backend_null;r=ma_context_init(&backend,1,NULL,&h->context);
#else
 r=ma_context_init(NULL,0,NULL,&h->context);
#endif
 if(r!=MA_SUCCESS)goto fail;
 h->context_live=1;
#ifndef SSX3_NATIVE_AUDIO_TEST_SINK
 if(h->context.backend==ma_backend_null)goto fail;
#endif
 ma_device_config cfg=ma_device_config_init(ma_device_type_playback);
 cfg.playback.format=ma_format_s16;cfg.playback.channels=2;cfg.sampleRate=48000;
 cfg.periodSizeInFrames=256;cfg.dataCallback=host_callback;cfg.pUserData=h;
 r=ma_device_init(&h->context,&cfg,&h->device);if(r!=MA_SUCCESS)goto fail;
 h->device_live=1;
 if(h->device.playback.format!=ma_format_s16||h->device.playback.channels!=2||
    h->device.sampleRate!=48000||ma_device_is_started(&h->device))goto fail;
 if(h->context.backend!=ma_backend_pulseaudio||!h->device.playback.converter.isPassthrough){failure=SSX3_NATIVE_HOST_UNSUPPORTED;goto fail;}
#if defined(__linux__) && defined(MA_SUPPORT_PULSEAUDIO)
 if(h->context.backend==ma_backend_pulseaudio){
  h->pulse_library=dlopen("libpulse.so.0",RTLD_NOW|RTLD_LOCAL);
  if(h->pulse_library){
   void *p=dlsym(h->pulse_library,"pa_stream_get_time");memcpy(&h->pulse_get_time,&p,sizeof(p));
   p=dlsym(h->pulse_library,"pa_stream_get_latency");memcpy(&h->pulse_get_latency,&p,sizeof(p));
   p=dlsym(h->pulse_library,"pa_stream_get_timing_info");memcpy(&h->pulse_get_info,&p,sizeof(p));
   p=dlsym(h->pulse_library,"pa_stream_update_timing_info");memcpy(&h->pulse_update,&p,sizeof(p));
   p=dlsym(h->pulse_library,"pa_operation_unref");memcpy(&h->pulse_unref,&p,sizeof(p));
   p=dlsym(h->pulse_library,"pa_operation_cancel");memcpy(&h->pulse_cancel,&p,sizeof(p));
   p=dlsym(h->pulse_library,"pa_operation_get_state");memcpy(&h->pulse_op_state,&p,sizeof(p));
   p=dlsym(h->pulse_library,"pa_mainloop_iterate");memcpy(&h->pulse_iterate,&p,sizeof(p));
   p=dlsym(h->pulse_library,"pa_stream_set_underflow_callback");memcpy(&h->pulse_set_underflow,&p,sizeof(p));
   if(!h->pulse_get_time||!h->pulse_get_latency||!h->pulse_get_info||!h->pulse_update||!h->pulse_unref){dlclose(h->pulse_library);h->pulse_library=NULL;h->pulse_get_time=NULL;h->pulse_get_latency=NULL;h->pulse_get_info=NULL;h->pulse_update=NULL;h->pulse_unref=NULL;}
   if(h->pulse_library&&h->pulse_set_underflow)
    h->pulse_set_underflow((pa_stream *)h->device.pulse.pStreamPlayback,pulse_underflow,h);
  }
 }
#endif
 *out=h;return SSX3_NATIVE_HOST_OK;
fail:
 if(h->device_live)ma_device_uninit(&h->device);
 if(h->context_live)ma_context_uninit(&h->context);
 ma_mutex_uninit(&h->state);ma_mutex_uninit(&h->control);free(h);return failure;
}
int ssx3_native_audio_host_start(ssx3_native_audio_host *h){
 if(!h)return SSX3_NATIVE_HOST_INVALID;
 ma_mutex_lock(&h->control);ma_mutex_lock(&h->state);
 if(h->closing||h->closed||h->fault||h->running||!h->device_live){int r=h->fault?SSX3_NATIVE_HOST_FAULT:SSX3_NATIVE_HOST_BUSY;ma_mutex_unlock(&h->state);ma_mutex_unlock(&h->control);return r;}
 ma_mutex_unlock(&h->state);
#if defined(__linux__) && defined(MA_SUPPORT_PULSEAUDIO)
 if(!h->pulse_set_underflow){ma_mutex_unlock(&h->control);return SSX3_NATIVE_HOST_UNSUPPORTED;}
 int origin=prepare_submission_origin(h);
 if(origin){ma_mutex_unlock(&h->control);return origin;}
#else
 ma_mutex_unlock(&h->control);return SSX3_NATIVE_HOST_UNSUPPORTED;
#endif
 /* start may invoke a real prefill callback before returning. */
 ma_mutex_lock(&h->state);h->running=1;ma_mutex_unlock(&h->state);
 ma_result r=ma_device_start(&h->device);
 ma_mutex_lock(&h->state);
 if(r!=MA_SUCCESS){h->running=ma_device_is_started(&h->device)?1:0;h->fault=1;h->native_error=(int)r;atomic_store(&h->snapshot_fault,SSX3_NATIVE_HOST_FAULT);}
 int fault=h->fault;ma_mutex_unlock(&h->state);
 ma_mutex_unlock(&h->control);return r!=MA_SUCCESS?SSX3_NATIVE_HOST_DEVICE:fault?SSX3_NATIVE_HOST_FAULT:SSX3_NATIVE_HOST_OK;
}
int ssx3_native_audio_host_stop(ssx3_native_audio_host *h){
 if(!h)return SSX3_NATIVE_HOST_INVALID;
 ma_mutex_lock(&h->control);if(h->closed||h->closing||!h->device_live){ma_mutex_unlock(&h->control);return SSX3_NATIVE_HOST_BUSY;}
 /* stop waits for the real callback and may drain; never hold state here. */
 ma_result r=ma_device_stop(&h->device);
 ma_mutex_lock(&h->state);
 if(r==MA_SUCCESS){h->running=0;
  atomic_fetch_add_explicit(&h->submission_sequence,1,memory_order_acq_rel);
  atomic_fetch_add_explicit(&h->submission_epoch,1,memory_order_relaxed);
  atomic_store_explicit(&h->accepted_frames,0,memory_order_relaxed);
  atomic_store_explicit(&h->submission_origin_valid,0,memory_order_relaxed);
  atomic_fetch_add_explicit(&h->submission_sequence,1,memory_order_release);
#if defined(__linux__) && defined(MA_SUPPORT_PULSEAUDIO)
  h->timing_valid=0;h->latency_valid=0;h->stream_positions_valid=0;h->timing_request_frames=0;
  atomic_fetch_add_explicit(&h->snapshot_sequence,1,memory_order_acq_rel);
  atomic_store_explicit(&h->snapshot_timing,0,memory_order_relaxed);
  atomic_store_explicit(&h->snapshot_positions,0,memory_order_relaxed);
  atomic_fetch_add_explicit(&h->snapshot_sequence,1,memory_order_release);
#endif
 }else {h->fault=1;h->native_error=(int)r;atomic_store(&h->snapshot_fault,SSX3_NATIVE_HOST_FAULT);}
 ma_mutex_unlock(&h->state);ma_mutex_unlock(&h->control);
 return r==MA_SUCCESS?SSX3_NATIVE_HOST_OK:SSX3_NATIVE_HOST_DEVICE;
}
int ssx3_native_audio_host_get_status(ssx3_native_audio_host *h,ssx3_native_audio_host_status *out){
 if(!h||!out)return SSX3_NATIVE_HOST_INVALID;
 ma_mutex_lock(&h->control);ma_mutex_lock(&h->state);
 if(h->running&&!h->closed&&h->device_live&&!ma_device_is_started(&h->device)){h->fault=1;if(!h->native_error)h->native_error=SSX3_NATIVE_HOST_DEVICE;}
 *out=(ssx3_native_audio_host_status){h->rendered,h->underflows,h->running,h->closed,h->fault,h->native_error};
 ma_mutex_unlock(&h->state);ma_mutex_unlock(&h->control);return SSX3_NATIVE_HOST_OK;
}
int ssx3_native_audio_host_playback_position(ssx3_native_audio_host *h,uint64_t *frames){
 if(!h||!frames)return SSX3_NATIVE_HOST_INVALID;
 ma_mutex_lock(&h->control);ma_mutex_lock(&h->state);
 int result=SSX3_NATIVE_CURSOR_UNSUPPORTED;
#if defined(__linux__) && defined(MA_SUPPORT_PULSEAUDIO)
 if(h->pulse_get_time){result=h->timing_valid?SSX3_NATIVE_HOST_OK:SSX3_NATIVE_CURSOR_NOT_READY;
  if(h->timing_valid)*frames=h->playback_frames;}
#endif
 if(h->closed||h->closing||!h->device_live)result=SSX3_NATIVE_HOST_BUSY;
 else if(h->fault)result=SSX3_NATIVE_HOST_FAULT;
 ma_mutex_unlock(&h->state);ma_mutex_unlock(&h->control);return result;
}
int ssx3_native_audio_host_playback_timing(ssx3_native_audio_host *h,uint64_t *frames,uint64_t *queued_frames){
 if(!h||!frames||!queued_frames)return SSX3_NATIVE_HOST_INVALID;
 if(atomic_load_explicit(&h->snapshot_fault,memory_order_acquire))return SSX3_NATIVE_HOST_FAULT;
#if defined(__linux__) && defined(MA_SUPPORT_PULSEAUDIO)
 if(!h->pulse_get_time)return SSX3_NATIVE_CURSOR_UNSUPPORTED;
 unsigned before=atomic_load_explicit(&h->snapshot_sequence,memory_order_acquire);
 if(before&1u)return SSX3_NATIVE_CURSOR_NOT_READY;
 int valid=atomic_load_explicit(&h->snapshot_timing,memory_order_relaxed);
 uint64_t played=atomic_load_explicit(&h->snapshot_played,memory_order_relaxed);
 uint64_t queued=atomic_load_explicit(&h->snapshot_queued,memory_order_relaxed);
 unsigned after=atomic_load_explicit(&h->snapshot_sequence,memory_order_acquire);
 if(before!=after||!valid)return SSX3_NATIVE_CURSOR_NOT_READY;
 *frames=played;*queued_frames=queued;return SSX3_NATIVE_HOST_OK;
#else
 return SSX3_NATIVE_CURSOR_UNSUPPORTED;
#endif
}
int ssx3_native_audio_host_stream_positions(ssx3_native_audio_host *h,uint64_t *read_frames,uint64_t *write_frames){
 if(!h||!read_frames||!write_frames)return SSX3_NATIVE_HOST_INVALID;
 if(atomic_load_explicit(&h->snapshot_fault,memory_order_acquire))return SSX3_NATIVE_HOST_FAULT;
#if defined(__linux__) && defined(MA_SUPPORT_PULSEAUDIO)
 if(!h->pulse_get_info||h->device.playback.internalSampleRate!=48000)return SSX3_NATIVE_CURSOR_UNSUPPORTED;
 unsigned before=atomic_load_explicit(&h->snapshot_sequence,memory_order_acquire);
 if(before&1u)return SSX3_NATIVE_CURSOR_NOT_READY;
 int valid=atomic_load_explicit(&h->snapshot_positions,memory_order_relaxed);
 uint64_t read=atomic_load_explicit(&h->snapshot_read,memory_order_relaxed);
 uint64_t write=atomic_load_explicit(&h->snapshot_write,memory_order_relaxed);
 unsigned after=atomic_load_explicit(&h->snapshot_sequence,memory_order_acquire);
 if(before!=after||!valid)return SSX3_NATIVE_CURSOR_NOT_READY;
 *read_frames=read;*write_frames=write;return SSX3_NATIVE_HOST_OK;
#else
 return SSX3_NATIVE_CURSOR_UNSUPPORTED;
#endif
}
int ssx3_native_audio_host_close(ssx3_native_audio_host *h){
 if(!h)return SSX3_NATIVE_HOST_INVALID;
 ma_mutex_lock(&h->control);if(h->closed){ma_mutex_unlock(&h->control);return SSX3_NATIVE_HOST_BUSY;}
 h->closing=1;
 /* Device uninit joins callbacks. No state lock is held while it waits. */
 if(h->device_live){ma_device_uninit(&h->device);h->device_live=0;}
#if defined(__linux__) && defined(MA_SUPPORT_PULSEAUDIO)
 if(h->pulse_library){dlclose(h->pulse_library);h->pulse_library=NULL;h->pulse_get_time=NULL;}
#endif
 ma_mutex_lock(&h->state);h->running=0;ma_mutex_unlock(&h->state);
 if(h->context_live){ma_result r=ma_context_uninit(&h->context);if(r!=MA_SUCCESS){ma_mutex_unlock(&h->control);return SSX3_NATIVE_HOST_DEVICE;}h->context_live=0;}
 ma_mutex_lock(&h->state);h->closed=1;ma_mutex_unlock(&h->state);
 ma_mutex_unlock(&h->control);return SSX3_NATIVE_HOST_OK;
}
int ssx3_native_audio_host_destroy(ssx3_native_audio_host **owner){
 if(!owner||!*owner)return SSX3_NATIVE_HOST_INVALID;
 ssx3_native_audio_host *h=*owner;if(!h->closed)return SSX3_NATIVE_HOST_BUSY;
 ma_mutex_uninit(&h->state);ma_mutex_uninit(&h->control);*owner=NULL;free(h);return SSX3_NATIVE_HOST_OK;
}

