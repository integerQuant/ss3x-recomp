#include "native_renderer_numeric.h"
#include "native_audio_host.h"
#include "miniaudio.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

/* Device API only: no miniaudio engine, voice, spatializer or effect graph.
 * The callbacks see exactly 48 kHz, stereo, signed 16-bit output. */
struct ssx3_native_audio_host {
 ma_context context;ma_device device;ma_mutex control,state;
 ssx3_native_audio_render render;ssx3_native_audio_commit commit;void *owner;
 uint64_t rendered,underflows;
 int running,closing,closed,fault,native_error,context_live,device_live;
};
static void host_callback(ma_device *device,void *output,const void *input,ma_uint32 frames){
 (void)input;
 ssx3_native_audio_host *h=device?device->pUserData:NULL;
 if(!h||!output||!frames)return;
 memset(output,0,(size_t)frames*4u);
 ma_mutex_lock(&h->state);
 if(h->closed||!h->running||h->fault){ma_mutex_unlock(&h->state);return;}
 static _Thread_local int numeric_policy;
 if(!numeric_policy)numeric_policy=ssx3_native_numeric_thread_init()?1:-1;
 if(numeric_policy<0){h->fault=1;h->native_error=SSX3_NATIVE_HOST_FAULT;ma_mutex_unlock(&h->state);return;}
 size_t at=0;
 while(at<frames){
  size_t n=(size_t)frames-at;if(n>256)n=256;
  if(UINT64_MAX-h->rendered<n){h->fault=1;h->native_error=SSX3_NATIVE_HOST_FAULT;break;}
  int16_t pcm[512];size_t done=0;int r=h->render(h->owner,pcm,n,&done);
  if(done>n){h->fault=1;h->native_error=SSX3_NATIVE_HOST_INVALID;break;}
  if(r==SSX3_NATIVE_RENDER_IDLE){
   if(done){h->fault=1;h->native_error=SSX3_NATIVE_HOST_INVALID;}
   break;
  }
  if(done){
   memcpy((unsigned char *)output+at*4u,pcm,done*4u);h->rendered+=done;at+=done;
   int c=h->commit(h->owner,done);
   if(c){h->fault=1;h->native_error=c;break;}
  }
  if(r){h->fault=1;h->native_error=r;break;}
  if(done<n){if(h->underflows!=UINT64_MAX)h->underflows++;break;}
 }
 ma_mutex_unlock(&h->state);
}
int ssx3_native_audio_host_create(ssx3_native_audio_host **out,ssx3_native_audio_render render,ssx3_native_audio_commit commit,void *owner){
 if(!out||*out||!render||!commit||!owner)return SSX3_NATIVE_HOST_INVALID;
 ssx3_native_audio_host *h=calloc(1,sizeof(*h));if(!h)return SSX3_NATIVE_HOST_NOMEM;
 ma_result r=ma_mutex_init(&h->control);if(r!=MA_SUCCESS){free(h);return SSX3_NATIVE_HOST_DEVICE;}
 r=ma_mutex_init(&h->state);if(r!=MA_SUCCESS){ma_mutex_uninit(&h->control);free(h);return SSX3_NATIVE_HOST_DEVICE;}
 h->render=render;h->commit=commit;h->owner=owner;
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
 *out=h;return SSX3_NATIVE_HOST_OK;
fail:
 if(h->device_live)ma_device_uninit(&h->device);
 if(h->context_live)ma_context_uninit(&h->context);
 ma_mutex_uninit(&h->state);ma_mutex_uninit(&h->control);free(h);return SSX3_NATIVE_HOST_DEVICE;
}
int ssx3_native_audio_host_start(ssx3_native_audio_host *h){
 if(!h)return SSX3_NATIVE_HOST_INVALID;
 ma_mutex_lock(&h->control);ma_mutex_lock(&h->state);
 if(h->closing||h->closed||h->fault||h->running||!h->device_live){int r=h->fault?SSX3_NATIVE_HOST_FAULT:SSX3_NATIVE_HOST_BUSY;ma_mutex_unlock(&h->state);ma_mutex_unlock(&h->control);return r;}
 /* start may invoke a real prefill callback before returning. */
 h->running=1;ma_mutex_unlock(&h->state);
 ma_result r=ma_device_start(&h->device);
 ma_mutex_lock(&h->state);
 if(r!=MA_SUCCESS){h->running=ma_device_is_started(&h->device)?1:0;h->fault=1;h->native_error=(int)r;}
 int fault=h->fault;ma_mutex_unlock(&h->state);
 ma_mutex_unlock(&h->control);return r!=MA_SUCCESS?SSX3_NATIVE_HOST_DEVICE:fault?SSX3_NATIVE_HOST_FAULT:SSX3_NATIVE_HOST_OK;
}
int ssx3_native_audio_host_stop(ssx3_native_audio_host *h){
 if(!h)return SSX3_NATIVE_HOST_INVALID;
 ma_mutex_lock(&h->control);if(h->closed||h->closing||!h->device_live){ma_mutex_unlock(&h->control);return SSX3_NATIVE_HOST_BUSY;}
 /* stop waits for the real callback and may drain; never hold state here. */
 ma_result r=ma_device_stop(&h->device);
 ma_mutex_lock(&h->state);
 if(r==MA_SUCCESS)h->running=0;else {h->fault=1;h->native_error=(int)r;}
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
int ssx3_native_audio_host_close(ssx3_native_audio_host *h){
 if(!h)return SSX3_NATIVE_HOST_INVALID;
 ma_mutex_lock(&h->control);if(h->closed){ma_mutex_unlock(&h->control);return SSX3_NATIVE_HOST_BUSY;}
 h->closing=1;
 /* Device uninit joins callbacks. No state lock is held while it waits. */
 if(h->device_live){ma_device_uninit(&h->device);h->device_live=0;}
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

