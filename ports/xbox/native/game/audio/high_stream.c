#include "audio/high_stream.h"
#include "audio/audio_stream_registry.h"
#include "audio/music_voice.h"
#include "audio/manual_voice_query.h"
#include "scripts/script_sound_bank.h"
#include "services/scene_backing.h"
#include "audio/sound_device.h"
#include "services/game_scheduler.h"
#include "services/renderer_numeric.h"
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void reset_manual_event(struct ssx3_manual_stream_event *event)
{
 memset(event,0,sizeof *event);
 event->key=event->bank_handle=event->stream_handle=-1;
}
static int32_t add_wrap(int32_t left,int32_t right)
{
 uint32_t bits=(uint32_t)left+(uint32_t)right;int32_t result;
 memcpy(&result,&bits,sizeof result);return result;
}
uint32_t ssx3_high_stream_clock_ms(const struct ssx3_native_game_scheduler *scheduler,int32_t frequency)
{
 uint32_t ticks=ssx3_native_game_scheduler_elapsed_ticks(scheduler);int32_t signed_ticks;
 memcpy(&signed_ticks,&ticks,sizeof signed_ticks);
 float t=ssx3_native_original_i32_f32(signed_ticks),f=ssx3_native_original_i32_f32(frequency);
 return (uint32_t)ssx3_float_to_game_int(ssx3_native_original_div_mul_f32(t,f,1000.0f));
}
int ssx3_high_stream_queue_manual(struct ssx3_high_stream *s,struct ssx3_manual_stream_events *events,
 struct ssx3_sound_device *device,const struct ssx3_native_game_scheduler *scheduler,int32_t frequency,
 uint32_t selection,int32_t step,int32_t length,int32_t *game_result)
{
 if(!s||!s->manual||!s->table||!events||!device||!scheduler||frequency<=0||!game_result||
    !s->tracks||!s->track_count||!s->track_capacity||s->published_slot<0||s->published_slot>=24||
    s->table->slots[s->published_slot]!=s||s->table->banks!=&device->banks)return EINVAL;
 *game_result=-1;
 int32_t index=ssx3_manual_stream_find(events,s->published_slot,(int32_t)(selection>>16));
 if(index<0||events->slots[index].bank_handle<0)return 0;
 struct ssx3_manual_stream_event *event=&events->slots[index];
 int32_t bank_handle=event->bank_handle;
 struct ssx3_audio_channel_actor *actor=device->banks.actor;
 if(!actor||!device->tick.pool||device->tick.pool!=actor->effect_pool)return EINVAL;
 uint32_t instrument=(selection&UINT32_C(0xffff))+(uint32_t)(step<0?0:step)-1u;
 memcpy(&s->second_handle,&instrument,sizeof instrument);
 int error=ssx3_native_audio_actor_lock(actor);if(error)return error;
 struct ssx3_audio_event_result result={.game_result=-8};
 if(s->second_handle>=0&&(size_t)bank_handle<device->banks.capacity&&bank_handle<=INT16_MAX)
  result=ssx3_audio_event_start(&device->banks,device->tick.pool,
   &device->notifications,&device->random,(int16_t)bank_handle,(size_t)instrument,&s->event);
 *game_result=result.game_result;error=result.native_error;
 int release=ssx3_native_audio_actor_unlock(actor);if(!error)error=release;
 if(!result.native_error||result.game_result>=0){
  uint32_t now=ssx3_high_stream_clock_ms(scheduler,frequency);
  memcpy(&event->priority,&now,sizeof now);
  s->low_handle=bank_handle;s->tracks[0].handle=result.game_result;
  s->tracks[0].length=length;s->flag_one=1;
 }
 return error;
}
int ssx3_high_stream_stop(struct ssx3_high_stream *stream,struct ssx3_audio_channel_actor *actor,int *completed)
{
 if(!completed)return EINVAL;*completed=0;
 if(!stream||!actor)return EINVAL;
 if(stream->manual&&!actor->effect_pool)return EINVAL;
 if(!stream->manual&&(!stream->registry||stream->registry->actor!=actor))return EINVAL;
 int error=ssx3_native_audio_actor_lock(actor);if(error)return error;
 if(stream->manual){
  if(!stream->tracks||!stream->track_capacity)error=EINVAL;
  else {
   int32_t handle=stream->tracks[0].handle;
   struct ssx3_native_music_voice *voice=ssx3_native_music_voice_lookup_locked(actor,(uint32_t)handle);
   if(voice)error=ssx3_native_music_voice_steal_locked(voice);
   else if(actor->effect_pool){
    struct ssx3_audio_voice_group *group=ssx3_audio_voice_pool_lookup(actor->effect_pool,(uint32_t)handle);
    if(group)error=ssx3_audio_voice_pool_release(actor->effect_pool,group);
   }
   if(!error)*completed=1;
  }
 }else {
  struct ssx3_audio_stream_reset_result result=ssx3_audio_stream_reset_join_io(stream->registry,stream->low_handle);
  *completed=result.completed;error=result.native_error;
  if(!error&&!result.completed)error=EAGAIN;
 }
 int release=ssx3_native_audio_actor_unlock(actor);if(!error)error=release;
 if(*completed)stream->flag_one=1;
 return error;
}
int ssx3_high_stream_pause_attempt(struct ssx3_high_stream *s,struct ssx3_audio_channel_actor *actor,int pause,int *completed)
{
 if(!s||!actor||!completed)return EINVAL;
 *completed=0;
 if(pause)s->saved_factor=s->event.layer.pitch_scale;
 uint16_t factor=pause?0:(uint16_t)s->saved_factor;
 int error=ssx3_native_audio_actor_lock(actor);if(error)return error;
 if(s->manual){
  if(!s->tracks||!s->track_capacity)error=EINVAL;
  else if(s->tracks[0].handle>=0){
   struct ssx3_native_music_voice *voice=ssx3_native_music_voice_lookup_locked(actor,(uint32_t)s->tracks[0].handle);
   if(voice)error=ssx3_native_music_voice_set_factor(voice,factor);
   else {
    if(!actor->effect_pool)error=EINVAL;
    else {int32_t ignored;error=ssx3_audio_voice_pool_set_factor_locked(actor->effect_pool,
     (uint32_t)s->tracks[0].handle,factor,&ignored);}
   }
  }
 }else if(!s->registry||s->registry->actor!=actor)error=EINVAL;
 else {
  struct ssx3_audio_stream_mutation_result result=ssx3_audio_stream_set_factor(s->registry,s->low_handle,factor);
  error=result.native_error;*completed=result.completed; /* signed game result ignored */
 }
 if(!error)*completed=1;
 /* Native completion survives a late unlock error; the owner must retain
  * the original paused flag store after its real lower mutation. */
 if(*completed)s->flag_one=1;
 int release=ssx3_native_audio_actor_unlock(actor);if(!error)error=release;
 return error;
}
int ssx3_high_stream_pause(struct ssx3_high_stream *s,struct ssx3_audio_channel_actor *actor,int pause)
{int completed=0;return ssx3_high_stream_pause_attempt(s,actor,pause,&completed);}
int ssx3_high_stream_set_volume(struct ssx3_high_stream *s,struct ssx3_audio_channel_actor *actor,int32_t value,int32_t *game_result)
{
 if(!s||!s->table||!actor||!game_result||!s->table->volume_enabled)return EINVAL;
 *game_result=0;
 if(!*s->table->volume_enabled)return 0;
 if(s->flag_one){int error=ssx3_high_stream_refresh_all(s->table,actor);if(error)return error;}
 if(s->third_handle>=0&&s->third_handle!=s->voice_priority){*game_result=-8;return 0;}
 s->third_handle=-1;
 if(s->voice_priority==value||value<0||s->voice_priority<0)return 0;
 int error=ssx3_native_audio_actor_lock(actor);if(error)return error;
 if(s->manual){
  if(!s->tracks||!s->track_capacity||!actor->effect_pool)error=EINVAL;
  else {int32_t ignored;
   error=ssx3_audio_voice_pool_set_volume_locked(actor->effect_pool,(uint32_t)s->tracks[0].handle,value,&ignored);}
 }else if(!s->registry||s->registry->actor!=actor)error=EINVAL;
 else {
  struct ssx3_audio_stream_mutation_result result=ssx3_audio_stream_set_volume(s->registry,s->low_handle,value);
  error=result.native_error;
 }
 int completed=!error;
 int release=ssx3_native_audio_actor_unlock(actor);if(!error)error=release;
 if(completed)s->voice_priority=value;
 return error;
}
static int set_control(struct ssx3_high_stream *s,struct ssx3_audio_channel_actor *actor,
 int is_send,int8_t lane,int8_t value,int32_t *game_result)
{
 if(!s||!actor||!game_result)return EINVAL;*game_result=-8;
 if(!s->manual&&(!s->registry||s->registry->actor!=actor))return EINVAL;
 int error=ssx3_native_audio_actor_lock(actor);if(error)return error;
 struct ssx3_audio_stream_mutation_result result={0};
 if(s->manual){
  if(!actor->effect_pool)result.native_error=EINVAL;
  else result.native_error=is_send?
   ssx3_audio_voice_pool_set_send_locked(actor->effect_pool,(uint32_t)s->low_handle,lane,value,&result.game_result):
   ssx3_audio_voice_pool_set_level_locked(actor->effect_pool,(uint32_t)s->low_handle,value,&result.game_result);
 }else result=is_send?ssx3_audio_stream_set_send(s->registry,s->low_handle,lane,value):
  ssx3_audio_stream_set_level(s->registry,s->low_handle,value);
 *game_result=result.game_result;error=result.native_error;
 /* The lower owner can commit before a native cleanup error. Preserve
  * that transfer, and also the original store after a signed decline.
  * 1061FF/10621F store arg3 (the lane), not the send value. */
 int publish=!error||result.committed;
 int release=ssx3_native_audio_actor_unlock(actor);if(!error)error=release;
 if(publish){if(is_send)s->elapsed=lane;else s->volume=value;}
 return error;
}
int ssx3_high_stream_set_level(struct ssx3_high_stream *s,struct ssx3_audio_channel_actor *actor,int8_t value,int32_t *game_result)
{return set_control(s,actor,0,0,value,game_result);}
int ssx3_high_stream_set_send(struct ssx3_high_stream *s,struct ssx3_audio_channel_actor *actor,int8_t lane,int8_t value,int32_t *game_result)
{return set_control(s,actor,1,lane,value,game_result);}
int ssx3_high_stream_refresh_direct(struct ssx3_high_stream *s)
{
 if(!s||!s->registry||s->manual)return EINVAL;
 int32_t position=0,duration=0,status=-8;
 s->finished=1;
 if(s->low_handle>=0){
  struct ssx3_audio_stream_query_result q=ssx3_audio_stream_query(s->registry,s->low_handle);
  if(q.native_error){fprintf(stderr,"sound stream query: low=%d error=%d\n",s->low_handle,q.native_error);return q.native_error;}
  status=q.game_result;s->progress=0;
  int count=s->track_count_byte<128?s->track_count_byte:(int)s->track_count_byte-256;
  if(q.active_tracks>=(uint32_t)(count<0?0:count))s->finished=0;
  for(int i=0;i<count;i++){
   struct ssx3_high_stream_track *track=&s->tracks[i];track->progress=0;
   if(track->handle<0)continue;
   struct ssx3_audio_track_query_result t=ssx3_audio_stream_track_query(s->registry,track->handle);
   if(t.native_error){fprintf(stderr,"sound track query: low=%d index=%d handle=%d error=%d\n",s->low_handle,i,track->handle,t.native_error);return t.native_error;}
   if(t.state==1){
    track->progress=track->length;s->total=add_wrap(s->total,track->length);
    s->progress=add_wrap(s->progress,t.extra_ms);s->finished=0;
   }else if(t.state==0||t.state==2){
    position=t.elapsed_ms;duration=t.remaining_ms;
    if(!position&&!duration)duration=track->length;
    track->progress=duration;s->total=add_wrap(s->total,duration);
    s->progress=add_wrap(s->progress,t.extra_ms);
    if(t.extra_ms<t.remaining_ms)s->finished=0;
   }else {track->handle=-1;continue;}
   s->selected_handle=track->handle;
  }
  struct ssx3_audio_stream_priority_result priority=ssx3_audio_stream_priority(s->registry,s->low_handle);
  if(priority.native_error){fprintf(stderr,"sound stream priority: low=%d error=%d\n",s->low_handle,priority.native_error);return priority.native_error;}
  s->voice_priority=priority.game_result;
 }
 s->position=position;s->duration=duration;s->status=status;s->flag_one=0;
 return 0;
}
static int refresh_manual(struct ssx3_high_stream *s,struct ssx3_audio_channel_actor *actor)
{
 int32_t position=0,duration=0,status=-8;s->finished=1;
 if(s->low_handle>=0&&s->second_handle>=0){
  if(!s->tracks||!s->track_capacity||!s->table||!s->table->banks||s->table->banks->actor!=actor)return EINVAL;
  struct ssx3_high_stream_track *track=&s->tracks[0];
  if(track->handle>=0){
   struct ssx3_manual_sample_rate_result sample=ssx3_manual_sample_rate(s->table->banks,s->low_handle,s->second_handle);
   if(sample.native_error)return sample.native_error;status=sample.game_result;
   if(status>=0){
    struct ssx3_manual_voice_result remaining=ssx3_manual_software_voice_remaining(actor,track->handle);
    if(remaining.native_error)return remaining.native_error;
    if(remaining.game_result<0){track->handle=-1;goto finished;}
    uint32_t duration_bits=(uint32_t)remaining.game_result*10u;
    memcpy(&duration,&duration_bits,sizeof duration);
    int32_t frames;memcpy(&frames,&sample.frames,sizeof frames);
    double count=frames<0?ssx3_native_pc24_add_memory_extended((double)frames,4294967296.0f):(double)frames;
    float count_f=ssx3_native_pc24_store_extended(count);
    float rate_f=ssx3_native_original_i32_f32(sample.sample_rate);
    /* 105E97: actual F32 stores precede FDIV/FMUL(-1000). All admitted
     * counts/rates keep this intermediate in the normal F32 exponent range. */
    int32_t negative_total=ssx3_float_to_game_int(ssx3_native_original_div_mul_f32(count_f,rate_f,-1000.0f));
    uint32_t position_bits=0u-duration_bits-(uint32_t)negative_total;
    memcpy(&position,&position_bits,sizeof position);
   }
   track->progress=duration;s->progress=track->length;
   struct ssx3_manual_voice_result volume=ssx3_manual_actor_voice_volume(actor,track->handle);
   if(volume.native_error)return volume.native_error;
   s->voice_priority=volume.game_result;s->selected_handle=track->handle;
  }
 }
finished:
 s->position=position;s->duration=duration;s->status=status;s->flag_one=0;return 0;
}
int ssx3_high_stream_timing(struct ssx3_high_stream *s,struct ssx3_audio_channel_actor *actor,int32_t *first,int32_t *second)
{
 if(!s||!actor||!first||!second)return EINVAL;
 int error=ssx3_native_audio_actor_lock(actor);if(error)return error;
 if(s->low_handle<0){s->finished=1;*first=0;*second=0;}
 else {error=s->manual?refresh_manual(s,actor):ssx3_high_stream_refresh_direct(s);
  if(!error){*first=s->position;*second=s->duration;}}
 int release=ssx3_native_audio_actor_unlock(actor);return error?error:release;
}
int ssx3_high_stream_invalidate(struct ssx3_high_stream_table *table,struct ssx3_audio_channel_actor *actor)
{
 if(!table||!actor)return EINVAL;
 int error=ssx3_native_audio_actor_lock(actor);if(error)return error;
 for(unsigned i=0;i<24;i++)if(table->slots[i]){
  table->slots[i]->status=0;table->slots[i]->flag_one=1;
 }
 return ssx3_native_audio_actor_unlock(actor);
}
int ssx3_high_stream_refresh_all(struct ssx3_high_stream_table *table,struct ssx3_audio_channel_actor *actor)
{
 if(!table||!actor)return EINVAL;
 int error=ssx3_native_audio_actor_lock(actor);if(error)return error;
 for(unsigned i=0;i<24;i++){
  struct ssx3_high_stream *s=table->slots[i];if(!s)continue;
  error=s->manual?refresh_manual(s,actor):ssx3_high_stream_refresh_direct(s);
  if(error){fprintf(stderr,"sound stream refresh: slot=%u manual=%u low=%d second=%d tracks=%zu capacity=%zu registry=%d error=%d\n",
    i,(unsigned)s->manual,s->low_handle,s->second_handle,s->track_count,s->track_capacity,s->registry!=NULL,error);break;}
 }
 int release=ssx3_native_audio_actor_unlock(actor);return error?error:release;
}
void ssx3_manual_stream_events_init(struct ssx3_manual_stream_events *events)
{
 if(!events)return;
 memset(events,0,sizeof *events);
 for(unsigned i=0;i<24;i++)reset_manual_event(&events->slots[i]);
}
static void retire_owned_heap(void *payload){free(payload);}
void ssx3_manual_stream_use_owned_heap(struct ssx3_manual_stream_events *events)
{if(events)events->retire=retire_owned_heap;}
int ssx3_high_stream_tables_reset(struct ssx3_high_stream_table *table,struct ssx3_manual_stream_events *events)
{
 if(!table||!events)return EINVAL;
 for(unsigned i=0;i<24;i++)if(table->slots[i]&&table->slots[i]->retained_low_slot>=0)return EBUSY;
 for(unsigned i=0;i<24;i++)if(events->slots[i].payload)return EBUSY;
 for(unsigned i=0;i<24;i++)if(table->slots[i])ssx3_high_stream_unpublish(table,table->slots[i]);
 for(unsigned i=0;i<24;i++) {
  struct ssx3_manual_stream_event *event=&events->slots[i];
  event->key=event->bank_handle=event->stream_handle=-1;
  event->payload=NULL;
 }
 return 0;
}
int32_t ssx3_manual_stream_find(const struct ssx3_manual_stream_events *events,int32_t stream,int32_t key)
{
 if(!events)return -8;
 for(unsigned i=0;i<24;i++) {
  const struct ssx3_manual_stream_event *event=&events->slots[i];
  if(stream<0 ? event->stream_handle<0 :
      event->stream_handle==stream&&(key<0||event->key==key))return (int32_t)i;
 }
 return -8;
}
int32_t ssx3_manual_stream_assign(struct ssx3_manual_stream_events *events,int32_t stream,int32_t key,int32_t bank)
{
 if(!events)return -13;
 int32_t index=ssx3_manual_stream_find(events,stream,key);
 if(index<0)index=ssx3_manual_stream_find(events,-1,-1);
 if(index<0)return -13;
 struct ssx3_manual_stream_event *event=&events->slots[index];
 event->stream_handle=stream;event->key=key;event->bank_handle=bank;event->enabled=1;
 return bank;
}
int ssx3_high_stream_remove_manual(struct ssx3_high_stream_table *table,struct ssx3_manual_stream_events *events,int32_t handle)
{
 if(!table||!events||handle<0||handle>=24||!table->slots[handle]||!table->slots[handle]->manual)return EINVAL;
 struct ssx3_high_stream *stream=table->slots[handle];
 int32_t index;
 while((index=ssx3_manual_stream_find(events,handle,-1))>=0) {
  struct ssx3_manual_stream_event *event=&events->slots[index];
  ssx3_manual_stream_retire retire=events->retire;
  if(retire&&event->payload)retire(event->payload);
  reset_manual_event(event);
 }
 ssx3_high_stream_unpublish(table,stream);
 return 0;
}
int ssx3_high_stream_publish(struct ssx3_high_stream_table *table,struct ssx3_high_stream *stream,
 const char *name,const struct ssx3_audio_event_request *event,size_t tracks,int32_t *game_result)
{
 if(!table||!stream||!name||!game_result||tracks>stream->track_capacity||tracks>UINT8_MAX||
    (tracks&&!stream->tracks))return EINVAL;
 *game_result=-13;
 unsigned slot=0;while(slot<24&&table->slots[slot])++slot;
 if(slot==24)return 0;
 /* 1058F0 publishes the caller-owned object before 105660 initializes it. */
 table->slots[slot]=stream;
 struct ssx3_high_stream_track *track_storage=stream->tracks;size_t capacity=stream->track_capacity;
 memset(stream,0,sizeof *stream);
 stream->tracks=track_storage;stream->track_capacity=capacity;stream->table=table;
 stream->low_handle=stream->second_handle=stream->third_handle=stream->selected_handle=-1;
 stream->retained_low_slot=-1;
 stream->published_slot=(int32_t)slot;
 stream->flag_one=1;stream->track_count_byte=255;stream->track_count=tracks;
 for(size_t i=0;i<tracks;i++)track_storage[i].handle=-1;
 if(event)stream->event=*event;else ssx3_audio_event_initialize(&stream->event);
 stream->event.layer.send=0; /* 1059A8 writes source event byte +5. */
 size_t length=0;while(length<11&&name[length])++length;
 memcpy(stream->name,name,length);stream->name[length]=0;
 *game_result=(int32_t)slot;return 0;
}
int ssx3_high_stream_start_direct(struct ssx3_high_stream_table *table,struct ssx3_high_stream *stream,
 struct ssx3_audio_stream_registry *registry,const char *name,const struct ssx3_audio_event_request *event,
 size_t tracks,unsigned chunks,void *workspace,size_t workspace_bytes,int32_t *game_result)
{
 if(!registry||!workspace||!chunks||tracks>UINT_MAX||!game_result)return EINVAL;
 /* The source allocates 0x70 + 12 per track before its next 16-byte
  * boundary, then passes the actual remainder to 190590. Native objects
  * are separate; these bytes remain the caller's logical capacity. */
 if(tracks>(SIZE_MAX-0x70u)/12u)return EOVERFLOW;
 size_t prefix=0x70u+12u*tracks;
 if(prefix>SIZE_MAX-16u)return EOVERFLOW;
 prefix=(prefix&~(size_t)15u)+16u;
 if(prefix>workspace_bytes)return ENOSPC;
 int error=ssx3_high_stream_publish(table,stream,name,event,tracks,game_result);
 if(error||*game_result<0)return error;
 int32_t slot=*game_result;
 struct ssx3_audio_stream_result result=ssx3_audio_stream_create(registry,&stream->event,
  (unsigned)tracks,chunks,(unsigned char *)workspace+prefix,workspace_bytes-prefix);
 stream->registry=registry;
 stream->low_handle=result.game_handle;
 if(result.committed)stream->retained_low_slot=result.retained_slot;
 if(result.game_handle<0)*game_result=result.game_handle;
 else {
  stream->track_count_byte=(uint8_t)tracks;stream->elapsed=0;stream->volume=127;
  *game_result=slot;
 }
 return result.native_error;
}
int ssx3_high_stream_queue_file(struct ssx3_high_stream *stream,const char *path,
 int32_t offset,int32_t prebuffer_ms,int32_t length,int reset,int32_t *game_result)
{
 if(!stream||!path||!game_result||stream->manual||!stream->registry||
    stream->low_handle<0||!stream->tracks||!stream->track_count)return EINVAL;
 if(reset){
  struct ssx3_audio_stream_reset_result result=ssx3_audio_stream_reset_join_io(stream->registry,stream->low_handle);
  if(result.completed)for(size_t i=1;i<stream->track_count;i++){
   stream->tracks[i].length=-1;stream->tracks[i].handle=-1;
  }
  if(result.native_error)return result.native_error;
  if(!result.completed)return EBUSY;
 }
 struct ssx3_audio_stream_queue_result result=ssx3_audio_stream_queue(
  stream->registry,stream->low_handle,path,offset,prebuffer_ms);
 *game_result=result.game_result;
 if(result.committed){
  for(size_t i=stream->track_count-1;i>0;i--)stream->tracks[i]=stream->tracks[i-1];
  stream->tracks[0].length=length;stream->tracks[0].handle=result.retained_handle;
 }
 stream->flag_one=1;
 return result.native_error;
}
int ssx3_high_stream_bind_memory(struct ssx3_high_stream *stream,struct ssx3_scene_backing *backing,size_t offset,size_t size)
{
 if(!stream||stream->manual||!stream->table)return EINVAL;
 if(size>UINT32_MAX)return EOVERFLOW;
 if(backing){size_t capacity=ssx3_scene_backing_size(backing);
  if(offset>capacity||size>capacity-offset)return EINVAL;
  if(!ssx3_scene_backing_retain(backing))return EOVERFLOW;
 }else if(offset||size)return EINVAL;
 struct ssx3_scene_backing *previous=stream->memory;
 stream->memory=backing;stream->memory_offset=offset;stream->memory_size=size;
 ssx3_scene_backing_release(&previous);return 0;
}
int ssx3_high_stream_queue_memory(struct ssx3_high_stream *stream,size_t offset,int32_t prebuffer_ms,
 int32_t length,int reset,int32_t *game_result)
{
 if(!stream||!stream->memory||offset>=stream->memory_size||!game_result||stream->manual||!stream->registry||
    stream->low_handle<0||!stream->tracks||!stream->track_count)return EINVAL;
 if(reset){struct ssx3_audio_stream_reset_result result=ssx3_audio_stream_reset_join_io(stream->registry,stream->low_handle);
  if(result.completed)for(size_t i=1;i<stream->track_count;i++){stream->tracks[i].length=-1;stream->tracks[i].handle=-1;}
  if(result.native_error)return result.native_error;if(!result.completed)return EBUSY;}
 struct ssx3_audio_stream_queue_result result=ssx3_audio_stream_queue_memory(stream->registry,stream->low_handle,
  stream->memory,stream->memory_offset+offset,prebuffer_ms);
 *game_result=result.game_result;
 if(result.committed){for(size_t i=stream->track_count-1;i>0;i--)stream->tracks[i]=stream->tracks[i-1];
  stream->tracks[0].length=length;stream->tracks[0].handle=result.retained_handle;}
 stream->flag_one=1;return result.native_error;
}
int ssx3_high_stream_remove_direct_continue(struct ssx3_high_stream_table *table,int32_t slot,
 struct ssx3_native_file_result *file_result,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!table||slot<0||slot>=24||!table->slots[slot]||!file_result)return EINVAL;
 struct ssx3_high_stream *stream=table->slots[slot];if(stream->manual||!stream->registry)return EINVAL;
 if(stream->retained_low_slot>=0){
  struct ssx3_audio_stream_remove_result child=ssx3_audio_stream_remove_join_io(stream->registry,stream->retained_low_slot,file_result);
  out->operation_error=child.operation_error;out->cleanup_error=child.cleanup_error;out->pending=child.pending_io;
  if(!child.retired&&!child.absent)return child.native_error?child.native_error:EBUSY;
  stream->retained_low_slot=-1;ssx3_high_stream_unpublish(table,stream);
 }else ssx3_high_stream_unpublish(table,stream);
 out->completed=1;return out->cleanup_error;
}
int ssx3_high_stream_remove_direct(struct ssx3_high_stream_table *table,int32_t slot,struct ssx3_native_file_result *file_result)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_high_stream_remove_direct_continue(table,slot,file_result,&out);
 return out.operation_error?out.operation_error:e;
}
int ssx3_high_stream_finish_manual(struct ssx3_high_stream_table *table,int32_t slot)
{
 if(!table||slot<0||slot>=24||!table->slots[slot])return EINVAL;
 struct ssx3_high_stream *stream=table->slots[slot];
 if(stream->table!=table||stream->low_stream||stream->low_handle>=0)return EBUSY;
 stream->manual=1;
 stream->track_count_byte=(uint8_t)stream->track_count;
 stream->elapsed=0;stream->volume=127;
 return 0;
}
int ssx3_high_stream_start_manual(struct ssx3_high_stream_table *table,struct ssx3_high_stream *stream,
 const char *name,const struct ssx3_audio_event_request *event,size_t tracks,int32_t *game_result)
{
 int error=ssx3_high_stream_publish(table,stream,name,event,tracks,game_result);
 if(error||*game_result<0)return error;
 return ssx3_high_stream_finish_manual(table,*game_result);
}
void ssx3_high_stream_unpublish(struct ssx3_high_stream_table *table,struct ssx3_high_stream *stream)
{
 if(!table||!stream)return;
 for(unsigned i=0;i<24;i++)if(table->slots[i]==stream)table->slots[i]=NULL;
 if(stream->table==table){stream->table=NULL;stream->published_slot=-1;
  ssx3_scene_backing_release(&stream->memory);stream->memory_offset=stream->memory_size=0;}
}
