#include "audio/device/engine.h"
#include "platform/common/audio_host.h"
#include <pthread.h>
#include "runtime/audio/pcm_ring.h"
#include "runtime/audio/mono_voice.h"
#include "runtime/audio/mono_linear.h"
#include "runtime/audio/voice_filter.h"
#include "runtime/audio/attenuation.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>

struct ssx3_native_audio_voice {
 struct ssx3_native_audio_voice *next;
 ssx3_native_audio_source source;
 uint32_t cursor,loop_start,loop_length;
 size_t bytes;void *backing;
 ssx3_native_audio_format format;
 int fault,native_error;unsigned active,partial_backing;
 struct ssx3_native_audio_engine *engine;unsigned participating;
 ssx3_pcm_ring_source ring;ssx3_pcm_ring_state ring_state;ssx3_pcm_ring_ticket ring_ticket;
 ssx3_mono_source mono;ssx3_mono_state mono_state;ssx3_mono_ticket mono_ticket;
 ssx3_mono_linear *pitch;int32_t pitch_q12;uint64_t pitch_ticket;unsigned pitch_pending;float pitch_samples[256];
 size_t reserved;unsigned is_ring,routes_valid;int16_t samples[256*6];
 native_voice_filter *filter;float filtered_samples[256];
 ssx3_sdk_attenuation_input controls;
 _Atomic unsigned origin_sequence,origin_valid;
 _Atomic uint64_t origin_epoch,origin_accepted;
 _Atomic uint32_t origin_voice_frame;
 _Atomic uint64_t input_position;
 uint64_t origin_next;unsigned origin_broken;
};
struct ssx3_native_audio_engine {
 pthread_mutex_t mutex;ssx3_native_audio_backing backing;
 ssx3_native_audio_host *host;ssx3_native_audio_voice *voices;
 unsigned closing,host_closed,graph_set,graph_started,pending;
 ssx3_native_audio_graph graph;void *operation;
};
int ssx3_native_audio_voice_input_position(ssx3_native_audio_voice *v,uint32_t *bytes)
{
 if(!v||!bytes)return SSX3_NATIVE_HOST_INVALID;
 /* This is the actual published input-consumption position. The previous
  * value stays valid while an accepted transaction is being committed. */
 uint64_t accepted;
 if(ssx3_native_audio_host_accepted_frames(v->engine->host,&accepted)==SSX3_NATIVE_HOST_FAULT)return SSX3_NATIVE_HOST_FAULT;
 uint64_t value=atomic_load_explicit(&v->input_position,memory_order_acquire);
 if(!(value>>63))return SSX3_NATIVE_CURSOR_NOT_READY;
 *bytes=(uint32_t)value;return SSX3_NATIVE_HOST_OK;
}
int ssx3_native_audio_engine_playback_timing(ssx3_native_audio_engine *e,uint64_t *played,uint64_t *queued)
{
 if(!e||!played||!queued)return SSX3_NATIVE_HOST_INVALID;
 /* Do not hold the engine mutex across a host operation: the host may be
  * joining a callback which itself needs this mutex. */
 return ssx3_native_audio_host_playback_timing(e->host,played,queued);
}
int ssx3_native_audio_engine_stream_positions(ssx3_native_audio_engine *e,uint64_t *read,uint64_t *write)
{
 if(!e||!read||!write)return SSX3_NATIVE_HOST_INVALID;
 return ssx3_native_audio_host_stream_positions(e->host,read,write);
}
int ssx3_native_audio_engine_submission_origin(ssx3_native_audio_engine *e,uint64_t *epoch,uint64_t *frame)
{
 if(!e||!epoch||!frame)return SSX3_NATIVE_HOST_INVALID;
 return ssx3_native_audio_host_submission_origin(e->host,epoch,frame);
}
int ssx3_native_audio_engine_submission_position(ssx3_native_audio_engine *e,uint64_t *epoch,uint64_t *frames)
{
 if(!e||!epoch||!frames)return SSX3_NATIVE_HOST_INVALID;
 return ssx3_native_audio_host_submission_position(e->host,epoch,frames);
}
int ssx3_native_audio_engine_fresh_read_position(ssx3_native_audio_engine *e,uint64_t *epoch,uint64_t *frame)
{
 if(!e||!epoch||!frame)return SSX3_NATIVE_HOST_INVALID;
 return ssx3_native_audio_host_fresh_read_position(e->host,epoch,frame);
}
static int voice_read(void *owner,uint64_t off,void *dest,size_t bytes,size_t *actual){
 ssx3_native_audio_voice *v=owner;
 return v->engine->backing.read(v->engine->backing.owner,v->engine->operation,v->backing,off,dest,bytes,actual);
}
static void abort_pitch(ssx3_native_audio_engine *e){
 for(ssx3_native_audio_voice *v=e->voices;v;v=v->next)if(v->pitch_pending){
  (void)ssx3_mono_linear_abort(v->pitch,v->pitch_ticket);v->pitch_pending=0;
 }
}
static void end_operations(ssx3_native_audio_engine *e){
 if(e->operation){e->backing.end(e->backing.owner,e->operation);e->operation=NULL;}
 for(ssx3_native_audio_voice *v=e->voices;v;v=v->next){v->reserved=0;v->participating=0;}
}
static void clear_origin(ssx3_native_audio_voice *v){
 v->origin_next=0;v->origin_broken=0;
 atomic_fetch_add_explicit(&v->origin_sequence,1,memory_order_acq_rel);
 atomic_store_explicit(&v->origin_valid,0,memory_order_relaxed);
 atomic_fetch_add_explicit(&v->origin_sequence,1,memory_order_release);
}
int ssx3_native_audio_voice_accepted_origin(ssx3_native_audio_voice *v,uint64_t *epoch,uint64_t *accepted,uint32_t *frame){
 if(!v||!epoch||!accepted||!frame)return SSX3_NATIVE_HOST_INVALID;
 if(!v->is_ring)return SSX3_NATIVE_HOST_UNSUPPORTED;
 unsigned before=atomic_load_explicit(&v->origin_sequence,memory_order_acquire);
 if(before&1u)return SSX3_NATIVE_CURSOR_NOT_READY;
 unsigned valid=atomic_load_explicit(&v->origin_valid,memory_order_relaxed);
 uint64_t e=atomic_load_explicit(&v->origin_epoch,memory_order_relaxed);
 uint64_t at=atomic_load_explicit(&v->origin_accepted,memory_order_relaxed);
 uint32_t cursor=atomic_load_explicit(&v->origin_voice_frame,memory_order_relaxed);
 unsigned after=atomic_load_explicit(&v->origin_sequence,memory_order_acquire);
 if(before!=after||!valid)return SSX3_NATIVE_CURSOR_NOT_READY;
 *epoch=e;*accepted=at;*frame=cursor;return SSX3_NATIVE_HOST_OK;
}
int ssx3_native_audio_voice_server_read_position(ssx3_native_audio_voice *v,uint32_t *bytes)
{
 if(!v||!bytes||!v->is_ring||!v->bytes||v->bytes%12||v->bytes>UINT32_MAX)
  return SSX3_NATIVE_HOST_INVALID;
 uint64_t ve,va,he,origin,re,read,ae,accepted;
 uint32_t vf;
 int r=ssx3_native_audio_voice_accepted_origin(v,&ve,&va,&vf);if(r)return r;
 r=ssx3_native_audio_engine_submission_origin(v->engine,&he,&origin);if(r)return r;
 r=ssx3_native_audio_engine_fresh_read_position(v->engine,&re,&read);if(r)return r;
 r=ssx3_native_audio_engine_submission_position(v->engine,&ae,&accepted);if(r)return r;
 if(ve!=he||ve!=re||ve!=ae||read<origin||read-origin<va||read-origin>accepted)
  return SSX3_NATIVE_CURSOR_NOT_READY;
 uint64_t ve2,va2,ae2,accepted2;uint32_t vf2;
 r=ssx3_native_audio_voice_accepted_origin(v,&ve2,&va2,&vf2);if(r)return r;
 r=ssx3_native_audio_engine_submission_position(v->engine,&ae2,&accepted2);if(r)return r;
 if(ve2!=ve||va2!=va||vf2!=vf||ae2!=ve||accepted2<accepted)
  return SSX3_NATIVE_CURSOR_NOT_READY;
 uint32_t frames=(uint32_t)(v->bytes/12);
 uint32_t position=(uint32_t)(((uint64_t)vf+(read-origin-va)%frames)%frames);
 *bytes=position*12;return SSX3_NATIVE_HOST_OK;
}
static int render(void *owner,int16_t *out,size_t requested,size_t *completed){
 ssx3_native_audio_engine *e=owner;*completed=0;
 pthread_mutex_lock(&e->mutex);
 if(requested!=256||e->closing||e->pending){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_FAULT;}
 int active=0;for(ssx3_native_audio_voice *v=e->voices;v;v=v->next)active|=v->active;
 if(!active&&!e->graph_started){pthread_mutex_unlock(&e->mutex);return SSX3_NATIVE_RENDER_IDLE;}
 if(!e->graph_set){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_UNSUPPORTED;}
 float buses[8*32*32]={0};int error=0;uint8_t headroom[32];
 if(active){int hr=e->graph.device_headroom(e->graph.owner,headroom);if(hr){pthread_mutex_unlock(&e->mutex);return hr<0?hr:SSX3_ENGINE_FAULT;}
  for(unsigned i=0;i<32;i++)if(headroom[i]>31){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_UNSUPPORTED;}}
 if(active){int r=e->backing.begin(e->backing.owner,&e->operation);
  if(r||!e->operation){end_operations(e);pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_BACKING;}}
 for(ssx3_native_audio_voice *v=e->voices;v;v=v->next){
  if(!v->active)continue;
  if(v->fault){error=v->native_error?v->native_error:SSX3_ENGINE_FAULT;break;}
  ssx3_native_voice_mix mix;memset(&mix,0,sizeof mix);
  ssx3_sdk_attenuation_lane lanes[6][8];
  if(!v->routes_valid||ssx3_sdk_attenuation_259978(&v->controls,lanes)){error=SSX3_ENGINE_UNSUPPORTED;break;}
  unsigned rows=v->is_ring?3:1;
  for(unsigned i=0;i<rows&&!error;i++)for(unsigned j=0;j<8;j++){
   unsigned bin=lanes[i][j].bin,att=lanes[i][j].attenuation;
   if(bin>=32){error=SSX3_ENGINE_INVALID;break;}
   mix.bin[i][j]=(uint8_t)bin;
   mix.gain[i][j]=att==4095?0.0f:(float)(pow(10.0,-(double)att/1280.0)/(double)(UINT32_C(1)<<headroom[bin]));
   if(!isfinite(mix.gain[i][j])){error=SSX3_ENGINE_INVALID;break;}
  }
  if(error)break;
  v->participating=1;
  if(v->is_ring){ssx3_pcm_ring_result rr=ssx3_pcm_ring_read_frames(&v->ring,&v->ring_state,256,v->samples,sizeof v->samples);
   v->reserved=rr.frames;v->ring_ticket=rr.ticket;if(rr.status<0){error=rr.source_error?rr.source_error:rr.status;break;}}
  else if(v->pitch){ssx3_mono_linear_result rr=ssx3_mono_linear_render(v->pitch,v->pitch_samples,256);
   v->reserved=rr.samples;if(rr.status!=SSX3_MONO_OK){error=rr.source_error?rr.source_error:rr.status;break;}
   v->pitch_ticket=rr.ticket;v->pitch_pending=1;}
  else {ssx3_mono_result rr=ssx3_mono_read(&v->mono,&v->mono_state,256,v->samples,256);
   v->reserved=rr.samples;v->mono_ticket=rr.ticket;if(rr.status<0){error=rr.source_error?rr.source_error:rr.status;break;}}
  if(v->filter){
   for(size_t n=0;n<v->reserved;n++)v->filtered_samples[n]=v->pitch?v->pitch_samples[n]:(float)v->samples[n]*(1.0f/32768.0f);
   if(native_voice_filter_process(v->filter,v->filtered_samples,v->reserved)){error=SSX3_ENGINE_FAULT;break;}
  }
  for(size_t base=0;base<v->reserved;base+=32){
   size_t count=v->reserved-base;if(count>32)count=32;
   float pcm[6][32];
   const float *mono=v->filter?v->filtered_samples:v->pitch?v->pitch_samples:NULL;
   if(v->is_ring){
    const uint8_t *p=(const uint8_t *)v->samples+base*12;
    for(size_t n=0;n<count;n++)for(unsigned ch=0;ch<6;ch++,p+=2){
     uint16_t u=(uint16_t)p[0]|((uint16_t)p[1]<<8);
     int32_t value=u<0x8000u?(int32_t)u:(int32_t)u-65536;
     pcm[ch][n]=(float)value*(1.0f/32768.0f);
    }
   }else if(!mono){
    for(size_t n=0;n<count;n++)pcm[0][n]=(float)v->samples[base+n]*(1.0f/32768.0f);
   }
   for(unsigned i=0;i<rows;i++)for(unsigned j=0;j<8;j++){
    const float *samples=mono?mono+base:pcm[v->is_ring?i*2+(j&1):0];
    float *bus=buses+(base/32)*1024+(size_t)mix.bin[i][j]*32;
    float gain=mix.gain[i][j];
    for(size_t n=0;n<count;n++)bus[n]+=samples[n]*gain;
   }
  }
 }
 if(!error)error=e->graph.graph_block(e->graph.owner,buses,8*32*32,out,256);
 if(error){abort_pitch(e);end_operations(e);pthread_mutex_unlock(&e->mutex);return error<0?error:SSX3_ENGINE_FAULT;}
 e->graph_started=1;e->pending=1;*completed=256;
 /* Keep mutex and operation loans through the immediate host commit. */
 return SSX3_NATIVE_RENDER_OK;
}
static int commit(void *owner,size_t copied){
 ssx3_native_audio_engine *e=owner;int error=0;
 if(!e->pending||copied!=256)error=SSX3_ENGINE_FAULT;
 if(!error)for(ssx3_native_audio_voice *v=e->voices;v;v=v->next){
  if(!v->participating)continue;
  if(v->is_ring){uint32_t origin=v->ring_state.cursor;uint64_t accepted=0,epoch=0;
   int timing=ssx3_native_audio_host_submission_position(e->host,&epoch,&accepted);
   ssx3_pcm_ring_result r=ssx3_pcm_ring_consume(&v->ring,&v->ring_state,&v->ring_ticket,v->reserved);
   if(r.status<0){error=r.status;break;}v->active=v->ring_state.active;v->cursor=v->ring_state.cursor*12;
   atomic_store_explicit(&v->input_position,UINT64_C(0x8000000000000000)|v->cursor,memory_order_release);
   atomic_fetch_add_explicit(&v->origin_sequence,1,memory_order_acq_rel);
   if(!timing&&v->reserved==copied&&accepted>=copied){
    unsigned valid=atomic_load_explicit(&v->origin_valid,memory_order_relaxed);
    uint64_t old_epoch=atomic_load_explicit(&v->origin_epoch,memory_order_relaxed);
    if(old_epoch!=epoch){valid=0;v->origin_broken=0;}
    if(valid&&v->origin_next!=accepted-copied){valid=0;v->origin_broken=1;}
    if(!valid&&!v->origin_broken){
     atomic_store_explicit(&v->origin_epoch,epoch,memory_order_relaxed);
     atomic_store_explicit(&v->origin_accepted,accepted-copied,memory_order_relaxed);
     atomic_store_explicit(&v->origin_voice_frame,origin,memory_order_relaxed);valid=1;
    }
    v->origin_next=accepted;
    atomic_store_explicit(&v->origin_valid,valid,memory_order_relaxed);
   }else {v->origin_broken=1;atomic_store_explicit(&v->origin_valid,0,memory_order_relaxed);}
   atomic_fetch_add_explicit(&v->origin_sequence,1,memory_order_release);
  }
  else {
   if(v->pitch){int r=ssx3_mono_linear_commit(v->pitch,v->pitch_ticket);if(r){error=r;break;}v->pitch_pending=0;}
   else {ssx3_mono_result r=ssx3_mono_consume(&v->mono,&v->mono_state,&v->mono_ticket,v->reserved);if(r.status<0){error=r.status;break;}}
   v->active=v->mono_state.active;v->cursor=v->format.encoding==SSX3_NATIVE_AUDIO_XBOX_ADPCM?(v->mono_state.cursor/64)*36:v->mono_state.cursor*2;
   /* Publish only after this input transaction was accepted by the host. */
   atomic_store_explicit(&v->input_position,UINT64_C(0x8000000000000000)|v->cursor,memory_order_release);}
 }
 if(error)abort_pitch(e);
 end_operations(e);e->pending=0;pthread_mutex_unlock(&e->mutex);return error;
}
static void abort_submission(void *owner){
 ssx3_native_audio_engine *e=owner;
 if(!e||!e->pending)return;
 abort_pitch(e);end_operations(e);e->pending=0;
 pthread_mutex_unlock(&e->mutex);
}
int ssx3_native_audio_engine_set_graph(ssx3_native_audio_engine *e,const ssx3_native_audio_graph *g){
 if(!e||!g||!g->owner||!g->device_headroom||!g->graph_block)return SSX3_ENGINE_INVALID;
 pthread_mutex_lock(&e->mutex);if(e->closing||e->graph_started){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 e->graph=*g;e->graph_set=1;pthread_mutex_unlock(&e->mutex);return 0;
}
int ssx3_native_audio_engine_mutate(ssx3_native_audio_engine *e,ssx3_native_audio_mutation fn,void *owner){
 if(!e||!fn)return SSX3_ENGINE_INVALID;
 pthread_mutex_lock(&e->mutex);
 if(e->closing||e->pending||e->operation){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 int r=fn(owner);pthread_mutex_unlock(&e->mutex);return r;
}
int ssx3_native_audio_engine_create(ssx3_native_audio_engine **out,const ssx3_native_audio_backing *backing){
 if(!out||*out||!backing||!backing->owner||!backing->retain||!backing->begin||
    !backing->read||!backing->end||!backing->release)return SSX3_ENGINE_INVALID;
 ssx3_native_audio_engine *e=calloc(1,sizeof(*e));if(!e)return SSX3_ENGINE_NOMEM;
 if(pthread_mutex_init(&e->mutex,NULL)){free(e);return SSX3_ENGINE_DEVICE;}
 e->backing=*backing;
 int r=ssx3_native_audio_host_create(&e->host,render,commit,abort_submission,e);
 if(r){pthread_mutex_destroy(&e->mutex);free(e);return r==SSX3_NATIVE_HOST_UNSUPPORTED?SSX3_ENGINE_UNSUPPORTED:SSX3_ENGINE_DEVICE;}
 r=ssx3_native_audio_host_start(e->host);
 if(r){
  int result=r==SSX3_NATIVE_CURSOR_NOT_READY?SSX3_ENGINE_NOT_READY:
   r==SSX3_NATIVE_HOST_UNSUPPORTED?SSX3_ENGINE_UNSUPPORTED:SSX3_ENGINE_DEVICE;
  int c=ssx3_native_audio_host_close(e->host);
  if(!c)c=ssx3_native_audio_host_destroy(&e->host);
  if(c){e->closing=1;*out=e;return SSX3_ENGINE_DEVICE;}
  pthread_mutex_destroy(&e->mutex);free(e);return result;
 }
 *out=e;return SSX3_ENGINE_OK;
}
static int valid_format(const ssx3_native_audio_format *f){
 if(!f||f->sample_rate!=48000)return 0;
 if(f->encoding==SSX3_NATIVE_AUDIO_PCM16&&f->bits_per_sample==16&&
    ((f->channels==6&&f->block_align==12)||(f->channels==1&&f->block_align==2))&&
    (f->samples_per_block==0||f->samples_per_block==1))return 1;
 return f->encoding==SSX3_NATIVE_AUDIO_XBOX_ADPCM&&f->channels==1&&f->bits_per_sample==4&&f->block_align==36&&f->samples_per_block==64;
}
int ssx3_native_audio_voice_create(ssx3_native_audio_engine *e,const ssx3_native_audio_format *format,ssx3_native_audio_voice **out){
 if(!e||!out||*out||!format)return SSX3_ENGINE_INVALID;
 if(!valid_format(format))return SSX3_ENGINE_UNSUPPORTED;
 ssx3_native_audio_voice *v=calloc(1,sizeof(*v));if(!v)return SSX3_ENGINE_NOMEM;
 atomic_init(&v->origin_sequence,0);atomic_init(&v->origin_valid,0);
 atomic_init(&v->origin_epoch,0);atomic_init(&v->origin_accepted,0);atomic_init(&v->origin_voice_frame,0);
 atomic_init(&v->input_position,0);
 v->format=*format;v->engine=e;v->is_ring=(format->channels==6);v->controls.master=-600;v->controls.voice_count=v->is_ring?3:1;
 pthread_mutex_lock(&e->mutex);
 if(e->closing){pthread_mutex_unlock(&e->mutex);free(v);return SSX3_ENGINE_BUSY;}
 v->next=e->voices;e->voices=v;*out=v;pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_OK;
}
int ssx3_native_audio_voice_bind(ssx3_native_audio_voice *v,ssx3_native_audio_source source){
 size_t bytes=source.size;
 if(!v||bytes>UINT32_MAX)return SSX3_ENGINE_INVALID;
 ssx3_native_audio_engine *e=v->engine;
 /* Source allocates owned memory for a null address with nonzero size. */
 if(!source.buffer&&bytes)return SSX3_ENGINE_UNSUPPORTED;
 pthread_mutex_lock(&e->mutex);
 if(e->closing||e->operation){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 if(v->source.buffer==source.buffer&&v->source.offset==source.offset&&v->bytes==bytes){int r=v->partial_backing?SSX3_ENGINE_BACKING:SSX3_ENGINE_OK;pthread_mutex_unlock(&e->mutex);return r;}
 clear_origin(v);
 atomic_store_explicit(&v->input_position,0,memory_order_release);
 /* The eventual active path must stop and join its actual source reads. */
 /* Lock acquisition joins any callback read and commit before retirement. */
 if(v->active){v->active=0;v->ring_state.active=0;v->mono_state.active=0;v->ring_state.generation++;v->mono_state.generation++;}
 if(v->backing){int r=e->backing.release(e->backing.owner,v->backing);if(r){v->fault=1;v->native_error=r;pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_BACKING;}v->backing=NULL;}
 ssx3_mono_linear_destroy(v->pitch);v->pitch=NULL;
 /* Source 252CC4 publishes new data/size and region before a native
  * mapping can fail. Preserve that partial state even if retain fails. */
 v->source=bytes?source:(ssx3_native_audio_source){0};v->bytes=bytes;v->cursor=0;v->loop_start=0;v->loop_length=(uint32_t)bytes;v->partial_backing=0;
 if(!bytes){v->fault=0;v->native_error=0;pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_OK;}
 void *loan=NULL;int r=e->backing.retain(e->backing.owner,source,&loan);
 if(r||!loan){
  v->backing=loan;if(!loan)v->source.buffer=NULL;
  v->partial_backing=1;v->fault=1;v->native_error=r?r:SSX3_ENGINE_BACKING;
  pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_BACKING;
 }
 v->backing=loan;v->source=source;v->bytes=bytes;v->loop_length=(uint32_t)bytes;v->fault=0;v->native_error=0;
 pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_OK;
}
static uint32_t byte_frame(const ssx3_native_audio_voice *v,uint32_t b){
 uint32_t n=b/v->format.block_align;return v->format.encoding==SSX3_NATIVE_AUDIO_XBOX_ADPCM?n*64:n;
}
int ssx3_native_audio_voice_loop(ssx3_native_audio_voice *v,uint32_t start,uint32_t length){
 if(!v)return SSX3_ENGINE_INVALID;
 ssx3_native_audio_engine *e=v->engine;
 pthread_mutex_lock(&e->mutex);
 if(!v||e->closing){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 /* 24F486 normalizes a zero length to the remaining play region, and
  * rejects an overflowing end only by its original uint32 wrapped value. */
 if(!length)length=(uint32_t)v->bytes-start;
 else if((uint32_t)(start+length)>(uint32_t)v->bytes){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_SOURCE_RANGE;}
 /* The stores precede the active-voice restart and survive its failure. */
 clear_origin(v);
 v->loop_start=start;v->loop_length=length;
 if(v->active){
  unsigned looping=v->is_ring?v->ring.looping:v->mono.looping;
  if(looping){
   uint64_t sum=(uint32_t)(start+length);
   uint32_t begin=byte_frame(v,start),end=byte_frame(v,(uint32_t)sum);
   uint32_t pos=v->is_ring?v->ring_state.cursor:v->mono_state.cursor;
   if(!end||begin>=end||start>v->bytes||length>v->bytes-start||pos>=end){
    /* The Source stores already happened; do not pretend the voice stopped. */
    v->fault=1;v->native_error=SSX3_ENGINE_UNSUPPORTED;
    atomic_store_explicit(&v->input_position,0,memory_order_release);
    pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_UNSUPPORTED;
   }
   if(v->is_ring){v->ring.loop_frame=begin;v->ring.end_frame=end-1;v->ring_state.generation++;}
   else {v->mono.loop_frame=begin;v->mono.end_frame=end-1;v->mono_state.generation++;
    if(v->pitch&&ssx3_mono_linear_retarget(v->pitch)){v->fault=1;v->native_error=SSX3_ENGINE_FAULT;pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_FAULT;}}
  }
 }
 pthread_mutex_unlock(&e->mutex);return 0;
}
int ssx3_native_audio_voice_seek(ssx3_native_audio_voice *v,uint32_t cursor){
 if(!v)return SSX3_ENGINE_INVALID;
 ssx3_native_audio_engine *e=v->engine;
 pthread_mutex_lock(&e->mutex);
 if(!v||e->closing){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 clear_origin(v);
 atomic_store_explicit(&v->input_position,0,memory_order_release);
 if(!v->active){
  /* 25BD96 caches the whole byte value when stopped, without requiring
   * backing or validating its extent. Conversion happens on actual Play. */
  v->cursor=cursor;v->ring_state.generation++;v->mono_state.generation++;
  pthread_mutex_unlock(&e->mutex);return 0;
 }
 unsigned looping=v->is_ring?v->ring.looping:v->mono.looping;
 if(looping&&cursor>=(uint32_t)(v->loop_start+v->loop_length)){
  if(v->is_ring){v->ring.looping=0;v->ring.end_frame=byte_frame(v,(uint32_t)v->bytes)-1;}
  else {v->mono.looping=0;v->mono.end_frame=byte_frame(v,(uint32_t)v->bytes)-1;}
 }
 uint64_t n=(uint64_t)(cursor/v->format.block_align)*(v->format.encoding==SSX3_NATIVE_AUDIO_XBOX_ADPCM?64u:1u);
 uint32_t frame=(uint32_t)n&0xffffffu;
 uint32_t end=v->is_ring?v->ring.end_frame:v->mono.end_frame;
 if(frame>end){v->fault=1;v->native_error=SSX3_ENGINE_UNSUPPORTED;pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_UNSUPPORTED;}
 if(v->is_ring){v->ring_state.cursor=frame;v->ring_state.generation++;}
 else {v->mono_state.cursor=frame;v->mono_state.generation++;
  if(v->pitch&&ssx3_mono_linear_reset(v->pitch)){v->fault=1;v->native_error=SSX3_ENGINE_FAULT;pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_FAULT;}}
 v->cursor=v->format.encoding==SSX3_NATIVE_AUDIO_XBOX_ADPCM?(frame/64)*36:frame*v->format.block_align;
 atomic_store_explicit(&v->input_position,UINT64_C(0x8000000000000000)|v->cursor,memory_order_release);
 pthread_mutex_unlock(&e->mutex);return 0;
}
int ssx3_native_audio_voice_play(ssx3_native_audio_voice *v,ssx3_native_audio_play_options options){
 if(!v)return SSX3_ENGINE_INVALID;
 ssx3_native_audio_engine *e=v->engine;
 pthread_mutex_lock(&e->mutex);
 if(!v||e->closing||!v->backing||v->partial_backing||!e->graph_set||!v->routes_valid){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 /* Synchronized Play needs an actual device-group trigger, not a fake wake. */
 if(!v->bytes||v->bytes>UINT32_MAX||v->bytes%v->format.block_align||(uint64_t)(v->bytes/v->format.block_align)*(v->format.encoding==SSX3_NATIVE_AUDIO_XBOX_ADPCM?64u:1u)>0x1000000u){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_UNSUPPORTED;}
 /* Active repeat does not write CBO. Keep its exact sample cursor; the
  * SDK byte cursor intentionally rounds ADPCM to a 36-byte block and must
  * not be converted back into a new playback position here. */
 uint64_t wide=v->active?(v->is_ring?v->ring_state.cursor:v->mono_state.cursor):
  (uint64_t)(v->cursor/v->format.block_align)*(v->format.encoding==SSX3_NATIVE_AUDIO_XBOX_ADPCM?64u:1u);
 /* 25BBED consumes the stopped cached position before the start path. */
 if(!v->active)v->cursor=0;
 uint32_t end=byte_frame(v,(uint32_t)v->bytes),loop=0;
 if(options.looping){uint32_t sum=v->loop_start+v->loop_length;end=byte_frame(v,sum);loop=byte_frame(v,v->loop_start);if(v->loop_start>v->bytes||v->loop_length>v->bytes-v->loop_start){if(v->active){v->fault=1;v->native_error=SSX3_ENGINE_UNSUPPORTED;}pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_UNSUPPORTED;}}
 if(!options.restart&&wide>0xffffffu){if(v->active){v->fault=1;v->native_error=SSX3_ENGINE_UNSUPPORTED;}pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_UNSUPPORTED;}
 uint32_t frame=options.restart?0:(uint32_t)wide;
 if(!end||loop>=end||frame>=end){if(v->active){v->fault=1;v->native_error=SSX3_ENGINE_UNSUPPORTED;}pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_UNSUPPORTED;}
 clear_origin(v);
 atomic_store_explicit(&v->input_position,0,memory_order_release);
 if(v->active&&v->pitch&&!options.restart){
  /* No CBO write or VOICE_ON: retain fractional position/filter history.
   * Retarget drops stale decoded lookahead under the live backing gate. */
  if(v->mono.looping!=options.looping||v->mono.loop_frame!=loop||v->mono.end_frame!=end-1){
   v->mono.looping=options.looping;v->mono.loop_frame=loop;v->mono.end_frame=end-1;v->mono_state.generation++;
   if(ssx3_mono_linear_retarget(v->pitch)){v->fault=1;v->native_error=SSX3_ENGINE_FAULT;pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_FAULT;}
  }
  pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_OK;
 }
 ssx3_mono_linear_destroy(v->pitch);v->pitch=NULL;
 if(v->is_ring){v->ring=(ssx3_pcm_ring_source){v,voice_read,(uint32_t)(v->bytes/12),end-1,loop,options.looping};
  v->ring_state.cursor=frame;v->ring_state.active=1;v->ring_state.paused=0;v->ring_state.generation++;}
 else {v->mono=(ssx3_mono_source){v,voice_read,v->bytes,end-1,loop,v->pitch_q12,v->format.encoding==SSX3_NATIVE_AUDIO_XBOX_ADPCM?SSX3_MONO_XBOX_ADPCM:SSX3_MONO_PCM16,options.looping};
  v->mono_state.cursor=frame;v->mono_state.active=1;v->mono_state.paused=0;v->mono_state.generation++;
  if(v->pitch_q12){v->pitch=ssx3_mono_linear_create(&v->mono,&v->mono_state);if(!v->pitch){v->fault=1;v->native_error=SSX3_ENGINE_FAULT;pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_FAULT;}}}
 if(!v->active&&v->filter&&native_voice_filter_reset(v->filter)){v->fault=1;v->native_error=SSX3_ENGINE_FAULT;pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_FAULT;}
 v->cursor=v->format.encoding==SSX3_NATIVE_AUDIO_XBOX_ADPCM?(frame/64)*36:frame*v->format.block_align;
 /* 25B10D inserts this flags=0, no-parent voice at the active-list head
  * on actual VOICE_ON. A repeated active Play does not reorder it. */
 if(!v->active){ssx3_native_audio_voice **link=&e->voices;
  while(*link&&*link!=v)link=&(*link)->next;
  if(!*link){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_FAULT;}
  *link=v->next;v->next=e->voices;e->voices=v;
 }
 v->active=1;
 atomic_store_explicit(&v->input_position,UINT64_C(0x8000000000000000)|v->cursor,memory_order_release);
 pthread_mutex_unlock(&e->mutex);return 0;
}
int ssx3_native_audio_voice_stop(ssx3_native_audio_voice *v){
 if(!v)return SSX3_ENGINE_INVALID;
 ssx3_native_audio_engine *e=v->engine;
 pthread_mutex_lock(&e->mutex);
 if(e->closing||!v){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 clear_origin(v);
 atomic_store_explicit(&v->input_position,0,memory_order_release);
 v->active=0;v->ring_state.active=0;v->mono_state.active=0;v->ring_state.generation++;v->mono_state.generation++;
 ssx3_mono_linear_destroy(v->pitch);v->pitch=NULL;
 pthread_mutex_unlock(&e->mutex);return 0;
}
int ssx3_native_audio_voice_status_get(ssx3_native_audio_voice *v,ssx3_native_audio_voice_status *out){
 if(!v||!out)return SSX3_ENGINE_INVALID;
 ssx3_native_audio_engine *e=v->engine;
 ssx3_native_audio_host_status host;int hr=ssx3_native_audio_host_get_status(e->host,&host);
 if(hr)return SSX3_ENGINE_DEVICE;
 pthread_mutex_lock(&e->mutex);
 if(e->closing||!v){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 unsigned looping=v->active?(v->is_ring?v->ring.looping:v->mono.looping):0;
 *out=(ssx3_native_audio_voice_status){v->cursor,v->active,v->fault||host.fault,v->native_error?v->native_error:host.native_error,looping,v->loop_start,v->loop_length,(uint32_t)v->bytes,v->pitch_q12,v->source};
 pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_OK;
}
int ssx3_native_audio_voice_pitch(ssx3_native_audio_voice *v,int32_t pitch){
 if(!v)return SSX3_ENGINE_INVALID;
 ssx3_native_audio_engine *e=v->engine;
 if(pitch< -32767||pitch>8191)return SSX3_ENGINE_UNSUPPORTED;
 pthread_mutex_lock(&e->mutex);
 if(!v||e->closing){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 /* 24EE69 publishes the requested pitch before applying it to a voice. */
 v->pitch_q12=pitch;
 if(v->is_ring&&pitch){if(v->active){v->fault=1;v->native_error=SSX3_ENGINE_UNSUPPORTED;}pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_UNSUPPORTED;}
 if(v->active&&!v->pitch&&pitch){
  int32_t old=v->mono.pitch_q12;v->mono.pitch_q12=pitch;
  v->pitch=ssx3_mono_linear_create(&v->mono,&v->mono_state);
  if(!v->pitch){v->mono.pitch_q12=old;v->fault=1;v->native_error=SSX3_ENGINE_NOMEM;pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_NOMEM;}
 }
 if(v->pitch)v->mono.pitch_q12=pitch;
 if(v->native_error==SSX3_ENGINE_NOMEM){v->fault=0;v->native_error=0;}
 pthread_mutex_unlock(&e->mutex);return 0;
}
int ssx3_native_audio_voice_volume(ssx3_native_audio_voice *v,int32_t value,int32_t headroom){
 if(!v)return SSX3_ENGINE_INVALID;
 ssx3_native_audio_engine *e=v->engine;
 pthread_mutex_lock(&e->mutex);
 if(!v||e->closing){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 uint32_t bits=(uint32_t)value-(uint32_t)headroom;memcpy(&v->controls.master,&bits,sizeof bits);
 pthread_mutex_unlock(&e->mutex);return 0;
}
int ssx3_native_audio_voice_routes(ssx3_native_audio_voice *v,const ssx3_native_audio_mixbin *routes,size_t count){
 if(!v||!routes||!count||count>8)return SSX3_ENGINE_INVALID;
 ssx3_native_audio_engine *e=v->engine;
 for(size_t i=0;i<count;i++)if(routes[i].bin>=32)return SSX3_ENGINE_UNSUPPORTED;
 pthread_mutex_lock(&e->mutex);
 if(!v||e->closing){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 v->controls.route_count=(uint32_t)count;
 for(size_t i=0;i<count;i++){v->controls.route[i]=(uint8_t)routes[i].bin;v->controls.bin_attenuation[routes[i].bin]=routes[i].attenuation;}
 v->routes_valid=1;pthread_mutex_unlock(&e->mutex);return 0;
}
int ssx3_native_audio_voice_mixbin_volumes(ssx3_native_audio_voice *v,const ssx3_native_audio_mixbin *values,size_t count){
 if(!v||(!values&&count))return SSX3_ENGINE_INVALID;
 ssx3_native_audio_engine *e=v->engine;
 for(size_t i=0;i<count;i++)if(values[i].bin>=32)return SSX3_ENGINE_UNSUPPORTED;
 pthread_mutex_lock(&e->mutex);
 if(!v||e->closing){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 for(size_t i=0;i<count;i++)v->controls.bin_attenuation[values[i].bin]=values[i].attenuation;
 pthread_mutex_unlock(&e->mutex);return 0;
}
int ssx3_native_audio_voice_filter(ssx3_native_audio_voice *v,const uint32_t params[6]){
 if(!v)return SSX3_ENGINE_INVALID;
 ssx3_native_audio_engine *e=v->engine;
 pthread_mutex_lock(&e->mutex);
 if(!v||e->closing){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 if(v->is_ring){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_UNSUPPORTED;}
 int zero=1;if(params)for(unsigned i=0;i<6;i++)if(params[i])zero=0;
 /* NULL reapplies current actual settings. A new flags=0 voice starts zero. */
 if(!v->filter&&(!params||zero)){pthread_mutex_unlock(&e->mutex);return 0;}
 native_voice_filter *f=v->filter;
 if(!f){f=native_voice_filter_create();if(!f){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_NOMEM;}}
 int r=native_voice_filter_set(f,params);
 if(r){if(!v->filter)native_voice_filter_destroy(f);pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_UNSUPPORTED;}
 v->filter=f;pthread_mutex_unlock(&e->mutex);return 0;
}
int ssx3_native_audio_voice_release(ssx3_native_audio_voice **owner){
 if(!owner||!*owner)return SSX3_ENGINE_INVALID;
 ssx3_native_audio_voice *v=*owner;ssx3_native_audio_engine *e=v->engine;
 pthread_mutex_lock(&e->mutex);ssx3_native_audio_voice **link=&e->voices;
 while(*link&&*link!=v)link=&(*link)->next;
 if(e->closing||e->operation||!*link||(*link)->active){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 if(v->backing){int r=e->backing.release(e->backing.owner,v->backing);if(r){v->fault=1;v->native_error=r;pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_BACKING;}v->backing=NULL;}
 *link=v->next;ssx3_mono_linear_destroy(v->pitch);native_voice_filter_destroy(v->filter);pthread_mutex_unlock(&e->mutex);free(v);*owner=NULL;return SSX3_ENGINE_OK;
}
int ssx3_native_audio_engine_close(ssx3_native_audio_engine **owner){
 if(!owner||!*owner)return SSX3_ENGINE_INVALID;
 ssx3_native_audio_engine *e=*owner;pthread_mutex_lock(&e->mutex);
 if(e->voices){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 e->closing=1;pthread_mutex_unlock(&e->mutex);
 /* Host calls may wait for render; never hold the voice mutex here. */
 if(!e->host_closed){
  int stop=ssx3_native_audio_host_stop(e->host);
  int close=ssx3_native_audio_host_close(e->host);
  if(close)return SSX3_ENGINE_DEVICE;
  e->host_closed=1;if(stop)return SSX3_ENGINE_DEVICE;
 }
 pthread_mutex_lock(&e->mutex);
 if(e->operation){pthread_mutex_unlock(&e->mutex);return SSX3_ENGINE_FAULT;}
 pthread_mutex_unlock(&e->mutex);
 if(ssx3_native_audio_host_destroy(&e->host))return SSX3_ENGINE_DEVICE;
 pthread_mutex_destroy(&e->mutex);*owner=NULL;free(e);return SSX3_ENGINE_OK;
}
