#include "host_condition.h"
#include "native_music_voice.h"
#include "native_actor.h"
#include "native_audio_voice_pool.h"
#include "native_audio_gain_channel.h"
#include "native_music_stream.h"
#include "native_renderer_numeric.h"
#include "native_software_output.h"
#include "native_music_pan.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <xmmintrin.h>

enum { MAX_FRAMES=512, SCRATCH_FRAMES=MAX_FRAMES*4+4 };
struct ssx3_native_music_voice {
 struct ssx3_native_music_stream *stream;
 struct ssx3_audio_channel_actor *actor;size_t slots[6];unsigned count;
 struct ssx3_native_music_voice **owner_voice;
 struct ssx3_native_music_stream **owner_stream;
 unsigned *owner_operations;
 uint32_t handle;
 int32_t event_volume_q16,event_volume_step,event_volume_target;
 bool volume_stop_pending;
 uint16_t source_pan[6];
 uint8_t source_table_index,source_outputs;
 int8_t source_level,source_send;
 float source_amplitude,mono_gain[6],next_mono_gain[6],last_sample[6];
 bool tail_retired[6];
 bool source_gain_configured,gain_pending;
 uint16_t source_factor;int32_t factor_argument;unsigned factor_pending,factor_next;
 struct ssx3_native_music_rate channel[6];
 struct ssx3_audio_lowpass *lowpass[6];
 struct ssx3_audio_highpass *highpass[6];
 int32_t filter_argument;unsigned filter_pending,filter_next;
 float gain[6][6],previous_gain[6][6],pan_gain[6][6];unsigned outputs;
 bool gain_dirty[6];unsigned pending_phase;
 float scratch[6][SCRATCH_FRAMES], samples[6][MAX_FRAMES];
 float *pending_output[6];size_t pending_count;unsigned pending_outputs,pending_channel;
 bool pending,playing;
};
int ssx3_native_audio_actor_open_storage(struct ssx3_audio_channel_actor **out)
{
 if(!out||*out)return EINVAL;
 struct ssx3_audio_channel_actor *a=calloc(1,sizeof(*a));if(!a)return ENOMEM;
 pthread_mutexattr_t attr;int lock_error=pthread_mutexattr_init(&attr);
 if(lock_error){free(a);return lock_error;}
 lock_error=pthread_mutexattr_settype(&attr,PTHREAD_MUTEX_RECURSIVE);
 if(!lock_error)lock_error=pthread_mutex_init(&a->lock,&attr);
 pthread_mutexattr_destroy(&attr);if(lock_error){free(a);return lock_error;}
 lock_error=ssx3_host_condition_init(&a->gate_changed);if(lock_error){pthread_mutex_destroy(&a->lock);free(a);return lock_error;}
 a->hardware_count=186;a->software_count=32;a->slot_count=218;
 a->slots=calloc(a->slot_count,sizeof(*a->slots));if(!a->slots){pthread_cond_destroy(&a->gate_changed);pthread_mutex_destroy(&a->lock);free(a);return ENOMEM;}
 a->capabilities[0]=0x420;a->capabilities[1]=0x24;a->output_rate=48000;a->allow_equal_priority=true;
 a->master_volume=127; /* 190CF4, live audio process state. */
 *out=a;return 0;
}
int ssx3_native_audio_actor_finish_default(struct ssx3_audio_channel_actor *a)
{
 if(!a||!a->slots||a->configured)return EINVAL;
 int lock_error=ssx3_native_audio_actor_lock(a);if(lock_error)return lock_error;
 /* Default output layout 5 takes 190D55's stereo pair. The mono table
  * entry is process BSS and has no constructor store. */
 a->output_mode=5;a->stereo_pan_offset[0]=0xe000;a->stereo_pan_offset[1]=0x2000;
 /* 190DD3: six-input layout, independent of the two-input mode branch. */
 const uint16_t six[6]={0xe000,0,0x2000,0xa000,0x6000,0};
 memcpy(a->six_pan_offset,six,sizeof six);
 const uint16_t positions[5]={0,0x2000,0x6000,0xa000,0xe000};
 int error=ssx3_native_audio_actor_init_pan_five(a,positions);
 if(error){ssx3_native_audio_actor_unlock(a);return error;}
 /* 1960C0 initializes the additional output-effect flag to zero. */
 a->effects_active=false;a->configured=true;return ssx3_native_audio_actor_unlock(a);
}
int ssx3_native_audio_actor_open_default(struct ssx3_audio_channel_actor **out)
{
 int error=ssx3_native_audio_actor_open_storage(out);if(error)return error;
 /* Retain an actually constructed actor on any later native lock error. */
 return ssx3_native_audio_actor_finish_default(*out);
}
int ssx3_native_audio_actor_close(struct ssx3_audio_channel_actor **owner)
{
 if(!owner||!*owner)return EINVAL;struct ssx3_audio_channel_actor *a=*owner;
 if(a->mix_pending||a->render_pending||a->effect_pool||a->suspended||a->lock_depth)return EBUSY;
 for(size_t i=0;i<a->slot_count;i++)if(a->slots[i].kind!=SSX3_AUDIO_CHANNEL_FREE)return EBUSY;
 int error=pthread_cond_destroy(&a->gate_changed);if(error)return error;
 error=pthread_mutex_destroy(&a->lock);if(error)return error;
 free(a->slots);free(a);*owner=NULL;return 0;
}
int ssx3_native_audio_actor_retire_slots(struct ssx3_audio_channel_actor *a)
{
 if(!a||a->effect_pool||a->mix_pending||a->render_pending)return EBUSY;
 for(size_t i=0;i<a->slot_count;i++)if(a->slots[i].kind!=SSX3_AUDIO_CHANNEL_FREE)return EBUSY;
 free(a->slots);a->slots=NULL;a->slot_count=0;a->hardware_count=0;a->alternate_count=0;a->software_count=0;return 0;
}
int ssx3_native_audio_actor_lock(struct ssx3_audio_channel_actor *a)
{
 if(!a)return EINVAL;int e=pthread_mutex_lock(&a->lock);if(e)return e;
 while(a->suspended&&!(a->callback_executing&&ssx3_native_actor_is_current(a->suspended_source)&&ssx3_native_actor_call_active(a->suspended_source))){
  if(ssx3_native_actor_is_current(a->suspended_source)){
   struct ssx3_native_actor *source=a->suspended_source;
   e=pthread_mutex_unlock(&a->lock);if(e)return e;
   int native=0;int ok=ssx3_native_actor_service_calls(source,&native);
   e=pthread_mutex_lock(&a->lock);if(e)return e;
   if(!ok){pthread_mutex_unlock(&a->lock);return native?native:EIO;}
   if(!a->suspended)break;
   struct timespec deadline;if((e=ssx3_host_monotonic(&deadline))){pthread_mutex_unlock(&a->lock);return e;}
   deadline.tv_nsec+=1000000;if(deadline.tv_nsec>=1000000000){deadline.tv_nsec-=1000000000;deadline.tv_sec++;}
   e=ssx3_host_condition_wait_until(&a->gate_changed,&a->lock,&deadline);if(e&&e!=ETIMEDOUT){pthread_mutex_unlock(&a->lock);return e;}
  }else {e=pthread_cond_wait(&a->gate_changed,&a->lock);if(e){pthread_mutex_unlock(&a->lock);return e;}}
 }
 if(a->lock_depth){if(!pthread_equal(a->lock_owner,pthread_self())){pthread_mutex_unlock(&a->lock);return EDEADLK;}}
 else a->lock_owner=pthread_self();
 if(a->lock_depth==UINT_MAX){pthread_mutex_unlock(&a->lock);return EOVERFLOW;}
 ++a->lock_depth;return 0;
}
int ssx3_native_audio_actor_unlock(struct ssx3_audio_channel_actor *a)
{
 if(!a||!a->lock_depth||!pthread_equal(a->lock_owner,pthread_self()))return EPERM;
 --a->lock_depth;return pthread_mutex_unlock(&a->lock);
}
struct audio_source_call {
 struct ssx3_audio_channel_actor *actor;
 void (*operation)(void *);
 void *context;
};
static void audio_source_run(void *context)
{
 struct audio_source_call *call=context;struct ssx3_audio_channel_actor *a=call->actor;
 int e=pthread_mutex_lock(&a->lock);if(e)abort();
 a->callback_executing=1;e=pthread_mutex_unlock(&a->lock);if(e)abort();
 call->operation(call->context);
 e=pthread_mutex_lock(&a->lock);if(e)abort();
 a->callback_executing=0;e=pthread_mutex_unlock(&a->lock);if(e)abort();
}
int ssx3_native_audio_actor_call_source(struct ssx3_audio_channel_actor *a,struct ssx3_native_actor *source,
 void (*operation)(void *),void *context,int *native_error)
{
 if(!a||!source||!operation||!native_error)return 0;*native_error=0;
 if(!a->lock_depth||!pthread_equal(a->lock_owner,pthread_self())){*native_error=EPERM;return 0;}
 int on_source=ssx3_native_actor_is_current(source);
 if(!on_source&&a->suspended){*native_error=EBUSY;return 0;}
 struct ssx3_native_actor_transfer transfer={0};
 *native_error=ssx3_native_actor_transfer_begin(source,&transfer);if(*native_error)return 0;
 if(on_source){int ok=ssx3_native_actor_transfer_call(&transfer,operation,context,native_error);
  int ended=ssx3_native_actor_transfer_end(&transfer);if(ended&&!*native_error)*native_error=ended;return ok&&!ended;}
 unsigned depth=a->lock_depth;
 a->suspended=1;a->suspended_source=source;a->lock_depth=0;
 for(unsigned i=0;i<depth;i++){int e=pthread_mutex_unlock(&a->lock);if(e)abort();}
 struct audio_source_call call={.actor=a,.operation=operation,.context=context};
 int ok=ssx3_native_actor_transfer_call(&transfer,audio_source_run,&call,native_error);
 for(unsigned i=0;i<depth;i++){int e=pthread_mutex_lock(&a->lock);if(e)abort();}
 a->lock_owner=pthread_self();a->lock_depth=depth;a->suspended=0;a->suspended_source=NULL;
 int e=pthread_cond_broadcast(&a->gate_changed);if(e&&!*native_error)*native_error=e;
 int ended=ssx3_native_actor_transfer_end(&transfer);if(ended&&!*native_error)*native_error=ended;
 return ok&&!e&&!ended;
}
int ssx3_native_audio_actor_init_pan_five(struct ssx3_audio_channel_actor *a,const uint16_t positions[5])
{
 if(!a||!positions||!a->slots)return EINVAL;
 if(a->mix_pending||a->render_pending)return EBUSY;
 for(size_t i=0;i<a->slot_count;i++)if(a->slots[i].kind!=SSX3_AUDIO_CHANNEL_FREE)return EBUSY;
 int error=ssx3_native_music_pan_five(a->pan_storage,positions);if(error)return error;
 a->pan_tables=(const uint8_t (*)[256])a->pan_storage;a->pan_channels=5;return 0;
}
static int retire_physical(struct ssx3_native_music_voice *);
int ssx3_native_music_voice_steal_locked(struct ssx3_native_music_voice *v)
{
 if(!v||!v->actor||!v->owner_operations)return EINVAL;
 if(*v->owner_operations||v->pending||v->actor->mix_pending||v->actor->render_pending)return EBUSY;
 for(unsigned i=0;i<v->count;i++)if(v->channel[i].pending_scratch)return EBUSY;
 v->playing=false;return retire_physical(v);
}
static bool selected_slot(const uint16_t slots[6],unsigned count,size_t slot)
{for(unsigned i=0;i<count;i++)if(slots[i]==slot)return true;return false;}
/* 197210 selects a compatible capability in source order. */
static uint16_t select_capability(const struct ssx3_audio_channel_actor *a,uint16_t request,unsigned codec)
{
 for(unsigned i=0;i<2;i++){uint16_t c=a->capabilities[i];uint16_t base=c&0x71c;
  if(request&0x71c){base&=request;if(!base)continue;}
  uint16_t extra=c&0xe0;
  if(request&0xe0){extra&=request;if(!extra)continue;}
  uint16_t chosen=base|extra;if(codec!=1&&(chosen&0x80))continue;
  if(chosen)return chosen;
 }return 0;
}
int ssx3_native_music_voice_open(struct ssx3_native_music_voice **out,struct ssx3_native_music_stream **stream,struct ssx3_audio_channel_actor *actor,uint16_t request,uint8_t priority,uint16_t pitch)
{
 if(!out||*out||!stream||!*stream||!actor||!actor->slots)return EINVAL;if(actor->mix_pending||actor->render_pending)return EBUSY;
 if(!actor->configured)return ENOTSUP;
 const struct ssx3_native_music_header *header=ssx3_native_music_stream_header(*stream);
 if(!header||(!header->channels||header->channels>6)||(header->codec!=10&&header->codec!=4)||!actor->output_rate)return ENOTSUP;
 if(actor->hardware_count>actor->slot_count||actor->alternate_count>actor->slot_count-actor->hardware_count||
    actor->software_count>actor->slot_count-actor->hardware_count-actor->alternate_count)return EINVAL;
 uint16_t chosen=select_capability(actor,request,header->codec);size_t begin,end;
 if(chosen&0x400){begin=0;end=actor->hardware_count;}
 else if(chosen&0x10){begin=actor->hardware_count;end=begin+actor->alternate_count;}
 else if(chosen&4){begin=actor->hardware_count+actor->alternate_count;end=begin+actor->software_count;}
 else return ENOTSUP;
 if(!(chosen&4)||(chosen&0x410))return ENOTSUP;
 /* 1916B0 advances the process generation before even a failed search. */
 if(!actor->effect_pool||!actor->effect_pool->process)return EINVAL;
 struct ssx3_audio_voice_process_state *process=actor->effect_pool->process;
 unsigned count=header->channels;uint16_t *selected=process->selection;
 for(unsigned n=0;n<count;n++)selected[n]=UINT16_MAX;
 uint32_t next=process->generation+0x100u;
 process->generation=(next&0x80000000u)?0:next;
 for(unsigned n=0;n<count;n++){
  uint32_t oldest=UINT32_MAX;
  for(size_t i=begin;i<end;i++)if(!selected_slot(selected,n,i)&&actor->slots[i].kind==SSX3_AUDIO_CHANNEL_FREE&&actor->slots[i].age<oldest){oldest=actor->slots[i].age;selected[n]=i;}
 }
 for(unsigned n=0;n<count;n++)if(selected[n]==UINT16_MAX){
  int best=actor->allow_equal_priority?(int)priority:(int)priority-1;uint32_t oldest=UINT32_MAX;
  for(size_t i=begin;i<end;i++){struct ssx3_audio_channel_slot *slot=&actor->slots[i];
   if(selected_slot(selected,count,i)||slot->kind==SSX3_AUDIO_CHANNEL_FREE||slot->priority>=101)continue;
   if(slot->priority<best||(slot->priority==best&&slot->age<oldest)){best=slot->priority;oldest=slot->age;selected[n]=i;}
  }
  if(selected[n]==UINT16_MAX)return ENOSPC;
 }
 for(unsigned i=1;i<count;i++){uint16_t value=selected[i];unsigned j=i;while(j&&selected[j-1]>value){selected[j]=selected[j-1];--j;}selected[j]=value;}
 uint32_t handle=process->generation|(uint32_t)selected[0];
 for(unsigned n=0;n<count;n++){
  if(selected[n]>=actor->slot_count)return ENOTSUP;
  struct ssx3_audio_channel_slot *slot=&actor->slots[selected[n]];
  if(slot->kind==SSX3_AUDIO_CHANNEL_OTHER){
   if(!actor->effect_pool||!slot->group)return ENOTSUP;
   int error=ssx3_audio_voice_pool_release_locked(actor->effect_pool,slot->group);if(error)return error;
   slot=&actor->slots[selected[n]];
   if(slot->kind!=SSX3_AUDIO_CHANNEL_FREE)return EBUSY;
  }
  if(slot->kind==SSX3_AUDIO_CHANNEL_MUSIC){
   struct ssx3_native_music_voice *victim=slot->music;
   /* 192760 stops the physical software components only. The lower
    * stream and its pending callbacks remain owned by their real caller. */
   if(!victim||!victim->owner_voice||!victim->owner_stream||!victim->owner_operations)return ENOTSUP;
   if(*victim->owner_operations)return EBUSY;
   int error=ssx3_native_music_voice_steal_locked(victim);if(error)return error;
  }
 }
 struct ssx3_native_music_voice *v=calloc(1,sizeof(*v));if(!v)return ENOMEM;
 int error=0;for(unsigned n=0;n<count&&!error;n++)error=ssx3_native_music_rate_init(&v->channel[n],*stream,n,header->sample_rate,actor->output_rate,pitch);
 /* 1916B0 sorts the distinct slots; 193D90 selects the channel with
  * the greatest slot number as 1942B0's progress reference. */
 if(!error)error=ssx3_native_music_stream_bind_channels(*stream,(int)count-1);
 if(error){free(v);return error;}v->stream=*stream;v->actor=actor;v->count=count;v->handle=handle;
 for(unsigned n=0;n<count;n++){if(selected[n]>=actor->slot_count){free(v);return ENOTSUP;}v->slots[n]=selected[n];actor->slots[selected[n]]=(struct ssx3_audio_channel_slot){.kind=SSX3_AUDIO_CHANNEL_MUSIC,.music=v,.age=actor->time,.priority=priority,.state=1};}
 v->source_factor=pitch;*stream=NULL;*out=v;return 0;
}
int ssx3_native_music_voice_gains(struct ssx3_native_music_voice *v,const float gain[6][6],unsigned outputs)
{
 if(!v||!gain||!outputs||outputs>6)return EINVAL;if(v->pending||v->actor->mix_pending||v->actor->render_pending)return EBUSY;
 memcpy(v->gain,gain,v->count*sizeof(v->gain[0]));v->outputs=outputs;
 for(unsigned c=0;c<v->count;c++)v->gain_dirty[c]=true;return 0;
}
static int prepare_pan(struct ssx3_native_music_voice *v,const uint16_t pan[6],unsigned outputs)
{
 if(!v||!pan||!outputs||outputs>6||!v->actor->pan_tables||!v->actor->pan_channels||v->actor->pan_channels>outputs||v->actor->pan_channels>6)return EINVAL;
 if(v->pending||v->actor->mix_pending||v->actor->render_pending)return EBUSY;
 uint32_t raw255=0x3b808081u;float scale255;memcpy(&scale255,&raw255,sizeof scale255);
 for(unsigned c=0;c<v->count;c++)for(unsigned b=0;b<v->actor->pan_channels;b++)
  v->pan_gain[c][b]=ssx3_native_original_mul_f32((float)v->actor->pan_tables[b][pan[c]>>8],scale255);
 v->outputs=outputs;return 0;
}
static int apply_gain(struct ssx3_native_music_voice *v,int8_t level,float volume)
{
 uint32_t raw127=0x3c010204u;float scale127;memcpy(&scale127,&raw127,sizeof scale127);
 float base=ssx3_native_original_mul3_f32((float)level,volume,scale127);
 for(unsigned c=0;c<v->count;c++)for(unsigned b=0;b<v->actor->pan_channels;b++){
  float gain=ssx3_native_original_mul_f32(base,v->pan_gain[c][b]);
  v->gain[c][b]=ssx3_native_original_load_store_f32(gain);
 }
 for(unsigned c=0;c<v->count;c++)v->gain_dirty[c]=true;return 0;
}
int ssx3_native_music_voice_update_pan(struct ssx3_native_music_voice *v,const uint16_t pan[6],int8_t level,float volume,unsigned outputs)
{
 int error=prepare_pan(v,pan,outputs);return error?error:apply_gain(v,level,volume);
}
int ssx3_native_music_voice_set_pan(struct ssx3_native_music_voice *v,int32_t pan,int32_t secondary)
{
 if(!v||!v->owner_voice||!v->source_gain_configured)return EINVAL;
 if(v->pending||v->actor->mix_pending||v->actor->render_pending)return EBUSY;
 /*18E3A0 clamps/stores elevation, but1929D0's software gain calculation
  * never consumes it. The stream's real event retains it for header reuse. */
 (void)secondary;
 uint16_t positions[6];memcpy(positions,v->source_pan,v->count*sizeof *positions);
 if(v->count==1)positions[0]=(uint16_t)((uint32_t)positions[0]+(uint32_t)pan);
 int error=prepare_pan(v,positions,v->source_outputs);if(error)return error;
 return apply_gain(v,v->source_level,v->source_amplitude);
}
int ssx3_native_music_voice_set_highpass(struct ssx3_native_music_voice *v,uint16_t cutoff)
{
 if(!v||!v->owner_voice)return EINVAL;
 if(v->playing||v->pending||v->actor->mix_pending||v->actor->render_pending)return EBUSY;
 for(unsigned i=0;i<v->count;i++){
  if(v->tail_retired[i])return ESTALE;
  int error=ssx3_audio_highpass_set(&v->highpass[i],v->actor->output_rate,cutoff);if(error)return error;
 }
 return 0;
}
int ssx3_native_music_voice_start(struct ssx3_native_music_voice *v)
{
 if(!v||!v->outputs)return EINVAL;if(v->pending||v->actor->mix_pending||v->actor->render_pending)return EBUSY;
 for(unsigned c=0;c<v->count;c++){memcpy(v->previous_gain[c],v->gain[c],sizeof(v->gain[c]));v->mono_gain[c]=v->next_mono_gain[c];v->gain_dirty[c]=false;}
 v->playing=true;return 0;
}
/* 195930's 16-sample gain transition keeps the PC24 intermediates live
 * until each output store; it is not the later SSE steady-state mixer. */
static void transition(float *destination,const float *samples,float previous,float next)
{
 uint32_t raw=0x3d70f0f1u;float factor;memcpy(&factor,&raw,sizeof factor);
 double delta=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(next,previous),factor);
 for(unsigned i=0;i<16;i++){
  double ramp;
  if(i==0)ramp=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(previous),delta);
  else if(i==1)ramp=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_add_registers(delta,delta),previous);
  else ramp=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_registers(ssx3_native_pc24_load_extended((float)(i+1)),delta),previous);
  ramp=ssx3_native_pc24_mul_extended(ramp,samples[i]);
  destination[i]=ssx3_native_pc24_add_store(ramp,destination[i]);
 }
}
static void filter_samples(struct ssx3_audio_channel_actor *actor,struct ssx3_audio_highpass *high,
 struct ssx3_audio_lowpass *low,float *samples,float *scratch,size_t needed,size_t produced)
{
 if(!produced)return;
 if(actor){
  size_t *span=scratch==actor->software_output?&actor->software_output_written:&actor->software_scratch_written;
  if(needed>*span)*span=needed;
  if(produced>actor->software_output_written)actor->software_output_written=produced;
  if(high){
   if(produced>actor->software_scratch_written)actor->software_scratch_written=produced;
   ssx3_audio_highpass_process(high,actor->software_scratch,samples,produced);
  }
 }
 ssx3_audio_lowpass_process(low,samples,produced);
}
static int mix_channel(struct ssx3_native_music_voice *v,unsigned channel,float *const output[],unsigned outputs,size_t count)
{
 if(!v||!output||!outputs||outputs>6||outputs!=v->outputs||count<16||(count&15u)||count>MAX_FRAMES)return EINVAL;
 for(unsigned i=0;i<outputs;i++)if(!output[i])return EINVAL;
 int software=v->slots[channel]>=v->actor->hardware_count+v->actor->alternate_count;
 float *samples=software?v->actor->software_output:v->samples[channel];
 float *rate_output=software&&v->highpass[channel]?v->actor->software_scratch:samples;
 float *scratch=software?(v->channel[channel].step==0x10000u?rate_output:v->highpass[channel]?samples:v->actor->software_scratch):v->scratch[channel];
 if(v->pending){if(count!=v->pending_count||outputs!=v->pending_outputs||channel!=v->pending_channel)return EBUSY;
  for(unsigned i=0;i<outputs;i++)if(output[i]!=v->pending_output[i])return EBUSY;
 }else{v->pending=true;v->pending_count=count;v->pending_outputs=outputs;v->pending_channel=channel;v->pending_phase=0;
  for(unsigned i=0;i<outputs;i++)v->pending_output[i]=output[i];}
 {size_t produced=0;int error;
  if(!v->pending_phase&&v->gain_dirty[channel]){
   size_t needed=v->channel[channel].step==0x10000u?20:
    (size_t)(((uint64_t)v->channel[channel].phase+(uint64_t)v->channel[channel].step*16)>>16)+4;
   error=ssx3_native_music_rate_pull(&v->channel[channel],16,rate_output,scratch,SCRATCH_FRAMES,&produced);
   if(error)return error;
   filter_samples(software?v->actor:NULL,v->highpass[channel],v->lowpass[channel],samples,scratch,needed,produced);
   if(produced)v->last_sample[channel]=samples[produced-1];
   for(unsigned bus=0;bus<outputs;bus++){
    float before=v->previous_gain[channel][bus],after=v->gain[channel][bus];
    int equal=produced?ssx3_native_float_equal(before,after):0;
    if(produced){if(!equal)transition(output[bus],samples,before,after);
     else if(!ssx3_native_float_equal(after,0.0f)){
      __m128 g=_mm_set_ss(after);for(size_t i=produced;i;i--){__m128 x=_mm_load_ss(samples+i-1),d=_mm_load_ss(output[bus]+i-1);
       x=_mm_mul_ss(x,g);x=_mm_add_ss(x,d);_mm_store_ss(output[bus]+i-1,x);}}
    }
    if(!produced||!equal)v->previous_gain[channel][bus]=after;
   }
   if(!produced)v->mono_gain[channel]=v->next_mono_gain[channel];
   v->gain_dirty[channel]=false;v->pending_phase=produced?1:2;
  }else if(!v->pending_phase)v->pending_phase=2;
  size_t offset=v->pending_phase==1?16:0,remaining=count-offset;
  if(!remaining){v->pending_phase=0;v->pending=false;return 0;}
  size_t needed=v->channel[channel].step==0x10000u?remaining+4:
   (size_t)(((uint64_t)v->channel[channel].phase+(uint64_t)v->channel[channel].step*remaining)>>16)+4;
  error=ssx3_native_music_rate_pull(&v->channel[channel],remaining,rate_output,scratch,SCRATCH_FRAMES,&produced);
  if(error)return error;
  filter_samples(software?v->actor:NULL,v->highpass[channel],v->lowpass[channel],samples,scratch,needed,produced);
  if(produced)v->last_sample[channel]=samples[produced-1];
  for(unsigned bus=0;bus<outputs;bus++){
   float gain=v->gain[channel][bus];if(ssx3_native_float_equal(gain,0.0f))continue;
   __m128 g=_mm_set_ss(gain);
   for(size_t i=produced;i;i--){__m128 sample=_mm_load_ss(samples+i-1);
    __m128 dst=_mm_load_ss(output[bus]+offset+i-1);sample=_mm_mul_ss(sample,g);sample=_mm_add_ss(sample,dst);_mm_store_ss(output[bus]+offset+i-1,sample);}
  }
  v->pending_phase=0;
 }
 v->pending=false;return 0;
}
/* The same 1962A0 bus operation for a native code-10 component. Admission
 * requires its real rate, envelope and live gains to have been installed. */
static int mix_effect(struct ssx3_audio_voice_pool *pool,struct ssx3_audio_voice_group *g,unsigned channel,
 float *const output[],unsigned outputs,size_t count)
{
 struct ssx3_audio_software_component *c=&g->component[channel];
 float *samples=g->hardware_family?c->samples:pool->actor->software_output;
 float *rate_output=c->highpass?pool->actor->software_scratch:samples;
 float *scratch=g->hardware_family?c->scratch:(g->rate[channel].step==0x10000u?rate_output:c->highpass?samples:pool->actor->software_scratch);
 if(!g->mixer_ready||!c->active||!g->rate[channel].voice)return ENOTSUP;
 if(g->hardware_family&&g->rate[channel].paused)return 0;
 if(g->hardware_family&&c->gain_dirty&&!c->pending_phase){memcpy(c->previous_bus_gain,c->bus_gain,sizeof c->bus_gain);c->mono_gain=c->next_mono_gain;c->gain_dirty=0;}
 size_t produced=0;
 if(!c->pending_phase&&c->gain_dirty){
  if(!ssx3_audio_bank_rate_pull(&g->rate[channel],16,rate_output,scratch,2052,&produced))return EIO;
  if(g->hardware_family){int e=ssx3_audio_hardware_filter_process(c->hardware_filter,samples,produced);if(e)return e;}
  else filter_samples(pool->actor,c->highpass,c->lowpass,samples,scratch,0,produced);
  if(produced)c->last_sample=samples[produced-1];else c->mono_gain=c->next_mono_gain;
  for(unsigned bus=0;bus<outputs;bus++){
   float before=c->previous_bus_gain[bus],after=c->bus_gain[bus];
   int equal=produced?ssx3_native_float_equal(before,after):0;
   if(produced&&!equal)transition(output[bus],samples,before,after);
   else if(produced&&!ssx3_native_float_equal(after,0.0f)){
    __m128 gain=_mm_set_ss(after);
    for(size_t i=produced;i;i--){__m128 x=_mm_load_ss(samples+i-1),d=_mm_load_ss(output[bus]+i-1);
     x=_mm_mul_ss(x,gain);x=_mm_add_ss(x,d);_mm_store_ss(output[bus]+i-1,x);}
   }
   if(!produced||!equal)c->previous_bus_gain[bus]=after;
  }
  c->gain_dirty=0;c->pending_phase=produced?1:2;
 }else if(!c->pending_phase)c->pending_phase=2;
 size_t offset=c->pending_phase==1?16:0,remaining=count-offset;
 if(remaining){
  if(!ssx3_audio_bank_rate_pull(&g->rate[channel],remaining,rate_output,scratch,2052,&produced))return EIO;
  if(g->hardware_family){int e=ssx3_audio_hardware_filter_process(c->hardware_filter,samples,produced);if(e)return e;}
  else filter_samples(pool->actor,c->highpass,c->lowpass,samples,scratch,0,produced);
  if(!produced){
   if(g->voice.channel[channel].remaining)return ENOTSUP;
   return ssx3_audio_voice_pool_finish_component(pool,g,channel);
  }
  c->last_sample=samples[produced-1];
  for(unsigned bus=0;bus<outputs;bus++){
   float value=c->bus_gain[bus];if(ssx3_native_float_equal(value,0.0f))continue;
   __m128 gain=_mm_set_ss(value);
   for(size_t i=produced;i;i--){__m128 x=_mm_load_ss(samples+i-1),d=_mm_load_ss(output[bus]+offset+i-1);
    x=_mm_mul_ss(x,gain);x=_mm_add_ss(x,d);_mm_store_ss(output[bus]+offset+i-1,x);}
  }
 }
 c->pending_phase=0;return 0;
}
static int actor_mix_locked(struct ssx3_audio_channel_actor *a,float *const output[],unsigned outputs,size_t count)
{
 if(!a||!a->slots||!output||!outputs||outputs>6||count<16||(count&15u)||count>MAX_FRAMES)return EINVAL;
 if(a->effects_active)return ENOTSUP;
 if(!a->configured)for(size_t i=0;i<a->slot_count;i++)if(a->slots[i].kind!=SSX3_AUDIO_CHANNEL_FREE)return ENOTSUP;
 if(a->hardware_count>a->slot_count||a->alternate_count>a->slot_count-a->hardware_count||
    a->software_count>a->slot_count-a->hardware_count-a->alternate_count)return EINVAL;
 for(unsigned i=0;i<outputs;i++)if(!output[i])return EINVAL;
 size_t begin=0,end=a->hardware_count+a->alternate_count+a->software_count;
 if(a->mix_pending){if(count!=a->mix_count||outputs!=a->mix_outputs)return EBUSY;
  for(unsigned i=0;i<outputs;i++)if(output[i]!=a->mix_output[i])return EBUSY;
 }else{
  /* Other real software voices need their native execution owner before this
   * operation can consume the shared actor graph. */
  for(size_t i=begin;i<end;i++)if(a->slots[i].kind==SSX3_AUDIO_CHANNEL_OTHER&&
    (!a->slots[i].group||(!a->slots[i].group->stopped&&!a->slots[i].group->mixer_ready)))return ENOTSUP;
  a->mix_pending=true;a->mix_slot=begin;a->mix_count=count;a->mix_outputs=outputs;
  for(unsigned i=0;i<outputs;i++)a->mix_output[i]=output[i];
 }
 while(a->mix_slot<end){size_t i=a->mix_slot;struct ssx3_audio_channel_slot *slot=&a->slots[i];
  if(slot->kind==SSX3_AUDIO_CHANNEL_MUSIC){struct ssx3_native_music_voice *v=slot->music;
   if(!v||v->actor!=a)return EINVAL;
   unsigned channel=0;while(channel<v->count&&v->slots[channel]!=i)channel++;if(channel==v->count)return EINVAL;
   if(v->playing){int error=mix_channel(v,channel,output,outputs,count);if(error)return error;}
  }else if(slot->kind==SSX3_AUDIO_CHANNEL_OTHER){
   struct ssx3_audio_voice_group *g=slot->group;
   if(!g)return ENOTSUP;
   if(g->stopped){a->mix_slot++;continue;}
   if(!g->mixer_ready||!a->effect_pool||a->effect_pool->mixer_channels!=outputs)return ENOTSUP;
   unsigned channel=g->slots[0]==i?0:1;
   if(channel>=g->count||g->slots[channel]!=i)return EINVAL;
   int error=mix_effect(a->effect_pool,g,channel,output,outputs,count);if(error)return error;
  }else if(slot->kind!=SSX3_AUDIO_CHANNEL_FREE)return ENOTSUP;
  a->mix_slot++;
 }
 a->mix_pending=false;return 0;
}
static int actor_render_locked(struct ssx3_audio_channel_actor *a,float *const buses[],unsigned outputs,size_t count,int16_t *pcm,size_t samples)
{
 if(!a||!buses||!pcm||(outputs!=2&&outputs!=4&&outputs!=6)||count<16||(count&15u)||count>MAX_FRAMES||samples<count*outputs)return EINVAL;
 if(!a->slots||a->effects_active)return ENOTSUP;
 if(!a->configured)for(size_t i=0;i<a->slot_count;i++)if(a->slots[i].kind!=SSX3_AUDIO_CHANNEL_FREE)return ENOTSUP;
 if(a->hardware_count>a->slot_count||a->alternate_count>a->slot_count-a->hardware_count||a->software_count>a->slot_count-a->hardware_count-a->alternate_count)return EINVAL;
 size_t begin=0,end=a->hardware_count+a->alternate_count+a->software_count;
 if(!a->render_pending)for(size_t i=begin;i<end;i++)if(a->slots[i].kind==SSX3_AUDIO_CHANNEL_OTHER&&
    (!a->slots[i].group||(!a->slots[i].group->stopped&&!a->slots[i].group->mixer_ready)))return ENOTSUP;
 for(unsigned i=0;i<outputs;i++)if(!buses[i])return EINVAL;
 if(a->render_pending){if(a->render_pcm!=pcm||a->render_samples!=samples||a->render_count!=count||a->render_outputs!=outputs)return EBUSY;
  for(unsigned i=0;i<outputs;i++)if(a->render_buses[i]!=buses[i])return EBUSY;}
 else {if(a->mix_pending)return EBUSY;
  for(unsigned i=0;i<outputs;i++)memset(buses[i],0,count*sizeof(float));
  if(a->effect_pool){
   if(a->effect_pool->mixer_mono_enabled||a->effect_pool->mixer_channels!=outputs)return ENOTSUP;
   int error=ssx3_audio_voice_pool_mix_tails(a->effect_pool,NULL,buses);if(error)return error;
  }
  a->render_pending=true;a->render_pcm=pcm;a->render_samples=samples;a->render_count=count;a->render_outputs=outputs;
  for(unsigned i=0;i<outputs;i++)a->render_buses[i]=buses[i];}
 int error=actor_mix_locked(a,buses,outputs,count);if(error)return error;
 error=ssx3_native_software_output(buses,outputs,count,pcm,samples);
 if(!error)a->render_pending=false;return error;
}
int ssx3_native_audio_actor_mix(struct ssx3_audio_channel_actor *a,float *const output[],unsigned outputs,size_t count)
{
 if(!a)return EINVAL;int error=ssx3_native_audio_actor_lock(a);if(error)return error;
 int result=actor_mix_locked(a,output,outputs,count);error=ssx3_native_audio_actor_unlock(a);return result?result:error;
}
int ssx3_native_audio_actor_render(struct ssx3_audio_channel_actor *a,float *const buses[],unsigned outputs,size_t count,int16_t *pcm,size_t samples)
{
 if(!a)return EINVAL;int error=ssx3_native_audio_actor_lock(a);if(error)return error;
 int result=actor_render_locked(a,buses,outputs,count,pcm,samples);error=ssx3_native_audio_actor_unlock(a);return result?result:error;
}
void ssx3_native_audio_actor_abandon_stopped(struct ssx3_audio_channel_actor *a)
{
 if(!a||!a->slots)return;
 for(size_t i=0;i<a->slot_count;i++)if(a->slots[i].kind==SSX3_AUDIO_CHANNEL_MUSIC){
  struct ssx3_native_music_voice *v=a->slots[i].music;
  if(v&&v->pending){for(unsigned c=0;c<v->count;c++)ssx3_native_music_rate_abandon_stopped(&v->channel[c]);v->pending=false;}
 }
 a->mix_pending=false;a->render_pending=false;
}
struct ssx3_native_music_stream *ssx3_native_music_voice_stream(struct ssx3_native_music_voice *v)
{return v?v->stream:NULL;}
int ssx3_native_music_voice_is_primary(const struct ssx3_native_music_voice *v,size_t slot)
{return v&&v->count&&v->slots[0]==slot;}
int ssx3_native_music_voice_bind_owner(struct ssx3_native_music_voice *v,
 struct ssx3_native_music_voice **voice,struct ssx3_native_music_stream **stream,unsigned *operations,int8_t volume)
{
 if(!v||!voice||*voice!=v||!stream||*stream||!operations||v->owner_voice||v->owner_stream)return EINVAL;
 v->owner_voice=voice;v->owner_stream=stream;v->owner_operations=operations;v->event_volume_q16=(int32_t)volume*65536;return 0;
}
int ssx3_native_music_voice_live_volume(struct ssx3_native_music_voice *v,int32_t *out)
{
 if(!v||!out||!v->owner_voice)return EINVAL;
 uint32_t bits;memcpy(&bits,&v->event_volume_q16,sizeof bits);
 int16_t high;uint16_t high_bits=(uint16_t)(bits>>16);memcpy(&high,&high_bits,sizeof high);
 *out=high;return 0;
}
int ssx3_native_music_voice_gain_snapshot(struct ssx3_native_music_voice *v,struct ssx3_native_music_voice_gain_snapshot *out)
{
 if(!v||!v->owner_voice||!out)return EINVAL;
 *out=(struct ssx3_native_music_voice_gain_snapshot){v->handle,v->event_volume_q16,v->event_volume_step,v->event_volume_target,v->source_amplitude,v->playing,v->source_gain_configured,v->gain_pending,v->last_sample[0]};
 return 0;
}
static int calculate_amplitude(struct ssx3_native_music_voice *v)
{
 if(!v||!v->source_gain_configured)return EINVAL;
 /* 192FD0's dry amplitude is independent of the separately retained send. */
 int32_t volume;int error=ssx3_native_music_voice_live_volume(v,&volume);if(error)return error;
 struct ssx3_audio_gain_channel channel={.table_index=v->source_table_index};
 float amplitude;
 error=ssx3_audio_gain_channel_recalculate(&channel,(int16_t)volume,127,127,v->actor->master_volume,&amplitude);
 if(error)return error;
 v->source_amplitude=amplitude;
 return 0;
}
int ssx3_native_music_voice_refresh_send(struct ssx3_native_music_voice *v)
{
 if(!v||!v->source_gain_configured)return EINVAL;
 if(v->actor->effects_active||v->pending||v->actor->mix_pending||v->actor->render_pending)return EBUSY;
 int32_t product=(int32_t)(int8_t)v->source_table_index*(int32_t)v->source_send*(int32_t)v->actor->software_send_scale;
 uint32_t bits=(uint32_t)product;bits=(bits>>6)|((bits&0x80000000u)?0xfc000000u:0u);
 int16_t level=(int16_t)(uint16_t)bits;uint32_t raw=0x38000100u;float scale;memcpy(&scale,&raw,sizeof scale);
 float target=ssx3_native_original_mul3_f32((float)level,v->source_amplitude,scale);
 for(unsigned i=0;i<v->count;i++){v->next_mono_gain[i]=target;v->gain_dirty[i]=true;}
 return 0;
}
int ssx3_native_music_voice_refresh_gain(struct ssx3_native_music_voice *v)
{
 int error=calculate_amplitude(v);if(error)return error;
 if(v->pending||v->actor->mix_pending||v->actor->render_pending)return EBUSY;
 error=apply_gain(v,v->source_level,v->source_amplitude);
 if(!error)v->gain_pending=false;return error;
}
int ssx3_native_music_voice_set_level(struct ssx3_native_music_voice *v,int8_t value)
{
 if(!v||!v->owner_voice||!v->source_gain_configured)return EINVAL;
 v->source_level=value;
 if(v->pending||v->actor->mix_pending||v->actor->render_pending)return EBUSY;
 return apply_gain(v,v->source_level,v->source_amplitude);
}
int ssx3_native_music_voice_set_send_zero(struct ssx3_native_music_voice *v,int8_t value)
{
 if(!v||!v->owner_voice||!v->source_gain_configured)return EINVAL;
 v->source_send=value;
 return ssx3_native_music_voice_refresh_send(v);
}
int ssx3_native_music_voice_set_factor(struct ssx3_native_music_voice *v,int32_t factor)
{
 if(!v||!v->owner_voice)return EINVAL;
 if(v->factor_pending){if(v->factor_argument!=factor)return EBUSY;}
 else {if((int32_t)v->source_factor==factor)return 0;v->source_factor=(uint16_t)factor;v->factor_argument=factor;v->factor_pending=1;v->factor_next=0;}
 const struct ssx3_native_music_header *header=ssx3_native_music_stream_header(v->stream);
 if(!header)return EINVAL;
 while(v->factor_next<v->count){
  int error=ssx3_native_music_rate_set(&v->channel[v->factor_next],header->sample_rate,v->actor->output_rate,v->source_factor);
  if(error)return error;++v->factor_next;
 }
 v->factor_pending=0;return 0;
}
int ssx3_native_music_voice_set_volume(struct ssx3_native_music_voice *v,int32_t value)
{
 if(!v||!v->owner_voice)return EINVAL;
 uint32_t bits=(uint32_t)value<<16;int32_t volume;memcpy(&volume,&bits,sizeof volume);
 v->event_volume_step=0;
 if(v->event_volume_q16==volume&&!v->gain_pending)return 0;
 v->event_volume_q16=volume;v->gain_pending=true;
 int error=ssx3_native_music_voice_refresh_gain(v);
 if(!error)v->gain_pending=false;return error;
}
int ssx3_native_music_voice_set_filter(struct ssx3_native_music_voice *v,int32_t cutoff)
{
 if(!v||!v->owner_voice)return EINVAL;
 if(v->pending||v->actor->mix_pending||v->actor->render_pending)return EBUSY;
 if(v->filter_pending){if(v->filter_argument!=cutoff)return EBUSY;}
 else {v->filter_pending=1;v->filter_argument=cutoff;v->filter_next=0;}
 for(;v->filter_next<v->count;++v->filter_next){
  int error=ssx3_audio_lowpass_set(&v->lowpass[v->filter_next],v->actor->output_rate,cutoff);
  if(error)return error;
 }
 v->filter_pending=0;return 0;
}
int ssx3_native_music_voice_ramp_volume(struct ssx3_native_music_voice *v,int32_t duration,int32_t target)
{
 if(!v||!v->owner_voice)return EINVAL;
 if(v->pending||v->actor->mix_pending||v->actor->render_pending||v->volume_stop_pending)return EBUSY;
 if(duration<=0)duration=1;
 uint32_t bits=(uint32_t)target<<16,difference=bits-(uint32_t)v->event_volume_q16;
 int32_t signed_difference;memcpy(&signed_difference,&difference,sizeof signed_difference);
 memcpy(&v->event_volume_target,&bits,sizeof bits);
 v->event_volume_step=signed_difference/duration;return 0;
}
int ssx3_native_music_voice_tick_volume(struct ssx3_native_music_voice *v)
{
 if(!v||!v->owner_voice)return EINVAL;
 if(v->volume_stop_pending){
  int error=ssx3_native_music_voice_steal_locked(v);
  if(!error)v->volume_stop_pending=false;return error;
 }
 if(v->gain_pending)return ssx3_native_music_voice_refresh_gain(v);
 int32_t step=v->event_volume_step;if(!step)return 0;
 uint32_t bits=(uint32_t)v->event_volume_q16+(uint32_t)step;
 memcpy(&v->event_volume_q16,&bits,sizeof bits);
 if((step<0&&v->event_volume_q16<=v->event_volume_target)||
    (step>=0&&v->event_volume_q16>=v->event_volume_target)){
  v->event_volume_q16=v->event_volume_target;v->event_volume_step=0;
 }
 /*18E1A8 stops a negative physical voice, keeping the real lower stream
  * for its caller. Reuse and queued chunk retirement remain separate. */
 if(v->event_volume_q16<0){
  v->volume_stop_pending=true;
  int error=ssx3_native_music_voice_steal_locked(v);
  if(!error)v->volume_stop_pending=false;return error;
 }
 v->gain_pending=true;return ssx3_native_music_voice_refresh_gain(v);
}
int ssx3_native_music_voice_configure_gain(struct ssx3_native_music_voice *v,uint8_t index,int8_t level,int8_t send,const uint16_t pan[6],unsigned outputs)
{
 if(!v||!pan||!outputs||outputs>6)return EINVAL;
 v->source_table_index=index;v->source_level=level;v->source_send=send;
 memcpy(v->source_pan,pan,v->count*sizeof(*pan));v->source_outputs=(uint8_t)outputs;v->source_gain_configured=true;
 int error=calculate_amplitude(v);if(error)return error;
 error=prepare_pan(v,v->source_pan,outputs);if(error)return error;
 error=ssx3_native_music_voice_refresh_send(v);if(error)return error;
 return apply_gain(v,v->source_level,v->source_amplitude);
}
static int retire_physical(struct ssx3_native_music_voice *v)
{
 struct ssx3_audio_voice_pool *pool=v->actor->effect_pool;
 if(!pool||pool->actor!=v->actor||v->actor->pan_channels>pool->mixer_channels)return EINVAL;
 for(unsigned i=0;i<v->count;i++)if(!v->tail_retired[i]){
  struct ssx3_audio_channel_slot *slot=&v->actor->slots[v->slots[i]];
  if(slot->music!=v)return EINVAL;
  pool->process->mixer_tail=ssx3_native_original_mul_add_f32(v->mono_gain[i],v->last_sample[i],pool->process->mixer_tail);
  for(unsigned j=0;j<v->actor->pan_channels;j++)
   pool->process->mixer_bus_tail[j]=ssx3_native_original_mul_add_f32(v->last_sample[i],v->previous_gain[i][j],pool->process->mixer_bus_tail[j]);
  ssx3_audio_lowpass_close(&v->lowpass[i]);ssx3_audio_highpass_close(&v->highpass[i]);
  v->tail_retired[i]=true;slot->kind=SSX3_AUDIO_CHANNEL_FREE;slot->music=NULL;
  slot->state=0;slot->event_tag=0;slot->event_last=0;slot->age=v->actor->time;
 }
 return 0;
}
int ssx3_native_music_voice_stop_continue(struct ssx3_native_music_voice **pointer,struct ssx3_native_music_stream **stream,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};
 if(!pointer||!*pointer||!stream||*stream)return EINVAL;
 struct ssx3_native_music_voice *v=*pointer;
 if(v->actor->mix_pending||v->actor->render_pending||v->pending)return EBUSY;
 for(unsigned i=0;i<v->count;i++)if(v->channel[i].pending_scratch)return EBUSY;
 v->playing=false;int error=retire_physical(v);if(error)return error;
 error=ssx3_native_music_stream_stop_playback_continue(v->stream,out);
 if(!out->completed)return error;
 *stream=v->stream;free(v);*pointer=NULL;return out->cleanup_error;
}
int ssx3_native_music_voice_stop(struct ssx3_native_music_voice **pointer,struct ssx3_native_music_stream **stream)
{
 struct ssx3_native_strm_retirement out={0};int error=ssx3_native_music_voice_stop_continue(pointer,stream,&out);
 return out.completed&&out.operation_error?out.operation_error:error;
}
int ssx3_native_music_voice_close_continue(struct ssx3_native_music_voice **pointer,struct ssx3_native_file_result *result,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};
 if(!pointer||!*pointer||!result)return EINVAL;struct ssx3_native_music_voice *v=*pointer;
 if(v->actor->mix_pending||v->actor->render_pending)return EBUSY;
 v->playing=false;
 if(v->pending){for(unsigned i=0;i<v->count;i++)ssx3_native_music_rate_abandon_stopped(&v->channel[i]);v->pending=false;}
 int error=retire_physical(v);if(error)return error;
 error=ssx3_native_music_stream_close_continue(&v->stream,result,out,false);if(!out->completed)return error;
 free(v);*pointer=NULL;return out->cleanup_error;
}
int ssx3_native_music_voice_close(struct ssx3_native_music_voice **pointer,struct ssx3_native_file_result *result)
{
 struct ssx3_native_strm_retirement out={0};int error=ssx3_native_music_voice_close_continue(pointer,result,&out);
 return out.completed&&out.operation_error?out.operation_error:error;
}

uint32_t ssx3_native_music_voice_handle(const struct ssx3_native_music_voice *voice)
{return voice?voice->handle:UINT32_MAX;}
/* Borrow is valid only while the owning sound actor is locked. */
struct ssx3_native_music_voice *ssx3_native_music_voice_lookup_locked(struct ssx3_audio_channel_actor *actor,uint32_t handle)
{
 if(!actor||!actor->slots||(handle&0x80000000u))return NULL;
 size_t index=handle&0xffu;
 if(index>=actor->slot_count)return NULL;
 struct ssx3_audio_channel_slot *slot=&actor->slots[index];
 struct ssx3_native_music_voice *voice=slot->kind==SSX3_AUDIO_CHANNEL_MUSIC?slot->music:NULL;
 return voice&&slot->state&&voice->handle==handle&&voice->slots[0]==index?voice:NULL;
}
