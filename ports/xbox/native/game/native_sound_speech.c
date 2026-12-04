#include "native_sound_speech.h"
#include "native_sound_player_finish.h"
#include "native_sound_process.h"
#include "native_process_callbacks.h"
#include "native_sound_context.h"
#include "native_sound_streams.h"
#include "native_strm_owner.h"
#include "native_speech_config.h"
#include "native_speech_selection.h"
#include "native_renderer_numeric.h"
#include "native_sound_clock.h"
#include "native_sound_master_settings.h"
#include "native_audio_stream_registry.h"
#include "native_audio_tick_owner.h"
#include "native_music_voice.h"
#include "native_sound_inherited.h"
#include "native_game_services.h"
#include "native_speech_player_entity.h"
#include "native_player_owner.h"
#include "native_game_process_context.h"
#include "native_gameplay_sound_view.h"
#include "native_sound_spatial.h"
int ssx3_native_sound_speech_default_range(struct ssx3_native_sound_context *,uint8_t,float *);
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#define SPEECH_UNSUPPORTED() (fprintf(stderr,"PLAYER_SPEECH_REFUSAL owner=sound line=%d\n",__LINE__), ENOTSUP)

static int speech_source_admit(struct ssx3_sound_speech *owner)
{
 if(!owner)return EINVAL;
 struct ssx3_native_sound_context *sound=owner->inherited?owner->inherited->owner:NULL;
 if(sound&&(!sound->process||!sound->process->callbacks||!ssx3_process_callbacks_is_actor(sound->process->callbacks)))return EPERM;
 return 0;
}
static int enter_speech(struct ssx3_sound_speech *owner)
{int error=speech_source_admit(owner);if(error)return error;return owner->clock&&owner->clock->actor?ssx3_native_audio_actor_lock(owner->clock->actor):0;}
static int leave_speech(struct ssx3_sound_speech *owner,int error)
{int unlock=owner->clock&&owner->clock->actor?ssx3_native_audio_actor_unlock(owner->clock->actor):0;return error?error:unlock;}
struct ssx3_sound_speech_voice {
 struct ssx3_speech_config config;struct ssx3_sound_streams *streams;size_t stream_index;
 int32_t gain_index,prebuffer_ms,frame_depth;unsigned frame_active,operations,references,retired,retiring;uint8_t needs_prefetch;
 struct ssx3_native_speech_entity *entity;uint8_t player_class;int32_t local_index,subject_category,subject_parameter;
  struct {unsigned stage,had_tracks,was_playing;int error,frame_error;int32_t offset,track,remaining,gain_index,channel;float range;
  struct ssx3_native_speech_entity *entity;uint8_t player_class;int32_t local_index;
  char path[256];} launch;
};

/* Clock entries borrow a real voice until their actual callback or owner
 * cancellation. This preserves live queued callbacks across local reload. */
static void voice_maybe_free(struct ssx3_sound_speech_voice *voice)
{if(voice&&voice->retired&&!voice->references&&!voice->operations)free(voice);}
static void voice_release(void *payload)
{struct ssx3_sound_speech_voice *voice=payload;if(voice&&voice->references){--voice->references;voice_maybe_free(voice);}}
static int voice_retain(struct ssx3_sound_speech_voice *voice)
{if(!voice||!voice->references)return EINVAL;if(voice->references==UINT_MAX)return EOVERFLOW;++voice->references;return 0;}
struct speech_timer_loan {struct ssx3_sound_speech_voice *voice;struct ssx3_sound_stream *stream;};
static void timer_loan_release(void *payload)
{struct speech_timer_loan *loan=payload;if(loan){ssx3_sound_stream_release_live(loan->stream);voice_release(loan->voice);free(loan);}}
static int schedule_voice(struct ssx3_sound_clock *clock,int32_t delay,ssx3_sound_clock_callback callback,
 void *target,struct ssx3_sound_speech_voice *voice,const int32_t payload[4],int32_t *index)
{
 int32_t saved_payload[4];memcpy(saved_payload,payload,sizeof saved_payload);*index=-1;
 if(!clock||!clock->tick_owner||!clock->tick_owner->actor)return EINVAL;
 int error=ssx3_native_audio_actor_lock(clock->tick_owner->actor);if(error)return error;
 struct speech_timer_loan *loan=calloc(1,sizeof *loan);if(!loan)error=ENOMEM;
 if(!error){error=voice_retain(voice);if(!error)loan->voice=voice;}
 if(!error)error=ssx3_sound_stream_retain_live_slot(voice->streams,voice->stream_index,&loan->stream);
 if(!error)error=ssx3_sound_clock_schedule_owned(clock,delay,callback,target,loan,timer_loan_release,saved_payload,index);
 if(*index<0)timer_loan_release(loan);
 int unlock=ssx3_native_audio_actor_unlock(clock->tick_owner->actor);return error?error:unlock;
}
/* The caller holds the actor and an actual voice operation pin. A failed
 * reacquire leaves that operation pinned and prevents speculative cleanup. */
static int speech_io_leave(struct ssx3_sound_speech *owner)
{int e=leave_speech(owner,0);if(e)owner->actor_lost=1;return e;}
static int speech_io_enter(struct ssx3_sound_speech *owner,int operation_error)
{int e=enter_speech(owner);if(e)owner->actor_lost=1;return operation_error?operation_error:e;}
static int voice_frame_close(struct ssx3_sound_speech *owner,struct ssx3_sound_speech_voice *voice)
{
 if(!voice->frame_active)return 0;if(!owner->inherited)return EINVAL;
 struct ssx3_sound_context *context=&owner->inherited->context;
 if(context->depth!=voice->frame_depth)return EBUSY;
 int error=ssx3_sound_context_pop(context);if(!error)voice->frame_active=0;return error;
}
static int foreign_clock_loan(const struct ssx3_sound_clock *clock,const struct ssx3_sound_speech_voice *voice)
{
 if(!clock)return 0;
 for(unsigned i=0;i<48;i++)if(clock->entries[i].active&&clock->entries[i].payload_owner==voice&&
    clock->entries[i].payload_release!=timer_loan_release)return 1;
 return 0;
}
/* The real speech operation holds the device actor across this admission. */
static int voice_busy(struct ssx3_sound_speech *owner,struct ssx3_sound_speech_voice *voice)
{return voice->operations||foreign_clock_loan(owner->clock,voice)?EBUSY:0;}
static double speech_volume_product(int32_t base,float factor)
{return ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(ssx3_native_original_i32_f32(base)),factor);}
/* FF660 repeats its FILD/store/product at the actual comparison and final
 * conversion points. Preserve the live frame's int and event byte writes. */
static void apply_frame_volume(struct ssx3_sound_context *context,float factor)
{
 int32_t i=context->depth,base=context->base_volume[i];float output;
 enum ssx3_numeric_order order=ssx3_native_pc24_compare_registers(speech_volume_product(base,factor),127.0);
 if(order==SSX3_NUM_LESS){
  float product=ssx3_native_pc24_store_extended(speech_volume_product(base,factor));
  enum ssx3_numeric_order zero=ssx3_native_original_compare_f32(0.0f,product);
  if(zero==SSX3_NUM_GREATER)output=0.0f;
  else {order=ssx3_native_pc24_compare_registers(speech_volume_product(base,factor),127.0);
   output=order==SSX3_NUM_LESS?ssx3_native_pc24_store_extended(speech_volume_product(base,factor)):127.0f;}
 }else {order=ssx3_native_pc24_compare_registers(speech_volume_product(base,factor),127.0);
  output=order==SSX3_NUM_LESS?ssx3_native_pc24_store_extended(speech_volume_product(base,factor)):127.0f;}
 uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(output));
 int32_t value;memcpy(&value,&bits,sizeof value);context->base_volume[i]=value;
 context->current[i].layer.volume=(int8_t)(value<0?0:value>=127?127:value);
}

int ssx3_sound_speech_construct_char(struct ssx3_sound_speech *owner,struct ssx3_sound_context *context,struct ssx3_sound_streams *streams,struct ssx3_audio_stream_registry *registry,struct ssx3_native_file_channel *files,const int *priority,struct ssx3_speech_events *events,struct ssx3_speech_banks *banks,const uint32_t *selector,float *live_volume)
{
 if(!owner||!owner->voices||owner->voices[0]||owner->constructing_voice||!context||!streams||!streams->items||!registry||!files||!priority||!events||!banks||!selector||!live_volume)return EINVAL;
 int admission=speech_source_admit(owner);if(admission)return admission;
 if(owner->retire_active||owner->update_aborting)return EBUSY;
 struct ssx3_sound_speech_voice *voice=calloc(1,sizeof *voice);if(!voice)return ENOMEM;
 voice->streams=streams;voice->stream_index=0;voice->needs_prefetch=1;voice->references=1;owner->constructing_voice=voice;
 /* 11B8E0 opens a context frame, binds the live channel-four value and
  * invokes 11B5E0 before restoring that frame. */
 int error=ssx3_sound_context_push(context);if(error)return error;voice->frame_active=1;voice->frame_depth=context->depth;
 context->volume_control[context->depth]=live_volume;
 uint8_t volume_bits=(uint8_t)context->base_volume[context->depth];int8_t base_volume;memcpy(&base_volume,&volume_bits,sizeof base_volume);
 apply_frame_volume(context,*live_volume);
 error=ssx3_sound_streams_open_speech(streams,0,registry,&context->current[context->depth],base_volume,live_volume,0x20000u);
 int pop=ssx3_sound_context_pop(context);if(!pop)voice->frame_active=0;
 if(error||pop)return error?error:pop;
 error=ssx3_speech_config_load(&voice->config,files,priority,streams,0,events,banks,selector,0,1);
 if(error)return error;
 owner->voices[0]=voice;owner->constructing_voice=NULL;return 0;
}

int ssx3_sound_speech_construct(struct ssx3_sound_speech *owner,struct ssx3_sound_speech_publication *publication)
{
 if(!owner||!publication||owner->publication)return EINVAL;
 owner->publication=publication;owner->active_count=owner->mode=0;owner->selected=-1;owner->frontend_dj_gain=1.0f;
 owner->update_phase=0;owner->reset_owner=NULL;
 publication->current=owner;
 owner->voices=calloc(2,sizeof *owner->voices);if(!owner->voices)return ENOMEM;
 for(unsigned i=0;i<10;i++)owner->timers[i].active=0;
 memcpy(owner->speech_path,"audio/speech.big",17);
 memcpy(owner->english_path,"audio/english.big",18);
 memcpy(owner->french_path,"audio/french.big",17);
 memcpy(owner->german_path,"audio/german.big",17);
 memcpy(owner->spanish_path,"audio/spanish.big",18);
 return 0;
}
void ssx3_sound_speech_tick_timers(struct ssx3_sound_speech *owner)
{
 /* 1070F0 visits the ten active delay slots in order. */
 for(unsigned i=0;i<10;i++)if(owner->timers[i].active){
  uint32_t next=(uint32_t)owner->timers[i].remaining-1u;
  memcpy(&owner->timers[i].remaining,&next,sizeof next);
  if(owner->timers[i].remaining<=0){owner->timers[i].active=0;
   ssx3_speech_player_entity_release(owner->timers[i].entity);owner->timers[i].entity=NULL;}
 }
}
int ssx3_sound_speech_register_mapping_attempt(struct ssx3_sound_speech *owner,int32_t voice,int32_t event,
 struct ssx3_native_speech_entity *entity,int32_t category,int32_t parameter,
 struct ssx3_native_speech_completion *completion,uint8_t refresh,int *accepted)
{
 if(!owner||!owner->publication||!accepted)return EINVAL;*accepted=0;
 if(owner->retire_active||owner->update_aborting)return EBUSY;
 int free_slot=-1;
 /* 107050 remembers the first vacancy while continuing to search for an
  * existing voice/event pair. A refresh changes only that pair's timeout. */
 for(unsigned i=0;i<10;i++){
  struct ssx3_sound_speech_mapping *mapping=&owner->timers[i];
  if(!mapping->active){if(free_slot<0)free_slot=(int)i;continue;}
  if(mapping->voice!=voice||mapping->event!=event)continue;
  if(!refresh)return 0;mapping->remaining=180;*accepted=1;return 0;
 }
 if(free_slot<0)return 0;
 if(entity){int error=ssx3_speech_player_entity_retain(entity);if(error)return error;}
 struct ssx3_sound_speech_mapping *mapping=&owner->timers[free_slot];
 mapping->event=event;mapping->entity=entity;mapping->category=category;
 mapping->voice=voice;mapping->active=1;mapping->remaining=180;
 mapping->parameter=parameter;mapping->completion=completion;*accepted=1;return 0;
}
int ssx3_sound_speech_register_mapping(struct ssx3_sound_speech *owner,int32_t voice,int32_t event,
 struct ssx3_native_speech_entity *entity,int32_t category,int32_t parameter,struct ssx3_native_speech_completion *completion,uint8_t refresh)
{
 int accepted=0;return !ssx3_sound_speech_register_mapping_attempt(owner,voice,event,entity,category,parameter,completion,refresh,&accepted)&&accepted;
}
int ssx3_sound_speech_clear_mapping(struct ssx3_sound_speech *owner,int32_t index,int32_t event,int *completed)
{
 if(!owner||!completed)return EINVAL;*completed=0;
 int error=enter_speech(owner);if(error)return error;
 for(unsigned i=0;i<10;i++){
  const struct ssx3_sound_speech_mapping *m=&owner->timers[i];
  if(!m->active||m->voice!=index||m->event!=event)continue;
  if(m->completion)return leave_speech(owner,ENOTSUP);
  if(index<0||index>=2||!owner->voices||!owner->voices[index])return leave_speech(owner,ENODATA);
  struct ssx3_sound_speech_voice *voice=owner->voices[index];
  if(voice->operations||voice->launch.stage||voice->frame_active)return leave_speech(owner,EBUSY);
 }
 for(unsigned i=0;i<10;i++){
  struct ssx3_sound_speech_mapping *m=&owner->timers[i];if(!m->active||m->voice!=index||m->event!=event)continue;
  struct ssx3_sound_speech_voice *voice=owner->voices[index];
  owner->selected=-1;voice->subject_category=voice->subject_parameter=0;
  ssx3_speech_player_entity_release(voice->entity);voice->entity=NULL;
  m->active=0;ssx3_speech_player_entity_release(m->entity);m->entity=NULL;
 }
 *completed=1;return leave_speech(owner,0);
}
static int speech_timer_schedule(struct ssx3_sound_speech *owner,struct ssx3_sound_clock_entry *entry,
 int32_t delay,ssx3_sound_clock_callback callback,int *completed)
{
 struct speech_timer_loan *loan=entry->payload_owner;
 int32_t index;int error=schedule_voice(owner->clock,delay,callback,owner,loan->voice,entry->payload,&index);
 *completed=(!error||index>=0);return error;
}
/* 116250 classifies the actual bank basename; 116320 selects the live
 * 108BE0 gain owner and starts the DJ monitor for gameplay channel 2. */
static int speech_channel(struct ssx3_sound_speech *owner,const char *name,int32_t *channel)
{
 const char *base=strrchr(name,'\\');base=base?base+1:name;
 if(!strncmp(base,"DJ_",3)){
  const struct ssx3_native_game_process_context *p=ssx3_native_game_process_current();
  if(!p)return ENODEV;
  if(!p->gameplay&&!p->state_slots_initialized)return ENODATA;
  *channel=p->gameplay?2:11;
 }else if(!strncmp(base,"PA_",3))*channel=3;
 else if(!strncmp(base,"Arcade",6))*channel=10;
 else *channel=4;
 owner->classified_channel=*channel;return 0;
}
static float *speech_gain(struct ssx3_sound_speech *owner,int32_t channel,int32_t index)
{
 if(!owner||!owner->settings)return NULL;
 if(channel==11)return &owner->frontend_dj_gain;
 if(channel<0||channel>10)return NULL;
 if(channel==2){
  if(!owner->dj_monitor_seconds||!owner->dj_monitor_target)return NULL;
  ssx3_sound_settings_monitor(owner->settings,0,*owner->dj_monitor_seconds,*owner->dj_monitor_target);
 }
 if(channel==4){if(index<0)return NULL;if(index<10)return &owner->settings->effect_gains[index];}
 return &owner->settings->values[channel].effective;
}
static struct ssx3_sound_clock_callback_result speech_clock_started(void *target,struct ssx3_sound_clock_entry *entry)
{
 struct ssx3_sound_clock_callback_result out={0};struct ssx3_sound_speech *owner=target;
 if(!owner||!owner->clock||!entry||!entry->payload_owner){out.native_error=EINVAL;return out;}
 struct speech_timer_loan *loan=entry->payload_owner;struct ssx3_sound_speech_voice *voice=loan->voice;
 struct ssx3_audio_stream_query_result query;out.native_error=ssx3_sound_stream_query(loan->stream,&query);if(out.native_error)return out;
 int32_t current=-1;if(query.active_tracks)memcpy(&current,&query.first_track_handle,sizeof current);
 if(current!=entry->payload[0]){
  int completed=0;out.native_error=speech_timer_schedule(owner,entry,200,ssx3_sound_speech_clock_waiting,&completed);
  if(completed)out.game_result=1;return out;
 }
 int32_t category=entry->payload[1];
 if(category!=-1){
  /* Re-evaluate the real 116320 live gain at callback time. */
  float *gain=speech_gain(owner,category,voice->gain_index);
  if(!gain){out.native_error=ENOTSUP;return out;}
  out.native_error=ssx3_sound_stream_bind_volume(loan->stream,gain);if(out.native_error)return out;
 }
 struct ssx3_audio_stream_mutation_result result={0};
 out.native_error=ssx3_sound_stream_release_track(loan->stream,entry->payload[0],&result);
 if(!out.native_error||result.completed)out.game_result=1;return out;
}
static struct ssx3_sound_clock_callback_result speech_clock_waiting(void *target,struct ssx3_sound_clock_entry *entry)
{
 struct ssx3_sound_clock_callback_result out={0};struct ssx3_sound_speech *owner=target;
 if(!owner||!owner->clock||!entry||!entry->payload_owner){out.native_error=EINVAL;return out;}
 struct speech_timer_loan *loan=entry->payload_owner;struct ssx3_audio_stream_query_result query;
 out.native_error=ssx3_sound_stream_query(loan->stream,&query);if(out.native_error)return out;
 if(query.active_tracks>1){
  struct ssx3_audio_track_query_result track;out.native_error=ssx3_sound_stream_first_track_query(loan->stream,&track);if(out.native_error)return out;
  if(track.state==2){
   out.native_error=ssx3_sound_stream_first_track_query(loan->stream,&track);if(out.native_error)return out;
   if(track.state!=2)track.remaining_ms=0;
   float stored=ssx3_native_original_i32_f32(track.remaining_ms);
   uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(stored));int32_t delay;memcpy(&delay,&bits,sizeof delay);
   int completed=0;out.native_error=speech_timer_schedule(owner,entry,delay,ssx3_sound_speech_clock_started,&completed);
   if(completed)out.game_result=1;return out;
  }
  out.native_error=ssx3_sound_stream_query(loan->stream,&query);if(out.native_error)return out;
  int32_t current=-1;if(query.active_tracks)memcpy(&current,&query.first_track_handle,sizeof current);
  if(current!=entry->payload[0])return out;
 }
 return speech_clock_started(target,entry);
}
struct ssx3_sound_clock_callback_result ssx3_sound_speech_clock_started(void *target,struct ssx3_sound_clock_entry *entry)
{
 struct ssx3_sound_clock_callback_result out={.native_error=EINVAL};
 if(!entry||!entry->payload_owner)return out;
 struct ssx3_sound_speech_voice *voice=((struct speech_timer_loan *)entry->payload_owner)->voice;if(voice->operations==UINT_MAX){out.native_error=EOVERFLOW;return out;}
 ++voice->operations;out=speech_clock_started(target,entry);--voice->operations;voice_maybe_free(voice);return out;
}
struct ssx3_sound_clock_callback_result ssx3_sound_speech_clock_waiting(void *target,struct ssx3_sound_clock_entry *entry)
{
 struct ssx3_sound_clock_callback_result out={.native_error=EINVAL};
 if(!entry||!entry->payload_owner)return out;
 struct ssx3_sound_speech_voice *voice=((struct speech_timer_loan *)entry->payload_owner)->voice;if(voice->operations==UINT_MAX){out.native_error=EOVERFLOW;return out;}
 ++voice->operations;out=speech_clock_waiting(target,entry);--voice->operations;voice_maybe_free(voice);return out;
}
/*108270/10C950 with an optional real Player position owner. Completion
 * callbacks and other speech classes require their own concrete lifetimes. */
static void voice_launch_clear(struct ssx3_sound_speech_voice *voice)
{memset(&voice->launch,0,sizeof voice->launch);}
/* 108270 consumes the association only during this launch. 107E30 replaces
 * it from the matching mapping before a later launch reads it. A committed
 * dynamic monitor already owns its separate FEF30 position loan; a declined
 * launch created no monitor. Failed launches retain their operation loan. */
static void voice_launch_finished(struct ssx3_sound_speech_voice *voice)
{
 voice_launch_clear(voice);
 ssx3_speech_player_entity_release(voice->entity);voice->entity=NULL;
}
/* A native refusal is not a suspended Source stack frame. Unwind only the
 * frame owned by this launch before returning to the enclosing UI/Script
 * caller. Keep the accepted track, position loan and original error until
 * real Sound retirement; neither popping a frame nor an error means playback
 * completed. A failed frame pop remains owned for a subsequent close. */
static int voice_launch_failed(struct ssx3_sound_speech *owner,
 struct ssx3_sound_speech_voice *voice,int error)
{
 if(!voice->launch.error)voice->launch.error=error;
 voice->launch.frame_error=voice_frame_close(owner,voice);
 return voice->launch.error;
}
static int play_mapped_entity(struct ssx3_sound_speech *owner,struct ssx3_sound_speech_voice *voice,
 const struct ssx3_sound_speech_mapping *mapping,const struct ssx3_speech_play_request *request,const char *name,int32_t *game_result)
{
 if(!owner->clock||!owner->settings||!owner->inherited||!owner->services)return EINVAL;
 if(!voice->launch.stage){
  size_t length=strlen(name);if(length<4)return SPEECH_UNSUPPORTED();
  int error=speech_channel(owner,name,&voice->launch.channel);if(error)return error;
  if(voice->launch.channel==4&&mapping->category<0)return SPEECH_UNSUPPORTED();
  const char *prefix=owner->speech_path;
  if(!strcmp(name+length-4,"_eng"))prefix=owner->english_path;
  else if(!strcmp(name+length-4,"_frn"))prefix=owner->french_path;
  else if(!strcmp(name+length-4,"_grm"))prefix=owner->german_path;
  else if(!strcmp(name+length-4,"_spn"))prefix=owner->spanish_path;
  int n=snprintf(voice->launch.path,sizeof voice->launch.path,"data/%s%s.dat",prefix,name);
  if(n<0||(size_t)n>=sizeof voice->launch.path)return ENAMETOOLONG;
  voice->launch.entity=voice->entity;voice->launch.player_class=voice->player_class;
  voice->launch.local_index=voice->local_index;
  memcpy(&voice->launch.offset,&request->offset,sizeof voice->launch.offset);
  memcpy(&voice->launch.range,&mapping->parameter,sizeof voice->launch.range);
  voice->launch.gain_index=mapping->category;voice->gain_index=mapping->category;voice->launch.stage=1;
 }
 if(voice->launch.stage==1){
  struct ssx3_audio_track_query_result track;int error=ssx3_sound_streams_first_track_query(voice->streams,voice->stream_index,&track);if(error)return error;
  int32_t remaining=track.state==2?track.remaining_ms:0;float stored=ssx3_native_original_i32_f32(remaining);
  uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(stored));memcpy(&voice->launch.remaining,&bits,sizeof bits);voice->launch.stage=2;
 }
 if(voice->launch.stage==2){struct ssx3_audio_stream_query_result query;
  int error=ssx3_sound_streams_query(voice->streams,voice->stream_index,&query);if(error)return error;
  voice->launch.had_tracks=query.active_tracks!=0;voice->launch.stage=3;
 }
 if(voice->launch.stage==3){
  if(voice->launch.had_tracks){struct ssx3_audio_track_query_result track;
   int error=ssx3_sound_streams_first_track_query(voice->streams,voice->stream_index,&track);if(error)return error;voice->launch.was_playing=track.state==2;
  }else {float *gain=speech_gain(owner,voice->launch.channel,voice->launch.gain_index);if(!gain)return SPEECH_UNSUPPORTED();
   int error=ssx3_sound_streams_bind_volume(voice->streams,voice->stream_index,gain);if(error)return error;}
  voice->launch.stage=4;
 }
 if(voice->launch.stage==4){struct ssx3_audio_stream_queue_result result={.game_result=-1,.retained_handle=-1};
  int error=speech_io_leave(owner);if(error)return error;
  error=ssx3_sound_streams_queue_sample(voice->streams,voice->stream_index,voice->launch.path,voice->launch.offset,voice->launch.had_tracks?-1:voice->prebuffer_ms,&result);
  if(result.committed){voice->launch.track=result.retained_handle;voice->launch.stage=result.retained_handle<0?11:5;}
  else if(!error)*game_result=result.game_result;
  int declined=!result.committed&&!error;
  error=speech_io_enter(owner,error);if(error)return error;
  if(declined){voice_launch_finished(voice);return 0;}
 }
 if(voice->launch.stage==11){*game_result=voice->launch.track;voice_launch_finished(voice);return 0;}
 struct ssx3_sound_context *context=&owner->inherited->context;
 if(voice->launch.stage==5){
  uint8_t player_class=voice->launch.entity?voice->launch.entity->player->view_icon_class:0;
  float range=voice->launch.range;enum ssx3_numeric_order order=ssx3_native_original_compare_f32(range,0.0f);
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL){
   int error=ssx3_native_sound_speech_default_range(owner->inherited->owner,player_class,&range);if(error)return error;
  }
  int32_t viewport=0;
  if(voice->launch.entity){
   struct ssx3_native_game_process_context *p=ssx3_native_game_process_current();if(!p)return ENODEV;
   const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
   if(p->gameplay){int error=ssx3_native_gameplay_sound_view(p->gameplay,&views,&state);if(error)return error;}
   int error=ssx3_sound_position_viewport(p->gameplay,views,voice->launch.entity->position.vector,&viewport);if(error)return error;
  }
  int error=ssx3_sound_context_push(context);if(error)return error;voice->frame_active=1;voice->frame_depth=context->depth;
  int32_t bits;memcpy(&bits,&range,sizeof bits);context->radius[context->depth]=bits;context->vanish[context->depth]=bits;
  context->subject[context->depth]=(struct ssx3_sound_subject){.kind=SSX3_SOUND_SUBJECT_CATEGORY,.value.category=voice->launch.gain_index};
  context->attachment[context->depth]=voice->launch.entity?&voice->launch.entity->position:NULL;
  context->viewport[context->depth]=viewport;voice->launch.player_class=player_class;
  voice->launch.local_index=voice->launch.entity?voice->launch.entity->player->local_human_index:-1;
  voice->launch.stage=6;
 }
 if(voice->launch.stage==6){int present=0,error=0;
  error=speech_io_leave(owner);if(error)return error;
  if(!ssx3_game_services_kind0_present(owner->services,&present,&error)&&!error)error=EIO;
  if(!error){
   struct ssx3_native_game_process_context *p=ssx3_native_game_process_current();
   if(!p)error=ENODEV;
   else if(present&&p->game_mode.selection.session==2&&voice->launch.player_class){
    const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
    if(p->gameplay)error=ssx3_native_gameplay_sound_view(p->gameplay,&views,&state);
    if(!error&&(!state||*state==0||*state>=10)){context->two_player_pan[context->depth]=1;context->two_player_side[context->depth]=voice->launch.local_index;}
   }
   if(!error)voice->launch.stage=7;
  }
  error=speech_io_enter(owner,error);if(error)return error;
 }
 if(voice->launch.stage==7){struct ssx3_sound_bank_monitor *monitor=NULL;
  int error=ssx3_sound_monitor_open_stream(owner->inherited,voice->streams,voice->stream_index,voice->launch.track,voice->launch.path,voice->launch.offset,&monitor);if(error)return error;
  (void)monitor;voice->launch.stage=8;
 }
 if(voice->launch.stage==8){int error=ssx3_sound_context_pop(context);if(error)return error;voice->frame_active=0;voice->launch.stage=9;}
 if(voice->launch.stage==9&&voice->launch.had_tracks){
  int32_t payload[4]={voice->launch.track,voice->launch.channel,0,0},index=-1;
  ssx3_sound_clock_callback callback=voice->launch.was_playing?ssx3_sound_speech_clock_started:ssx3_sound_speech_clock_waiting;
  int error=schedule_voice(owner->clock,voice->launch.was_playing?voice->launch.remaining:200,callback,owner,voice,payload,&index);
  if(!error||index>=0)voice->launch.stage=10;if(error)return error;
 }
 *game_result=voice->launch.track;voice_launch_finished(voice);return 0;
}
static int play_initial_locked(struct ssx3_sound_speech *owner,const struct ssx3_speech_play_request *request,int32_t *game_result)
{
 if(!owner||!owner->voices||!request||!game_result)return EINVAL;
 *game_result=-1;if(!owner->play_in_progress){owner->play_in_progress=1;owner->play_cursor=0;}
 while(owner->play_cursor<2){unsigned i=owner->play_cursor;if(owner->voices[i]){
   struct ssx3_sound_speech_voice *voice=owner->voices[i];if(voice->retiring)return EBUSY;const char *name=NULL;
   if(voice->launch.error)return voice_launch_failed(owner,voice,voice->launch.error);
  const struct ssx3_sound_speech_mapping *mapping=NULL;int error=0;
  if(!voice->launch.stage){
   error=ssx3_speech_config_find_bank(&voice->config,request->bank_slot,&name);if(error)return error;if(!name){++owner->play_cursor;continue;}
   for(unsigned j=0;j<10;j++)if(owner->timers[j].active&&owner->timers[j].voice==(int32_t)i&&owner->timers[j].event==(int32_t)(request->event_id&0xffffu)){mapping=&owner->timers[j];break;}
   if(!mapping){++owner->play_cursor;continue;}
   if(mapping->completion)return SPEECH_UNSUPPORTED();
   if(mapping->entity){error=ssx3_speech_player_entity_retain_existing(mapping->entity);if(error)return error;}
   ssx3_speech_player_entity_release(voice->entity);voice->entity=mapping->entity;
   voice->player_class=voice->entity?voice->entity->player->view_icon_class:0;
   voice->local_index=voice->entity?voice->entity->player->local_human_index:-1;
   voice->subject_category=mapping->category;voice->subject_parameter=mapping->parameter;
   owner->selected=-1;
  }
  if(voice->operations==UINT_MAX)return EOVERFLOW;
  ++voice->operations;
  error=play_mapped_entity(owner,voice,mapping,request,name,game_result);if(owner->actor_lost)return error;--voice->operations;
   if(error){fprintf(stderr,"PLAYER_SPEECH_LAUNCH event=%08x bank=%d voice=%u stage=%u path=%s frame=%u error=%d\n",request->event_id,request->bank_slot,i,voice->launch.stage,voice->launch.path,voice->frame_active,error);return voice_launch_failed(owner,voice,error);}if(*game_result>=0){owner->play_in_progress=owner->play_cursor=0;return 0;}
 }++owner->play_cursor;}
 owner->play_in_progress=owner->play_cursor=0;return 0;
}
static int voice_ready(struct ssx3_sound_speech_voice *voice,int *ready)
{
 *ready=0;if(!voice)return 0;if(voice->retiring)return EBUSY;
 struct ssx3_audio_stream_query_result query;
 int error=ssx3_sound_streams_query(voice->streams,voice->stream_index,&query);if(error)return error;
 *ready=query.active_tracks==0;
 if(query.active_tracks==1){
  struct ssx3_audio_track_query_result track;
  error=ssx3_sound_streams_first_track_query(voice->streams,voice->stream_index,&track);if(error)return error;
  if(track.state==2){
   error=ssx3_sound_streams_first_track_query(voice->streams,voice->stream_index,&track);if(error)return error;
   if(track.state!=2)track.remaining_ms=0;
   float stored=ssx3_native_original_i32_f32(track.remaining_ms);
   uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(stored));
   int32_t remaining;memcpy(&remaining,&bits,sizeof remaining);*ready=remaining<500;
  }
 }
 return 0;
}
int ssx3_sound_speech_voice_ready(struct ssx3_sound_speech *owner,unsigned index,int *ready)
{
 if(!owner||!ready||index>=2)return EINVAL;*ready=0;
 int error=enter_speech(owner);if(error)return error;
 error=voice_ready(owner->voices?owner->voices[index]:NULL,ready);
 return leave_speech(owner,error);
}
static int character_monitor(struct ssx3_sound_speech *o,int32_t character,int *matching,int *absent)
{
 *matching=0;*absent=1;
 struct ssx3_sound_speech_voice *v=o->voices?o->voices[0]:NULL;if(!v)return 0;
 struct ssx3_audio_stream_query_result query={0};
 int e=ssx3_sound_streams_query(v->streams,v->stream_index,&query);if(e)return e;
 int32_t handle=-1;if(query.active_tracks)memcpy(&handle,&query.first_track_handle,4);
 if(handle<0)return 0;*absent=0;
 struct ssx3_sound_bank_monitor *m=NULL;e=ssx3_sound_inherited_find_monitor(o->inherited,3,handle,&m);if(e)return e;
 *matching=m&&m->subject.kind==SSX3_SOUND_SUBJECT_CATEGORY&&m->subject.value.category==character;return 0;
}
int ssx3_sound_speech_first_category_gain(struct ssx3_sound_speech *o,int32_t category,struct ssx3_native_music_voice_gain_snapshot *gain)
{
 if(!o||!gain||!o->inherited)return EINVAL;int e=enter_speech(o);if(e)return e;
 int matching=0,absent=0;e=character_monitor(o,category,&matching,&absent);
 if(!e&&!matching)e=ENODATA;
 if(!e){struct ssx3_sound_speech_voice *v=o->voices[0];e=ssx3_sound_streams_live_gain(v->streams,v->stream_index,gain);}
 return leave_speech(o,e);
}
int ssx3_sound_speech_character_active(struct ssx3_sound_speech *o,int32_t character,int *active)
{
 if(!o||!active||!o->inherited)return EINVAL;
 int e=enter_speech(o);if(e)return e;int absent;
 e=character_monitor(o,character,active,&absent);return leave_speech(o,e);
}
int ssx3_sound_speech_interrupt_character(struct ssx3_sound_speech *o,int32_t character,int *cleared)
{
 if(!o||!cleared||!o->inherited)return EINVAL;*cleared=0;
 int e=enter_speech(o);if(e)return e;int matching,absent;
 e=character_monitor(o,character,&matching,&absent);
 if(!e&&matching){struct ssx3_sound_speech_voice *v=o->voices[0];
  if(v->operations||v->launch.stage||v->frame_active)e=EBUSY;
  else e=ssx3_sound_stream_reset(v->streams->items[v->stream_index],cleared);
 }else if(!e&&absent)*cleared=1;
 return leave_speech(o,e);
}
static int update_initial_locked(struct ssx3_sound_speech *owner,struct ssx3_speech_schedule *schedule,struct ssx3_speech_banks *banks,const uint32_t *selection_flag)
{
 if(!owner||!owner->voices||!schedule||!banks||!selection_flag)return EINVAL;
 if(!owner->update_in_progress){owner->update_in_progress=1;owner->update_cursor=owner->update_phase=0;}
 while(owner->update_cursor<2){
  unsigned i=owner->update_cursor;struct ssx3_sound_speech_voice *voice=owner->voices[i];
  if(!voice){++owner->update_cursor;owner->update_phase=0;continue;}
  int error=0;
  if(!owner->update_phase){
   int ready=0;error=voice_ready(voice,&ready);if(error){fprintf(stderr,"PLAYER_SPEECH_UPDATE stage=ready voice=%u prefetch=%u error=%d\n",i,voice->needs_prefetch,error);return error;}
   if(!ready){voice->needs_prefetch=1;++owner->update_cursor;continue;}
   owner->update_phase=voice->needs_prefetch?1:3;
  }
  if(owner->update_phase==1){
   if(owner->sound_owner){
    error=speech_io_leave(owner);if(error)return error;
    error=ssx3_sound_finish_dispatch_pending(owner->sound_owner);
    error=speech_io_enter(owner,error);if(error)return error;
   }
   else for(unsigned action=0;action<13;action++)if(owner->pending_actions[action])return SPEECH_UNSUPPORTED();
   owner->update_phase=2;
  }
  if(owner->update_phase==2){
   int selected=0;if(voice->operations==UINT_MAX)return EOVERFLOW;++voice->operations;
   error=speech_io_leave(owner);if(error)return error;
   error=ssx3_speech_prefetch_initial(schedule,banks,i,&selected);
   if(!error&&selected)voice->needs_prefetch=0;
   error=speech_io_enter(owner,error);if(owner->actor_lost)return error;--voice->operations;if(error){fprintf(stderr,"PLAYER_SPEECH_UPDATE stage=prefetch voice=%u error=%d\n",i,error);return error;}
   owner->update_phase=4;
  }
  if(owner->update_phase==3){
   int32_t count;if(voice->operations==UINT_MAX)return EOVERFLOW;++voice->operations;
   error=speech_io_leave(owner);if(error)return error;
   error=ssx3_speech_process_initial(schedule,banks,owner,i,selection_flag,&count);
   if(!error)voice->needs_prefetch=1;
   error=speech_io_enter(owner,error);if(owner->actor_lost)return error;--voice->operations;if(error){fprintf(stderr,"PLAYER_SPEECH_UPDATE stage=process voice=%u error=%d\n",i,error);return error;}
   owner->update_phase=4;
  }
  if(owner->update_phase!=4)return EINVAL;
  ++owner->update_cursor;owner->update_phase=0;
 }
 ssx3_sound_speech_tick_timers(owner);owner->update_in_progress=0;owner->update_cursor=owner->update_phase=0;return 0;
}

static int speech_cancel_leave(struct ssx3_sound_speech *,int,struct ssx3_sound_cancel_outcome *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_speech_abort_entity_continue(struct ssx3_sound_speech *o,struct ssx3_native_speech_entity *entity,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o||!entity)return EINVAL;
 int e=enter_speech(o);if(e)return e;
 struct ssx3_speech_schedule *schedule=o->sound_owner&&o->sound_owner->process?&o->sound_owner->process->speech_schedule:NULL;
 if(o->actor_lost||o->retire_active||o->update_aborting||o->update_executing||o->play_executing||o->retirement_in_progress||o->update_in_progress||o->play_in_progress||
    (schedule&&(schedule->busy||schedule->reading||schedule->dispatch.building||schedule->dispatch.held_bank||schedule->dispatch.selection_taken))){
  static const struct ssx3_sound_speech *reported;
  if(reported!=o){reported=o;fprintf(stderr,"FATAL_SPEECH_ABORT_PENDING actor_lost=%u update=%u/%u/%u play=%u/%u/%u retiring=%u schedule=%u/%u dispatch=%d/%u/%u/%u\n",
   o->actor_lost,o->update_in_progress,o->update_executing,o->update_cursor,o->play_in_progress,o->play_executing,o->play_cursor,o->retirement_in_progress,
   schedule?schedule->busy:0,schedule?schedule->reading:0,schedule?schedule->dispatch.group:-1,schedule?schedule->dispatch.building:0,
   schedule&&schedule->dispatch.held_bank!=NULL,schedule?schedule->dispatch.selection_taken:0);}
  return speech_cancel_leave(o,EBUSY,out,out);
 }
 for(unsigned i=0;i<10;i++)if(o->timers[i].active&&o->timers[i].entity==entity&&o->timers[i].completion)return speech_cancel_leave(o,ENOTSUP,out,out);
 if(o->voices)for(unsigned i=0;i<2;i++){
  struct ssx3_sound_speech_voice *v=o->voices[i];
  if(v&&(v->entity==entity||v->launch.entity==entity)&&(v->operations||v->launch.stage||v->frame_active))return speech_cancel_leave(o,EBUSY,out,out);
 }
 for(unsigned i=0;i<10;i++)if(o->timers[i].active&&o->timers[i].entity==entity){
  o->timers[i].active=0;o->timers[i].entity=NULL;ssx3_speech_player_entity_release(entity);
 }
 if(o->voices)for(unsigned i=0;i<2;i++){
  struct ssx3_sound_speech_voice *v=o->voices[i];
  if(v&&v->entity==entity){v->entity=NULL;ssx3_speech_player_entity_release(entity);}
 }
 out->completed=1;return speech_cancel_leave(o,0,out,out);
}
int ssx3_sound_speech_abort_entity(struct ssx3_sound_speech *o,struct ssx3_native_speech_entity *entity)
{struct ssx3_sound_cancel_outcome out={0};return ssx3_sound_speech_abort_entity_continue(o,entity,&out);}
static int can_stop_source_locked(const struct ssx3_sound_speech *owner)
{
 if(!owner)return EINVAL;
 if(owner->reset_owner&&owner->reset_owner!=&owner->reset_zero)return EBUSY;
 if(owner->constructing_voice&&owner->constructing_voice->operations)return EBUSY;
 if(owner->voices)for(unsigned i=0;i<2;i++)if(owner->voices[i]&&owner->voices[i]->operations)return EBUSY;
 return 0;
}
static int close_locked(struct ssx3_sound_speech *owner)
{
 if(!owner||!owner->publication)return EINVAL;
 /* The enclosing destructor first retires speech voices; 106F00 then frees
  * this array and clears the process publication. */
 if(owner->reset_owner||owner->constructing_voice||(owner->voices&&(owner->voices[0]||owner->voices[1])))return EBUSY;
 for(unsigned i=0;i<10;i++)if(owner->timers[i].active){owner->timers[i].active=0;
  ssx3_speech_player_entity_release(owner->timers[i].entity);owner->timers[i].entity=NULL;}
 free(owner->voices);owner->voices=NULL;
 owner->publication->current=NULL;owner->publication=NULL;return 0;
}

/* Source serializes the operation itself; the audio actor protects admission,
 * timer loans and the final ownership transfer, but not blocking file I/O. */
static int speech_cancel_leave(struct ssx3_sound_speech *owner,int error,
 struct ssx3_sound_cancel_outcome *state,struct ssx3_sound_cancel_outcome *out)
{
 int unlock=owner->clock&&owner->clock->actor?ssx3_native_audio_actor_unlock(owner->clock->actor):0;
 if(unlock&&!state->cleanup_error)state->cleanup_error=unlock;
 *out=*state;return out->completed?out->cleanup_error:error?error:unlock?unlock:EBUSY;
}
static void speech_cancel_child(struct ssx3_sound_cancel_outcome *parent,
 const struct ssx3_sound_cancel_outcome *child)
{
 if(child->operation_error&&!parent->operation_error)parent->operation_error=child->operation_error;
 if(child->cleanup_error&&!parent->cleanup_error)parent->cleanup_error=child->cleanup_error;
}
static int retire_voices_continue(struct ssx3_sound_speech *owner,int release,int *timer_wait,
 struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(timer_wait)*timer_wait=0;
 if(!owner)return EINVAL;
 if(owner->retire_active&&owner->retire_release==(unsigned)release)*out=owner->retire_out;
 int error=enter_speech(owner);if(error)return error;
 if((owner->reset_owner&&owner->reset_owner!=&owner->reset_zero&&
     (!owner->sound_owner||owner->reset_owner!=&owner->sound_owner->finish_dispatch.cue.reset))||
    owner->retirement_in_progress||owner->update_executing||owner->play_executing||owner->actor_lost)
  return speech_cancel_leave(owner,EBUSY,owner->retire_active&&owner->retire_release==(unsigned)release?&owner->retire_out:out,out);
 if(owner->retire_active&&owner->retire_release!=(unsigned)release)return speech_cancel_leave(owner,EBUSY,out,out);
 if(!owner->retire_active){
  owner->retire_active=1;owner->retire_release=(unsigned)release;owner->retire_cursor=0;
  owner->retire_out=(struct ssx3_sound_cancel_outcome){0};
  for(unsigned i=0;i<3;i++){
   struct ssx3_sound_speech_voice *v=i<2?(owner->voices?owner->voices[i]:NULL):owner->constructing_voice;
   if(v&&v->launch.error&&!owner->retire_out.operation_error)owner->retire_out.operation_error=v->launch.error;
  }
 }
 if(owner->sound_owner&&(owner->sound_owner->finish_dispatch.active||owner->sound_owner->finish_dispatch.error||owner->sound_owner->finish_dispatch.cancel_stage)){
  struct ssx3_sound_cancel_outcome child={0};error=ssx3_sound_finish_dispatch_cancel_continue(owner->sound_owner,&child);
  speech_cancel_child(&owner->retire_out,&child);if(!child.completed)goto pending;
 }
 owner->retirement_in_progress=1;
 if(owner->reset_zero.stream||owner->reset_zero.error||owner->reset_zero.cleanup_error){
  struct ssx3_sound_cancel_outcome child={0};
  error=ssx3_sound_speech_reset_voice_zero_owned_continue(owner,&owner->reset_zero,1,&child);
  speech_cancel_child(&owner->retire_out,&child);if(!child.completed)goto pending;
 }
 for(unsigned i=0;i<3;i++){
  struct ssx3_sound_speech_voice *v=i<2?(owner->voices?owner->voices[i]:NULL):owner->constructing_voice;
  if(v)v->retiring=1;
 }
 while(owner->retire_cursor<3){
  unsigned i=owner->retire_cursor;
  struct ssx3_sound_speech_voice **slot=i<2?(owner->voices?&owner->voices[i]:NULL):&owner->constructing_voice;
  struct ssx3_sound_speech_voice *voice=slot?*slot:NULL;
  if(!voice){++owner->retire_cursor;continue;}
  error=voice_busy(owner,voice);if(error)goto pending;
  if(release){if(voice->frame_active){error=EBUSY;goto pending;}}
  else {
   error=voice_frame_close(owner,voice);if(error)goto pending;
   int waiting=0;error=ssx3_sound_streams_begin_close_locked(voice->streams,voice->stream_index,&waiting);
   if(error){if(timer_wait&&waiting)*timer_wait=1;goto pending;}
  }
  if(voice->operations==UINT_MAX){error=EOVERFLOW;goto pending;}
  ++voice->operations;
  error=leave_speech(owner,0);
  if(error){owner->actor_lost=1;if(!owner->retire_out.cleanup_error)owner->retire_out.cleanup_error=error;*out=owner->retire_out;return error;}
  struct ssx3_sound_cancel_outcome child={0};
  if(release)error=ssx3_speech_config_close_continue(&voice->config,&child);
  else {
   error=ssx3_speech_config_retire_banks(&voice->config);
   if(!error){struct ssx3_native_strm_retirement stream={0};
    error=ssx3_sound_streams_close_one_continue(voice->streams,voice->stream_index,&stream);
    child.completed=stream.completed;child.operation_error=stream.operation_error;child.cleanup_error=stream.cleanup_error;}
  }
  speech_cancel_child(&owner->retire_out,&child);
  int lock_error=enter_speech(owner);
  if(lock_error){owner->actor_lost=1;if(!owner->retire_out.cleanup_error)owner->retire_out.cleanup_error=lock_error;*out=owner->retire_out;return error?error:lock_error;}
  --voice->operations;
  if(!child.completed)goto pending;
  if(release){voice_launch_clear(voice);ssx3_speech_player_entity_release(voice->entity);voice->entity=NULL;
   *slot=NULL;voice->retired=1;voice_release(voice);}
  ++owner->retire_cursor;
 }
 if(release){owner->play_in_progress=owner->play_cursor=owner->update_in_progress=owner->update_cursor=owner->update_phase=0;}
 owner->retirement_in_progress=0;owner->retire_active=owner->retire_release=owner->retire_cursor=0;
 owner->retire_out.completed=1;
 error=speech_cancel_leave(owner,0,&owner->retire_out,out);
 owner->retire_out=(struct ssx3_sound_cancel_outcome){0};return error;
pending:
 owner->retirement_in_progress=0;
 return speech_cancel_leave(owner,error,&owner->retire_out,out);
}
int ssx3_sound_speech_retire_voices_continue(struct ssx3_sound_speech *owner,int *timer_wait,struct ssx3_sound_cancel_outcome *out)
{return retire_voices_continue(owner,0,timer_wait,out);}
int ssx3_sound_speech_release_voices_continue(struct ssx3_sound_speech *owner,struct ssx3_sound_cancel_outcome *out)
{return retire_voices_continue(owner,1,NULL,out);}
int ssx3_sound_speech_retire_voices_attempt(struct ssx3_sound_speech *owner,int *timer_wait)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_speech_retire_voices_continue(owner,timer_wait,&out);return out.completed&&out.operation_error?out.operation_error:e;}
int ssx3_sound_speech_retire_voices(struct ssx3_sound_speech *owner)
{return ssx3_sound_speech_retire_voices_attempt(owner,NULL);}
int ssx3_sound_speech_release_voices(struct ssx3_sound_speech *owner)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_speech_release_voices_continue(owner,&out);return out.completed&&out.operation_error?out.operation_error:e;}

static int play_admitted(struct ssx3_sound_speech *owner,const struct ssx3_speech_play_request *request,int32_t *game_result,int from_update)
{
 int error=enter_speech(owner);if(error)return error;
 if(!from_update&&owner->sound_owner){struct ssx3_sound_gameplay_events *g=&owner->sound_owner->gameplay_events;
  if(g->callback3_phase>=7&&g->callback_error)return leave_speech(owner,g->callback_error);
  if(g->callback3_group_reserved)return leave_speech(owner,EBUSY);}
 if(owner->actor_lost||owner->retire_active||owner->update_aborting||owner->play_executing||owner->retirement_in_progress||
    (owner->update_executing&&!from_update))return leave_speech(owner,EBUSY);
 owner->play_executing=1;error=play_initial_locked(owner,request,game_result);
 if(owner->actor_lost)return error?error:EIO;
 owner->play_executing=0;return leave_speech(owner,error);
}
int ssx3_sound_speech_play_initial(struct ssx3_sound_speech *owner,const struct ssx3_speech_play_request *request,int32_t *game_result)
{return play_admitted(owner,request,game_result,0);}
int ssx3_sound_speech_play_from_update(struct ssx3_sound_speech *owner,const struct ssx3_speech_play_request *request,int32_t *game_result)
{return play_admitted(owner,request,game_result,1);}
int ssx3_sound_speech_update_initial(struct ssx3_sound_speech *owner,struct ssx3_speech_schedule *schedule,struct ssx3_speech_banks *banks,const uint32_t *selection_flag)
{
 int error=enter_speech(owner);if(error)return error;
 if(owner->sound_owner){struct ssx3_sound_gameplay_events *g=&owner->sound_owner->gameplay_events;
  if(g->callback3_phase>=7&&g->callback_error)return leave_speech(owner,g->callback_error);
  if(g->callback3_group_reserved)return leave_speech(owner,EBUSY);}
 if(owner->actor_lost||owner->retire_active||owner->update_aborting||owner->update_executing||owner->play_executing||owner->retirement_in_progress)return leave_speech(owner,EBUSY);
 owner->update_executing=1;error=update_initial_locked(owner,schedule,banks,selection_flag);
 if(error&&!owner->actor_lost){
  const struct ssx3_speech_dispatch *d=&schedule->dispatch;
  fprintf(stderr,"PLAYER_SPEECH_STATE update_cursor=%u play_cursor=%u dispatch_group=%d selected=%u requests=%u current=%u current_request=%u building=%u held=%d error=%d\n",owner->update_cursor,owner->play_cursor,d->group,d->selected_count,d->request_count,d->current,d->current_request,d->building,d->held_bank!=NULL,error);
  for(unsigned j=0;j<16;j++)if(schedule->pending[j].active)fprintf(stderr,"PLAYER_SPEECH_PENDING slot=%u event=%08x category=%u chained=%u next=%d parameters=%zu\n",j,schedule->pending[j].request.event_id,schedule->pending[j].category,schedule->pending[j].chained,schedule->pending[j].next,schedule->pending[j].request.parameter_count);
  for(unsigned j=0;j<d->request_count&&j<48;j++)fprintf(stderr,"PLAYER_SPEECH_REQUEST index=%u event=%08x bank=%d record=%u offset=%u length=%u\n",j,d->requests[j].event_id,d->requests[j].bank_slot,d->requests[j].record,d->requests[j].offset,d->requests[j].length);
 }
 if(owner->actor_lost)return error?error:EIO;
 owner->update_executing=0;return leave_speech(owner,error);
}

int ssx3_sound_speech_can_stop_source(const struct ssx3_sound_speech *owner)
{
 struct ssx3_sound_speech *gate=(struct ssx3_sound_speech *)owner;int error=enter_speech(gate);if(error)return error;
 return leave_speech(gate,can_stop_source_locked(owner));
}

int ssx3_sound_speech_close_continue(struct ssx3_sound_speech *owner,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!owner)return EINVAL;
 int error=enter_speech(owner);if(error)return error;
 if(owner->retire_active||owner->retirement_in_progress||owner->reset_zero.stream||owner->update_aborting)
  return speech_cancel_leave(owner,EBUSY,out,out);
 if(!owner->publication){out->completed=1;return speech_cancel_leave(owner,0,out,out);}
 error=close_locked(owner);if(!error)out->completed=1;
 int unlock=owner->clock&&owner->clock->actor?ssx3_native_audio_actor_unlock(owner->clock->actor):0;
 out->cleanup_error=unlock;return error?error:unlock;
}
int ssx3_sound_speech_close(struct ssx3_sound_speech *owner)
{struct ssx3_sound_cancel_outcome out={0};return ssx3_sound_speech_close_continue(owner,&out);}

int ssx3_sound_speech_reset_voice_zero_owned_continue(struct ssx3_sound_speech *o,
 struct ssx3_speech_reset_receipt *receipt,int aborting,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o||!receipt)return EINVAL;
 out->operation_error=receipt->error;out->cleanup_error=receipt->cleanup_error;
 int e=enter_speech(o);if(e)return e;
 if(aborting&&!receipt->stream){out->completed=1;goto done;}
 if(o->reset_owner&&o->reset_owner!=receipt){e=EBUSY;goto pending;}
 if(receipt->stream&&o->reset_owner!=receipt){e=EINVAL;goto pending;}
 if(!receipt->stream){
  struct ssx3_sound_speech_voice *v=o->voices?o->voices[0]:NULL;
  if(!v){out->completed=1;goto done;}
  if(o->retire_active||v->retiring||v->operations||v->launch.stage){e=EBUSY;goto pending;}
  if(!v->streams||v->stream_index>=v->streams->count||!v->streams->items[v->stream_index]){out->completed=1;goto done;}
  e=ssx3_sound_stream_retain_live_slot(v->streams,v->stream_index,&receipt->stream);if(e)goto pending;
  o->reset_owner=receipt;
 }
 struct ssx3_native_strm_retirement child={0};e=ssx3_sound_stream_reset_continue(receipt->stream,&child);
 if(child.operation_error&&!receipt->error)receipt->error=child.operation_error;
 if(child.cleanup_error&&!receipt->cleanup_error)receipt->cleanup_error=child.cleanup_error;
 if(child.completed){ssx3_sound_stream_release_live(receipt->stream);receipt->stream=NULL;out->completed=1;goto done;}
 out->pending=child.pending_io&&!receipt->error&&!receipt->cleanup_error;
 {int pending=0,check=ssx3_sound_stream_reset_is_pending(receipt->stream,&pending);
  if(check){if(!receipt->cleanup_error)receipt->cleanup_error=check;if(!e)e=check;}
  else if(!pending){ssx3_sound_stream_release_live(receipt->stream);receipt->stream=NULL;if(aborting)out->completed=1;}}
 if(out->completed)goto done;
pending:
 if(!receipt->stream&&o->reset_owner==receipt)o->reset_owner=NULL;
 {int unlock=o->clock&&o->clock->actor?ssx3_native_audio_actor_unlock(o->clock->actor):0;
  if(unlock&&!receipt->cleanup_error)receipt->cleanup_error=unlock;
  out->operation_error=receipt->error;out->cleanup_error=receipt->cleanup_error;if(out->operation_error||out->cleanup_error||!receipt->stream)out->pending=0;return e?e:unlock?unlock:EBUSY;}
done:
 if(o->reset_owner==receipt)o->reset_owner=NULL;
 out->operation_error=receipt->error;out->cleanup_error=receipt->cleanup_error;
 receipt->error=receipt->cleanup_error=0;
 {int unlock=o->clock&&o->clock->actor?ssx3_native_audio_actor_unlock(o->clock->actor):0;
  if(unlock&&!out->cleanup_error)out->cleanup_error=unlock;return out->cleanup_error;}
}
int ssx3_sound_speech_reset_voice_zero_continue(struct ssx3_sound_speech *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!o)return EINVAL;return ssx3_sound_speech_reset_voice_zero_owned_continue(o,&o->reset_zero,0,out);
}
int ssx3_sound_speech_reset_voice_zero(struct ssx3_sound_speech *o,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_sound_speech_reset_voice_zero_continue(o,&out);*completed=out.completed;
 return out.completed&&out.operation_error?out.operation_error:e;
}
int ssx3_sound_speech_reset_voice_zero_owned(struct ssx3_sound_speech *o,struct ssx3_speech_reset_receipt *receipt,int aborting,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_sound_speech_reset_voice_zero_owned_continue(o,receipt,aborting,&out);*completed=out.completed;
 return out.completed&&out.operation_error?out.operation_error:e;
}
/* 107210(0) -> 106D20 -> 19FAF0: immediate processing of the real
 * scheduler group, including authored selection and normal voice playback. */
static int process_group_zero(struct ssx3_sound_speech *o,struct ssx3_speech_schedule *schedule,
 struct ssx3_speech_banks *banks,const uint32_t *flag,int32_t *count,int pending,int scene18)
{
 if(!o||!schedule||!banks||!flag||!count)return EINVAL;*count=0;
 int e=enter_speech(o);if(e)return e;
 if(o->sound_owner){struct ssx3_sound_gameplay_events *g=&o->sound_owner->gameplay_events;
  if(g->callback3_phase>=7&&g->callback_error)return leave_speech(o,g->callback_error);
  if(scene18){if(g->callback3_phase!=7)return leave_speech(o,EBUSY);
   if(!g->callback3_group_reserved){if(o->update_in_progress||o->play_in_progress||schedule->dispatch.held_bank||schedule->dispatch.building)return leave_speech(o,EBUSY);g->callback3_group_reserved=1;}
  }else if(g->callback3_group_reserved)return leave_speech(o,EBUSY);
 }else if(scene18)return leave_speech(o,ENODATA);
 struct ssx3_sound_speech_voice *v=o->voices?o->voices[0]:NULL;
 if(!v)return leave_speech(o,ENODATA);
 if(o->actor_lost||o->retire_active||o->update_aborting||(o->update_executing&&!pending)||o->play_executing||o->retirement_in_progress||v->retiring)return leave_speech(o,EBUSY);
 if(pending&&(!o->sound_owner||!o->sound_owner->finish_dispatch.active))return leave_speech(o,EPERM);
 if(v->operations==UINT_MAX)return leave_speech(o,EOVERFLOW);
 ++v->operations;e=speech_io_leave(o);if(e)return e;
 e=ssx3_speech_process_initial(schedule,banks,o,0,flag,count);
 if(!e&&*count)v->needs_prefetch=1; /* Source +900 = 0 */
 e=speech_io_enter(o,e);if(o->actor_lost)return e?e:EIO;
 --v->operations;return leave_speech(o,e);
}

int ssx3_sound_speech_process_group_zero(struct ssx3_sound_speech *o,struct ssx3_speech_schedule *schedule,
 struct ssx3_speech_banks *banks,const uint32_t *flag,int32_t *count)
{return process_group_zero(o,schedule,banks,flag,count,0,0);}
int ssx3_sound_speech_process_scene18_group_zero(struct ssx3_sound_speech *o,struct ssx3_speech_schedule *schedule,
 struct ssx3_speech_banks *banks,const uint32_t *flag,int32_t *count)
{return process_group_zero(o,schedule,banks,flag,count,0,1);}
int ssx3_sound_speech_scene18_pending(struct ssx3_sound_speech *o,int *pending,int *diagnostic)
{
 if(!o||!pending||!diagnostic)return EINVAL;*pending=0;*diagnostic=0;int e=enter_speech(o);if(e)return e;
 if(o->actor_lost)*diagnostic=EIO;
 else if(o->voices)for(unsigned i=0;i<2;i++)if(o->voices[i]&&o->voices[i]->launch.error){*diagnostic=o->voices[i]->launch.error;break;}
 return leave_speech(o,0);
}
int ssx3_sound_speech_process_pending_group_zero(struct ssx3_sound_speech *o,struct ssx3_speech_schedule *schedule,
 struct ssx3_speech_banks *banks,const uint32_t *flag,int32_t *count)
{return process_group_zero(o,schedule,banks,flag,count,1,0);}
int ssx3_sound_speech_abort_dispatch_continue(struct ssx3_sound_speech *o,struct ssx3_speech_schedule *schedule,
 struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!o||!schedule)return EINVAL;
 int e=enter_speech(o);if(e)return e;
 if(o->actor_lost||o->update_executing||o->play_executing||o->retirement_in_progress)e=EBUSY;
 else {
  e=ssx3_speech_schedule_release_failed_borrow(schedule);
  if(!e&&o->voices)for(unsigned i=0;i<2;i++){
   struct ssx3_sound_speech_voice *v=o->voices[i];
   if(v&&(v->launch.stage||v->operations||v->frame_active)){e=EBUSY;break;}
  }
  if(!e&&o->play_in_progress)e=EBUSY;
  if(!e){memset(&schedule->dispatch,0,sizeof schedule->dispatch);schedule->dispatch.group=-1;out->completed=1;}
 }
 int unlock=o->clock&&o->clock->actor?ssx3_native_audio_actor_unlock(o->clock->actor):0;
 out->cleanup_error=unlock;return e?e:unlock;
}
int ssx3_sound_speech_abort_dispatch(struct ssx3_sound_speech *o,struct ssx3_speech_schedule *schedule)
{
 struct ssx3_sound_cancel_outcome out={0};return ssx3_sound_speech_abort_dispatch_continue(o,schedule,&out);
}
int ssx3_sound_speech_abort_update_continue(struct ssx3_sound_speech *o,struct ssx3_speech_schedule *schedule,
 struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o||!schedule)return EINVAL;
 if(o->update_aborting)*out=o->update_cancel;
 int e=enter_speech(o);if(e)return e;
 if(o->actor_lost||o->update_executing||o->play_executing||o->retirement_in_progress)return speech_cancel_leave(o,EBUSY,o->update_aborting?&o->update_cancel:out,out);
 if(!o->update_aborting){o->update_aborting=1;o->update_cancel=(struct ssx3_sound_cancel_outcome){0};}
 int unlock=o->clock&&o->clock->actor?ssx3_native_audio_actor_unlock(o->clock->actor):0;
 if(unlock){if(!o->update_cancel.cleanup_error)o->update_cancel.cleanup_error=unlock;*out=o->update_cancel;return unlock;}
 struct ssx3_sound_cancel_outcome child={0};
 if(o->sound_owner){
  e=ssx3_sound_finish_dispatch_cancel_continue(o->sound_owner,&child);
  speech_cancel_child(&o->update_cancel,&child);if(!child.completed){*out=o->update_cancel;return e?e:EBUSY;}
 }
 child=(struct ssx3_sound_cancel_outcome){0};e=ssx3_sound_speech_abort_dispatch_continue(o,schedule,&child);
 speech_cancel_child(&o->update_cancel,&child);
 if(!child.completed){*out=o->update_cancel;return e?e:EBUSY;}
 e=enter_speech(o);if(e){*out=o->update_cancel;return e;}
 if(o->actor_lost||o->update_executing||o->play_executing||o->retirement_in_progress)
  return speech_cancel_leave(o,EBUSY,&o->update_cancel,out);
 o->update_in_progress=0;o->update_cursor=o->update_phase=0;o->update_aborting=0;o->update_cancel.completed=1;
 e=speech_cancel_leave(o,0,&o->update_cancel,out);o->update_cancel=(struct ssx3_sound_cancel_outcome){0};return e;
}
int ssx3_sound_speech_abort_update(struct ssx3_sound_speech *o,struct ssx3_speech_schedule *schedule)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_speech_abort_update_continue(o,schedule,&out);return out.completed&&out.operation_error?out.operation_error:e;}
