#include "native_audio_engine.h"
#include "native_audio_host.h"
#include "miniaudio.h"
#include "native_pcm_ring.h"
#include "native_mono_voice.h"
#include "native_mono_linear.h"
#include "native_audio_voice_filter.h"
#include "native_audio_attenuation.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct ssx3_native_audio_voice {
 struct ssx3_native_audio_voice *next;
 uint32_t object,cursor,loop_start,loop_length,guest_address;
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
} ssx3_native_audio_voice;
struct ssx3_native_audio_engine {
 ma_mutex mutex;ssx3_native_audio_backing backing;
 ssx3_native_audio_host *host;ssx3_native_audio_voice *voices,*binding;
 unsigned closing,host_closed,graph_set,graph_started,pending;
 ssx3_native_audio_graph graph;void *operation;
};
static ssx3_native_audio_voice *find(ssx3_native_audio_engine *e,uint32_t object){
 for(ssx3_native_audio_voice *v=e->voices;v;v=v->next)if(v->object==object)return v==e->binding?NULL:v;
 return NULL;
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
/* The actual miniaudio host uses fixed 256-frame callbacks. The graph owns
 * effect history and is called for tails after the first active block. */
static int render(void *owner,int16_t *out,size_t requested,size_t *completed){
 ssx3_native_audio_engine *e=owner;*completed=0;
 ma_mutex_lock(&e->mutex);
 if(requested!=256||e->closing||e->pending){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_FAULT;}
 int active=0;for(ssx3_native_audio_voice *v=e->voices;v;v=v->next)active|=v->active;
 if(!active&&!e->graph_started){ma_mutex_unlock(&e->mutex);return SSX3_NATIVE_RENDER_IDLE;}
 if(!e->graph_set){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_UNSUPPORTED;}
 float buses[8*32*32]={0};int error=0;uint8_t headroom[32];
 if(active){int hr=e->graph.device_headroom(e->graph.owner,headroom);if(hr){ma_mutex_unlock(&e->mutex);return hr<0?hr:SSX3_ENGINE_FAULT;}
  for(unsigned i=0;i<32;i++)if(headroom[i]>31){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_UNSUPPORTED;}}
 if(active){int r=e->backing.begin(e->backing.owner,&e->operation);
  if(r||!e->operation){end_operations(e);ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_BACKING;}}
 for(ssx3_native_audio_voice *v=e->voices;v;v=v->next){
  if(!v->active)continue;
  if(v->fault){error=v->native_error?v->native_error:SSX3_ENGINE_FAULT;break;}
  ssx3_native_voice_mix mix;memset(&mix,0,sizeof mix);
  ssx3_sdk_attenuation_lane lanes[6][8];
  if(!v->routes_valid||ssx3_sdk_attenuation_259978(&v->controls,lanes)){error=SSX3_ENGINE_UNSUPPORTED;break;}
  unsigned rows=v->is_ring?3:1;
  for(unsigned i=0;i<rows;i++)for(unsigned j=0;j<8;j++){
   unsigned bin=lanes[i][j].bin,att=lanes[i][j].attenuation;
   mix.bin[i][j]=(uint8_t)bin;
   mix.gain[i][j]=att==4095?0.0f:(float)(pow(10.0,-(double)att/1280.0)/(double)(UINT32_C(1)<<headroom[bin]));
  }
  for(unsigned i=0;i<rows&&!error;i++)for(unsigned j=0;j<8;j++)
   if(mix.bin[i][j]>=32||!isfinite(mix.gain[i][j])){error=SSX3_ENGINE_INVALID;break;}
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
  for(size_t n=0;n<v->reserved;n++)for(unsigned i=0;i<rows;i++)for(unsigned j=0;j<8;j++){
   unsigned channel=v->is_ring?(i*2+(j&1)):0;
   float sample;
   if(v->filter)sample=v->filtered_samples[n];
   else if(v->pitch)sample=v->pitch_samples[n];
   else {int16_t value;
    if(v->is_ring){const uint8_t *p=(const uint8_t *)v->samples+2*(n*6+channel);uint16_t u=(uint16_t)p[0]|((uint16_t)p[1]<<8);value=(int16_t)(u<0x8000u?(int32_t)u:(int32_t)u-65536);}
    else value=v->samples[n];
    sample=(float)value*(1.0f/32768.0f);
   }
   buses[(n/32)*1024+(size_t)mix.bin[i][j]*32+n%32]+=sample*mix.gain[i][j];
  }
 }
 if(!error)error=e->graph.graph_block(e->graph.owner,buses,8*32*32,out,256);
 if(error){abort_pitch(e);end_operations(e);ma_mutex_unlock(&e->mutex);return error<0?error:SSX3_ENGINE_FAULT;}
 e->graph_started=1;e->pending=1;*completed=256;
 /* Keep mutex and operation loans through the immediate host commit. */
 return SSX3_NATIVE_RENDER_OK;
}
static int commit(void *owner,size_t copied){
 ssx3_native_audio_engine *e=owner;int error=0;
 if(!e->pending||copied!=256)error=SSX3_ENGINE_FAULT;
 if(!error)for(ssx3_native_audio_voice *v=e->voices;v;v=v->next){
  if(!v->participating)continue;
  if(v->is_ring){ssx3_pcm_ring_result r=ssx3_pcm_ring_consume(&v->ring,&v->ring_state,&v->ring_ticket,v->reserved);
   if(r.status<0){error=r.status;break;}v->active=v->ring_state.active;v->cursor=v->ring_state.cursor*12;}
  else {
   if(v->pitch){int r=ssx3_mono_linear_commit(v->pitch,v->pitch_ticket);if(r){error=r;break;}v->pitch_pending=0;}
   else {ssx3_mono_result r=ssx3_mono_consume(&v->mono,&v->mono_state,&v->mono_ticket,v->reserved);if(r.status<0){error=r.status;break;}}
   v->active=v->mono_state.active;v->cursor=v->format.tag==0x69?(v->mono_state.cursor/64)*36:v->mono_state.cursor*2;}
 }
 if(error)abort_pitch(e);
 end_operations(e);e->pending=0;ma_mutex_unlock(&e->mutex);return error;
}
int ssx3_native_audio_engine_set_graph(ssx3_native_audio_engine *e,const ssx3_native_audio_graph *g){
 if(!e||!g||!g->owner||!g->device_headroom||!g->graph_block)return SSX3_ENGINE_INVALID;
 ma_mutex_lock(&e->mutex);if(e->closing||e->graph_started){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 e->graph=*g;e->graph_set=1;ma_mutex_unlock(&e->mutex);return 0;
}
int ssx3_native_audio_engine_mutate(ssx3_native_audio_engine *e,ssx3_native_audio_mutation fn,void *owner){
 if(!e||!fn)return SSX3_ENGINE_INVALID;
 ma_mutex_lock(&e->mutex);
 if(e->closing||e->pending||e->operation){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 int r=fn(owner);ma_mutex_unlock(&e->mutex);return r;
}
int ssx3_native_audio_engine_create(ssx3_native_audio_engine **out,const ssx3_native_audio_backing *backing){
 if(!out||*out||!backing||!backing->owner||!backing->retain||!backing->begin||
    !backing->read||!backing->end||!backing->release)return SSX3_ENGINE_INVALID;
 ssx3_native_audio_engine *e=calloc(1,sizeof(*e));if(!e)return SSX3_ENGINE_NOMEM;
 if(ma_mutex_init(&e->mutex)!=MA_SUCCESS){free(e);return SSX3_ENGINE_DEVICE;}
 e->backing=*backing;
 int r=ssx3_native_audio_host_create(&e->host,render,commit,e);
 if(r){ma_mutex_uninit(&e->mutex);free(e);return SSX3_ENGINE_DEVICE;}
 r=ssx3_native_audio_host_start(e->host);
 if(r){
  int c=ssx3_native_audio_host_close(e->host);
  if(!c)c=ssx3_native_audio_host_destroy(&e->host);
  if(c){e->closing=1;*out=e;return SSX3_ENGINE_DEVICE;}
  ma_mutex_uninit(&e->mutex);free(e);return SSX3_ENGINE_DEVICE;
 }
 *out=e;return SSX3_ENGINE_OK;
}
static int valid_format(const ssx3_native_audio_format *f){
 if(!f||f->sample_rate!=48000)return 0;
 if(f->tag==1&&f->bits_per_sample==16&&
    ((f->channels==6&&f->block_align==12)||(f->channels==1&&f->block_align==2))&&
    (f->samples_per_block==0||f->samples_per_block==1))return 1;
 return f->tag==0x69&&f->channels==1&&f->bits_per_sample==4&&f->block_align==36&&f->samples_per_block==64;
}
int ssx3_native_audio_voice_create(ssx3_native_audio_engine *e,uint32_t object,const ssx3_native_audio_format *format){
 if(!e||!object||!format)return SSX3_ENGINE_INVALID;
 if(!valid_format(format))return SSX3_ENGINE_UNSUPPORTED;
 ssx3_native_audio_voice *v=calloc(1,sizeof(*v));if(!v)return SSX3_ENGINE_NOMEM;
 v->object=object;v->format=*format;v->engine=e;v->is_ring=(format->channels==6);v->controls.master=-600;v->controls.voice_count=v->is_ring?3:1;
 ma_mutex_lock(&e->mutex);
 if(e->closing||e->binding||find(e,object)){ma_mutex_unlock(&e->mutex);free(v);return SSX3_ENGINE_BUSY;}
 v->next=e->voices;e->voices=v;ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_OK;
}
int ssx3_native_audio_voice_bind(ssx3_native_audio_engine *e,uint32_t object,uint32_t address,size_t bytes){
 if(!e||!object||bytes>UINT32_MAX)return SSX3_ENGINE_INVALID;
 /* Source allocates owned memory for a null address with nonzero size. */
 if(!address&&bytes)return SSX3_ENGINE_UNSUPPORTED;
 ma_mutex_lock(&e->mutex);ssx3_native_audio_voice *v=find(e,object);
 if(e->closing||e->binding||!v||e->operation){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 if(v->guest_address==address&&v->bytes==bytes){int r=v->partial_backing?SSX3_ENGINE_BACKING:SSX3_ENGINE_OK;ma_mutex_unlock(&e->mutex);return r;}
 /* The eventual active path must stop and join its actual source reads. */
 /* Lock acquisition joins any callback read and commit before retirement. */
 if(v->active){v->active=0;v->ring_state.active=0;v->mono_state.active=0;v->ring_state.generation++;v->mono_state.generation++;}
 if(v->backing){int r=e->backing.release(e->backing.owner,v->backing);if(r){v->fault=1;v->native_error=r;ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_BACKING;}v->backing=NULL;}
 ssx3_mono_linear_destroy(v->pitch);v->pitch=NULL;
 /* Source 252CC4 publishes new data/size and region before a native
  * mapping can fail. Preserve that partial state even if retain fails. */
 v->guest_address=bytes?address:0;v->bytes=bytes;v->cursor=0;v->loop_start=0;v->loop_length=(uint32_t)bytes;v->partial_backing=0;
 if(!bytes){v->fault=0;v->native_error=0;ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_OK;}
 if((uint64_t)address+bytes>UINT64_C(0x100000000)){v->partial_backing=1;v->fault=1;v->native_error=SSX3_ENGINE_BACKING;ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_BACKING;}
 void *loan=NULL;int r=e->backing.retain(e->backing.owner,address,bytes,&loan);
 while(r==SSX3_ENGINE_SHADOW_RETRY&&!loan&&e->backing.prepare_read){
  e->binding=v;ma_mutex_unlock(&e->mutex);
  int prepared=e->backing.prepare_read(e->backing.owner,address,bytes);
  ma_mutex_lock(&e->mutex);
  /* The stopped voice remains the actual in-flight bind throughout the
   * unlocked interval. A violation is a real ownership failure. */
  if(e->binding!=v||e->closing||v->guest_address!=address||v->bytes!=bytes||v->active){
   if(e->binding==v)e->binding=NULL;r=SSX3_ENGINE_BACKING;break;
  }
  e->binding=NULL;
  if(prepared){r=SSX3_ENGINE_BACKING;break;}
  r=e->backing.retain(e->backing.owner,address,bytes,&loan);
 }
 if(r||!loan){
  v->backing=loan;v->partial_backing=1;v->fault=1;v->native_error=r?r:SSX3_ENGINE_BACKING;
  ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_BACKING;
 }
 v->backing=loan;v->guest_address=address;v->bytes=bytes;v->loop_length=(uint32_t)bytes;v->fault=0;v->native_error=0;
 ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_OK;
}
static uint32_t byte_frame(const ssx3_native_audio_voice *v,uint32_t b){
 uint32_t n=b/v->format.block_align;return v->format.tag==0x69?n*64:n;
}
int ssx3_native_audio_voice_loop(ssx3_native_audio_engine *e,uint32_t object,uint32_t start,uint32_t length){
 if(!e||!object)return SSX3_ENGINE_INVALID;
 ma_mutex_lock(&e->mutex);ssx3_native_audio_voice *v=find(e,object);
 if(!v||e->closing){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 /* 24F486 normalizes a zero length to the remaining play region, and
  * rejects an overflowing end only by its original uint32 wrapped value. */
 if(!length)length=(uint32_t)v->bytes-start;
 else if((uint32_t)(start+length)>(uint32_t)v->bytes){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_SOURCE_RANGE;}
 /* The stores precede the active-voice restart and survive its failure. */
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
    ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_UNSUPPORTED;
   }
   if(v->is_ring){v->ring.loop_frame=begin;v->ring.end_frame=end-1;v->ring_state.generation++;}
   else {v->mono.loop_frame=begin;v->mono.end_frame=end-1;v->mono_state.generation++;
    if(v->pitch&&ssx3_mono_linear_retarget(v->pitch)){v->fault=1;v->native_error=SSX3_ENGINE_FAULT;ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_FAULT;}}
  }
 }
 ma_mutex_unlock(&e->mutex);return 0;
}
int ssx3_native_audio_voice_seek(ssx3_native_audio_engine *e,uint32_t object,uint32_t cursor){
 if(!e||!object)return SSX3_ENGINE_INVALID;
 ma_mutex_lock(&e->mutex);ssx3_native_audio_voice *v=find(e,object);
 if(!v||e->closing){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 if(!v->active){
  /* 25BD96 caches the whole byte value when stopped, without requiring
   * backing or validating its extent. Conversion happens on actual Play. */
  v->cursor=cursor;v->ring_state.generation++;v->mono_state.generation++;
  ma_mutex_unlock(&e->mutex);return 0;
 }
 unsigned looping=v->is_ring?v->ring.looping:v->mono.looping;
 if(looping&&cursor>=(uint32_t)(v->loop_start+v->loop_length)){
  if(v->is_ring){v->ring.looping=0;v->ring.end_frame=byte_frame(v,(uint32_t)v->bytes)-1;}
  else {v->mono.looping=0;v->mono.end_frame=byte_frame(v,(uint32_t)v->bytes)-1;}
 }
 uint64_t n=(uint64_t)(cursor/v->format.block_align)*(v->format.tag==0x69?64u:1u);
 uint32_t frame=(uint32_t)n&0xffffffu;
 uint32_t end=v->is_ring?v->ring.end_frame:v->mono.end_frame;
 if(frame>end){v->fault=1;v->native_error=SSX3_ENGINE_UNSUPPORTED;ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_UNSUPPORTED;}
 if(v->is_ring){v->ring_state.cursor=frame;v->ring_state.generation++;}
 else {v->mono_state.cursor=frame;v->mono_state.generation++;
  if(v->pitch&&ssx3_mono_linear_reset(v->pitch)){v->fault=1;v->native_error=SSX3_ENGINE_FAULT;ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_FAULT;}}
 v->cursor=v->format.tag==0x69?(frame/64)*36:frame*v->format.block_align;
 ma_mutex_unlock(&e->mutex);return 0;
}
int ssx3_native_audio_voice_play(ssx3_native_audio_engine *e,uint32_t object,unsigned flags){
 if(!e||!object)return SSX3_ENGINE_INVALID;
 ma_mutex_lock(&e->mutex);ssx3_native_audio_voice *v=find(e,object);
 if(!v||e->closing||!v->backing||v->partial_backing||!e->graph_set||!v->routes_valid){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 /* Synchronized Play needs an actual device-group trigger, not a fake wake. */
 if((flags&~3u)||!v->bytes||v->bytes>UINT32_MAX||v->bytes%v->format.block_align||(uint64_t)(v->bytes/v->format.block_align)*(v->format.tag==0x69?64u:1u)>0x1000000u){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_UNSUPPORTED;}
 /* Active repeat does not write CBO. Keep its exact sample cursor; the
  * SDK byte cursor intentionally rounds ADPCM to a 36-byte block and must
  * not be converted back into a new playback position here. */
 uint64_t wide=v->active?(v->is_ring?v->ring_state.cursor:v->mono_state.cursor):
  (uint64_t)(v->cursor/v->format.block_align)*(v->format.tag==0x69?64u:1u);
 /* 25BBED consumes the stopped cached position before the start path. */
 if(!v->active)v->cursor=0;
 uint32_t end=byte_frame(v,(uint32_t)v->bytes),loop=0;
 if(flags&1){uint32_t sum=v->loop_start+v->loop_length;end=byte_frame(v,sum);loop=byte_frame(v,v->loop_start);if(v->loop_start>v->bytes||v->loop_length>v->bytes-v->loop_start){if(v->active){v->fault=1;v->native_error=SSX3_ENGINE_UNSUPPORTED;}ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_UNSUPPORTED;}}
 if(!(flags&2)&&wide>0xffffffu){if(v->active){v->fault=1;v->native_error=SSX3_ENGINE_UNSUPPORTED;}ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_UNSUPPORTED;}
 uint32_t frame=(flags&2)?0:(uint32_t)wide;
 if(!end||loop>=end||frame>=end){if(v->active){v->fault=1;v->native_error=SSX3_ENGINE_UNSUPPORTED;}ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_UNSUPPORTED;}
 if(v->active&&v->pitch&&!(flags&2)){
  /* No CBO write or VOICE_ON: retain fractional position/filter history.
   * Retarget drops stale decoded lookahead under the live backing gate. */
  if(v->mono.looping!=(flags&1)||v->mono.loop_frame!=loop||v->mono.end_frame!=end-1){
   v->mono.looping=flags&1;v->mono.loop_frame=loop;v->mono.end_frame=end-1;v->mono_state.generation++;
   if(ssx3_mono_linear_retarget(v->pitch)){v->fault=1;v->native_error=SSX3_ENGINE_FAULT;ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_FAULT;}
  }
  ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_OK;
 }
 ssx3_mono_linear_destroy(v->pitch);v->pitch=NULL;
 if(v->is_ring){v->ring=(ssx3_pcm_ring_source){v,voice_read,(uint32_t)(v->bytes/12),end-1,loop,flags&1};
  v->ring_state.cursor=frame;v->ring_state.active=1;v->ring_state.paused=0;v->ring_state.generation++;}
 else {v->mono=(ssx3_mono_source){v,voice_read,v->bytes,end-1,loop,v->pitch_q12,v->format.tag==0x69?SSX3_MONO_XBOX_ADPCM:SSX3_MONO_PCM16,flags&1};
  v->mono_state.cursor=frame;v->mono_state.active=1;v->mono_state.paused=0;v->mono_state.generation++;
  if(v->pitch_q12){v->pitch=ssx3_mono_linear_create(&v->mono,&v->mono_state);if(!v->pitch){v->fault=1;v->native_error=SSX3_ENGINE_FAULT;ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_FAULT;}}}
 if(!v->active&&v->filter&&native_voice_filter_reset(v->filter)){v->fault=1;v->native_error=SSX3_ENGINE_FAULT;ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_FAULT;}
 v->cursor=v->format.tag==0x69?(frame/64)*36:frame*v->format.block_align;
 /* 25B10D inserts this flags=0, no-parent voice at the active-list head
  * on actual VOICE_ON. A repeated active Play does not reorder it. */
 if(!v->active){ssx3_native_audio_voice **link=&e->voices;
  while(*link&&*link!=v)link=&(*link)->next;
  if(!*link){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_FAULT;}
  *link=v->next;v->next=e->voices;e->voices=v;
 }
 v->active=1;ma_mutex_unlock(&e->mutex);return 0;
}
int ssx3_native_audio_voice_stop(ssx3_native_audio_engine *e,uint32_t object){
 if(!e||!object)return SSX3_ENGINE_INVALID;
 ma_mutex_lock(&e->mutex);ssx3_native_audio_voice *v=find(e,object);
 if(e->closing||!v){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 v->active=0;v->ring_state.active=0;v->mono_state.active=0;v->ring_state.generation++;v->mono_state.generation++;
 ssx3_mono_linear_destroy(v->pitch);v->pitch=NULL;
 ma_mutex_unlock(&e->mutex);return 0;
}
int ssx3_native_audio_voice_status_get(ssx3_native_audio_engine *e,uint32_t object,ssx3_native_audio_voice_status *out){
 if(!e||!object||!out)return SSX3_ENGINE_INVALID;
 ssx3_native_audio_host_status host;int hr=ssx3_native_audio_host_get_status(e->host,&host);
 if(hr)return SSX3_ENGINE_DEVICE;
 ma_mutex_lock(&e->mutex);ssx3_native_audio_voice *v=find(e,object);
 if(e->closing||!v){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 unsigned looping=v->active?(v->is_ring?v->ring.looping:v->mono.looping):0;
 *out=(ssx3_native_audio_voice_status){v->cursor,v->active,v->fault||host.fault,v->native_error?v->native_error:host.native_error,v->active?(1u|(looping?4u:0u)):0u,v->loop_start,v->loop_length,v->guest_address,(uint32_t)v->bytes,v->pitch_q12};
 ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_OK;
}
int ssx3_native_audio_voice_pitch(ssx3_native_audio_engine *e,uint32_t object,int32_t pitch){
 if(!e||!object)return SSX3_ENGINE_INVALID;
 if(pitch< -32767||pitch>8191)return SSX3_ENGINE_UNSUPPORTED;
 ma_mutex_lock(&e->mutex);ssx3_native_audio_voice *v=find(e,object);
 if(!v||e->closing){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 /* 24EE69 publishes the requested pitch before applying it to a voice. */
 v->pitch_q12=pitch;
 if(v->is_ring&&pitch){if(v->active){v->fault=1;v->native_error=SSX3_ENGINE_UNSUPPORTED;}ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_UNSUPPORTED;}
 if(v->active&&!v->pitch&&pitch){
  int32_t old=v->mono.pitch_q12;v->mono.pitch_q12=pitch;
  v->pitch=ssx3_mono_linear_create(&v->mono,&v->mono_state);
  if(!v->pitch){v->mono.pitch_q12=old;v->fault=1;v->native_error=SSX3_ENGINE_NOMEM;ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_NOMEM;}
 }
 if(v->pitch)v->mono.pitch_q12=pitch;
 if(v->native_error==SSX3_ENGINE_NOMEM){v->fault=0;v->native_error=0;}
 ma_mutex_unlock(&e->mutex);return 0;
}
int ssx3_native_audio_voice_volume(ssx3_native_audio_engine *e,uint32_t object,int32_t value,int32_t headroom){
 if(!e||!object)return SSX3_ENGINE_INVALID;
 ma_mutex_lock(&e->mutex);ssx3_native_audio_voice *v=find(e,object);
 if(!v||e->closing){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 uint32_t bits=(uint32_t)value-(uint32_t)headroom;memcpy(&v->controls.master,&bits,sizeof bits);
 ma_mutex_unlock(&e->mutex);return 0;
}
int ssx3_native_audio_voice_routes(ssx3_native_audio_engine *e,uint32_t object,const ssx3_native_audio_mixbin *routes,size_t count){
 if(!e||!object||!routes||!count||count>8)return SSX3_ENGINE_INVALID;
 for(size_t i=0;i<count;i++)if(routes[i].bin>=32)return SSX3_ENGINE_UNSUPPORTED;
 ma_mutex_lock(&e->mutex);ssx3_native_audio_voice *v=find(e,object);
 if(!v||e->closing){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 v->controls.route_count=(uint32_t)count;
 for(size_t i=0;i<count;i++){v->controls.route[i]=(uint8_t)routes[i].bin;v->controls.bin_attenuation[routes[i].bin]=routes[i].attenuation;}
 v->routes_valid=1;ma_mutex_unlock(&e->mutex);return 0;
}
int ssx3_native_audio_voice_mixbin_volumes(ssx3_native_audio_engine *e,uint32_t object,const ssx3_native_audio_mixbin *values,size_t count){
 if(!e||!object||(!values&&count))return SSX3_ENGINE_INVALID;
 for(size_t i=0;i<count;i++)if(values[i].bin>=32)return SSX3_ENGINE_UNSUPPORTED;
 ma_mutex_lock(&e->mutex);ssx3_native_audio_voice *v=find(e,object);
 if(!v||e->closing){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 for(size_t i=0;i<count;i++)v->controls.bin_attenuation[values[i].bin]=values[i].attenuation;
 ma_mutex_unlock(&e->mutex);return 0;
}
int ssx3_native_audio_voice_filter(ssx3_native_audio_engine *e,uint32_t object,const uint32_t params[6]){
 if(!e||!object)return SSX3_ENGINE_INVALID;
 ma_mutex_lock(&e->mutex);ssx3_native_audio_voice *v=find(e,object);
 if(!v||e->closing){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 if(v->is_ring){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_UNSUPPORTED;}
 int zero=1;if(params)for(unsigned i=0;i<6;i++)if(params[i])zero=0;
 /* NULL reapplies current actual settings. A new flags=0 voice starts zero. */
 if(!v->filter&&(!params||zero)){ma_mutex_unlock(&e->mutex);return 0;}
 native_voice_filter *f=v->filter;
 if(!f){f=native_voice_filter_create();if(!f){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_NOMEM;}}
 int r=native_voice_filter_set(f,params);
 if(r){if(!v->filter)native_voice_filter_destroy(f);ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_UNSUPPORTED;}
 v->filter=f;ma_mutex_unlock(&e->mutex);return 0;
}
int ssx3_native_audio_voice_release(ssx3_native_audio_engine *e,uint32_t object){
 if(!e||!object)return SSX3_ENGINE_INVALID;
 ma_mutex_lock(&e->mutex);ssx3_native_audio_voice **link=&e->voices;
 while(*link&&(*link)->object!=object)link=&(*link)->next;
 if(e->closing||e->binding||e->operation||!*link||(*link)->active){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 ssx3_native_audio_voice *v=*link;
 if(v->backing){int r=e->backing.release(e->backing.owner,v->backing);if(r){v->fault=1;v->native_error=r;ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_BACKING;}v->backing=NULL;}
 *link=v->next;ssx3_mono_linear_destroy(v->pitch);native_voice_filter_destroy(v->filter);ma_mutex_unlock(&e->mutex);free(v);return SSX3_ENGINE_OK;
}
int ssx3_native_audio_engine_close(ssx3_native_audio_engine **owner){
 if(!owner||!*owner)return SSX3_ENGINE_INVALID;
 ssx3_native_audio_engine *e=*owner;ma_mutex_lock(&e->mutex);
 if(e->binding){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_BUSY;}
 e->closing=1;ma_mutex_unlock(&e->mutex);
 /* Host calls may wait for render; never hold the voice mutex here. */
 if(!e->host_closed){
  int stop=ssx3_native_audio_host_stop(e->host);
  int close=ssx3_native_audio_host_close(e->host);
  if(close)return SSX3_ENGINE_DEVICE;
  e->host_closed=1;if(stop)return SSX3_ENGINE_DEVICE;
 }
 ma_mutex_lock(&e->mutex);
 if(e->operation){ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_FAULT;}
 while(e->voices){
  ssx3_native_audio_voice *v=e->voices;
   if(v->backing){int r=e->backing.release(e->backing.owner,v->backing);if(r){v->fault=1;v->native_error=r;ma_mutex_unlock(&e->mutex);return SSX3_ENGINE_BACKING;}v->backing=NULL;}
  e->voices=v->next;ssx3_mono_linear_destroy(v->pitch);native_voice_filter_destroy(v->filter);free(v);
 }
 ma_mutex_unlock(&e->mutex);
 if(ssx3_native_audio_host_destroy(&e->host))return SSX3_ENGINE_DEVICE;
 ma_mutex_uninit(&e->mutex);*owner=NULL;free(e);return SSX3_ENGINE_OK;
}
