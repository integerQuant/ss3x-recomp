#include "native_audio_stream_registry.h"
#include "native_sound_device.h"
#include "native_music_voice.h"
#include "native_audio_voice_pool.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/* 193C70's software channel branch, for decoded headers whose optional
 * channel tables are absent. The actual decoder and actor retain all state;
 * unsupported output/voice configurations fail without a dummy channel. */
static int start_header(struct ssx3_audio_stream_registry *r,struct ssx3_audio_stream_slot *slot)
{
 struct ssx3_native_music_stream *stream=slot->voice?ssx3_native_music_voice_stream(slot->voice):slot->stream;
 const struct ssx3_native_music_header *header=ssx3_native_music_stream_header(stream);
 if(!header)return EINVAL;
 struct ssx3_audio_channel_actor *actor=r->actor;
 /* 1905C0 supplies a nonzero event send even without a software effect.
  * The voice stores its computed send; the actor still refuses to render a
  * live wet mixer until that actual effect owner is available. */
 if(!actor->effect_pool||!actor->effect_pool->mixer_channels||
    actor->effect_pool->mixer_channels>6||actor->pan_channels>actor->effect_pool->mixer_channels||
    (header->auxiliary_0a&&slot->event.layer.controller!=64))return ENOTSUP;
 slot->starting=1;int error=0;
 if(!slot->voice){error=ssx3_native_music_voice_open(&slot->voice,&slot->stream,actor,header->flags,101,slot->event.layer.pitch_scale);if(error)return error;}
 /* A stolen physical root cannot resume a partially initialized voice.
  * Keep its stream and owner for the real retirement path. */
 if(ssx3_native_music_voice_lookup_locked(actor,ssx3_native_music_voice_handle(slot->voice))!=slot->voice)return ENOTSUP;
 if(!slot->voice_bound){error=ssx3_native_music_voice_bind_owner(slot->voice,&slot->voice,&slot->stream,&slot->operations,slot->event.layer.volume);if(error)return error;slot->voice_bound=1;}
 uint16_t pan[6]={0};
 if(header->channels!=1&&header->channels!=2&&header->channels!=6)return ENOTSUP;
 /*194A18 constructs the per-channel header pan.1929D0 uses those only
  * for multichannel voices: mono instead uses the root's event pan(+1C),
  * not its otherwise decoded header pan(+50). Keep source_pan zero for
  * mono so later spatial updates replace, rather than accumulate, pan. */
 for(unsigned i=0;header->channels!=1&&i<header->channels;i++){
  uint32_t delta=actor->output_mode==2&&header->channels==2?0u:(uint32_t)header->channel_delta[i];
  uint16_t base=header->channels==2?actor->stereo_pan_offset[i]:actor->six_pan_offset[i];
  pan[i]=(uint16_t)((uint32_t)base+delta);
 }
 error=ssx3_native_music_voice_configure_gain(slot->voice,header->auxiliary_13,slot->event.layer.velocity,
  slot->event.layer.send,pan,actor->effect_pool->mixer_channels);
 if(error)return error;
 if(header->channels==1){
  error=ssx3_native_music_voice_set_pan(slot->voice,slot->event.layer.pan,slot->event.layer.alternate_pan);
  if(error)return error;
 }
 error=ssx3_native_music_voice_set_filter(slot->voice,slot->event.layer.filter_cutoff);
 if(!error)error=ssx3_native_music_voice_set_highpass(slot->voice,slot->event.layer.effect_amount);
 if(error)return error;
 error=ssx3_native_music_voice_start(slot->voice);
 if(!error){slot->starting=0;slot->transition_pending=0;}
 return error;
}
/* 190150 is registered in 194DC0's Source callback list for the first
 * published stream and removed on the final stream's actual retirement. */
static void stream_tick(void *context)
{
 struct ssx3_audio_stream_registry *r=context;
 int error=ssx3_native_audio_actor_lock(r->actor);if(error){int expected=0;atomic_compare_exchange_strong(&r->device->tick.error,&expected,error);return;}
 if(atomic_load(&r->device->tick.error)){
  error=ssx3_native_audio_actor_unlock(r->actor);
  if(error){int expected=0;atomic_compare_exchange_strong(&r->device->tick.error,&expected,error);}
  return;
 }
 for(size_t i=0;i<r->capacity;i++){
  struct ssx3_audio_stream_slot *slot=&r->slots[i];
  struct ssx3_native_music_stream *stream=slot->voice?ssx3_native_music_voice_stream(slot->voice):slot->stream;
  if(!stream||!ssx3_native_music_stream_has_tracks(stream))continue;
  if(slot->operations||slot->retiring||slot->reset_pending)continue;
  ++slot->operations;
  if(slot->transition_pending){
   if(slot->voice)error=ssx3_native_music_voice_stop(&slot->voice,&slot->stream);
   if(!error){slot->voice_bound=0;stream=slot->stream;
    error=ssx3_native_music_stream_apply_next_header(stream);
    if(!error)slot->transition_pending=0;}
   if(!error)error=start_header(r,slot);
   --slot->operations;if(error)break;continue;
  }
  if(slot->starting){error=start_header(r,slot);--slot->operations;if(error)break;continue;}
  error=ssx3_native_music_stream_pump(stream);
  /* 18FA00 holds a changed next header until 1940F0 drains; 190150
   * then stops the old channels and starts from that real new header. */
  if(!error&&slot->voice&&ssx3_native_music_stream_has_next_header(stream)){
   int drained=ssx3_native_music_stream_playback_drained(stream);
   if(drained!=EAGAIN){error=drained;
    if(!error){slot->transition_pending=1;error=ssx3_native_music_voice_stop(&slot->voice,&slot->stream);}
    if(!error){slot->voice_bound=0;stream=slot->stream;error=ssx3_native_music_stream_apply_next_header(stream);if(!error)slot->transition_pending=0;}}
  }
  if(!error&&(slot->starting||(!slot->voice&&ssx3_native_music_stream_header(slot->stream))))error=start_header(r,slot);
  --slot->operations;
  if(error)break;
 }
 int unlock_error=ssx3_native_audio_actor_unlock(r->actor);
 if(!error)error=unlock_error;
 if(error){int expected=0;atomic_compare_exchange_strong(&r->device->tick.error,&expected,error);}
}
static int install(struct ssx3_audio_stream_registry *r)
{
 struct ssx3_sound_device *d=r->device;
 if(r->installed)return 0;
 if(d->process_hook_count<0||(size_t)d->process_hook_count>=sizeof d->process_hooks/sizeof d->process_hooks[0])return ENOSPC;
 d->process_hooks[(unsigned char)d->process_hook_count].callback=stream_tick;
 d->process_hooks[(unsigned char)d->process_hook_count].context=r;
 ++d->process_hook_count;r->installed=1;return 0;
}
static void uninstall(struct ssx3_audio_stream_registry *r)
{
 struct ssx3_sound_device *d=r->device;
 for(int i=0;i<d->process_hook_count;i++)if(d->process_hooks[i].callback==stream_tick&&d->process_hooks[i].context==r){
  --d->process_hook_count;
  for(int j=i;j<d->process_hook_count;j++)d->process_hooks[j]=d->process_hooks[j+1];
  break;
 }
 r->installed=0;
}
int ssx3_audio_stream_registry_open(struct ssx3_audio_stream_registry *r,struct ssx3_sound_device *d,
 struct ssx3_audio_channel_actor *actor,struct ssx3_native_file_channel *files,
 struct ssx3_native_music_chunk_events *events,size_t capacity)
{
 if(!r||r->slots||!d||d->stream_registry||!actor||!files||!events||!capacity||capacity>255)return EINVAL;
 struct ssx3_audio_stream_slot *slots=calloc(capacity,sizeof(*slots));if(!slots)return ENOMEM;
 *r=(struct ssx3_audio_stream_registry){.device=d,.actor=actor,.files=files,.events=events,.slots=slots,.capacity=capacity};d->stream_registry=r;return 0;
}
static struct ssx3_audio_stream_result create_stream(struct ssx3_audio_stream_registry *r,
 const struct ssx3_audio_event_request *event,unsigned tracks,unsigned chunks,void *workspace,size_t workspace_bytes,
 struct ssx3_native_strm *external,unsigned route)
{
 struct ssx3_audio_stream_result result={.game_handle=-9,.retained_slot=-1};
 if(!r||!r->slots||!event||(!external&&!workspace)){result.native_error=EINVAL;return result;}
 /* 190370 budgets one stream, track array and 193BA0 chunk storage;
  * 177A50 then lays out its file/route owners before the aligned ring.
  * The workspace is the actual caller-owned allocation and stays live at
  * this admission; the native implementation owns its decoded allocations. */
 if(tracks>254||chunks<2||chunks>INT16_MAX||(!external&&workspace_bytes>INT32_MAX))return result;
 size_t ring=0;
 if(!external){
 size_t prefix=0x138u+(size_t)tracks*40u+0x9cu+(size_t)chunks*32u;
 size_t metadata=0x190u+(size_t)(tracks+2u)*0x124u+12u+16u;
 if(prefix>workspace_bytes||metadata>workspace_bytes-prefix)return result;
 if(workspace_bytes-prefix-metadata<0x80u+0x1800u)return result;
 uintptr_t base=(uintptr_t)workspace;
 if(prefix>UINTPTR_MAX-base||metadata>UINTPTR_MAX-base-prefix)return result;
 uintptr_t at=base+prefix+metadata;
 if(at>UINTPTR_MAX-128u)return result;
 uintptr_t aligned=(at&~(uintptr_t)127u)+128u;
 if(aligned<base||aligned-base>workspace_bytes)return result;
 ring=workspace_bytes-(size_t)(aligned-base);
 if(ring<0x1800)return result;
 }
 int error=ssx3_native_audio_actor_lock(r->actor);if(error){result.native_error=error;return result;}
 if(r->shutdown_started||r->shutdown_complete){result.native_error=EBUSY;goto done;}
 for(size_t i=0;i<r->capacity;i++)if(r->slots[i].retiring){result.native_error=EBUSY;goto done;}
 size_t index=0;while(index<r->capacity&&(r->slots[index].stream||r->slots[index].voice))++index;
 if(index==r->capacity||r->events->owners>=r->capacity)goto done;
 struct ssx3_native_music_stream *stream=NULL;
 error=external?ssx3_native_music_stream_attach(&stream,r->events,external,route,tracks,chunks):
  ssx3_native_music_stream_open(&stream,r->files,r->events,ring,tracks,chunks);
 if(error){result.native_error=error;goto done;}
 error=install(r);
 if(error){struct ssx3_native_file_result ignored;int close_error=ssx3_native_music_stream_close(&stream,&ignored);
  if(stream){r->slots[index].stream=stream;r->slots[index].event=*event;r->slots[index].retiring=1;result.committed=1;result.retained_slot=(int32_t)index;}
  result.native_error=close_error?close_error:error;goto done;}
 ssx3_native_music_stream_set_index(stream,(uint8_t)index);
 r->slots[index].event=*event;r->slots[index].stream=stream;
 result.game_handle=(int32_t)index;result.retained_slot=(int32_t)index;result.committed=1;
done:
 error=ssx3_native_audio_actor_unlock(r->actor);if(error&&!result.native_error)result.native_error=error;
 return result;
}
struct ssx3_audio_stream_result ssx3_audio_stream_create(struct ssx3_audio_stream_registry *r,
 const struct ssx3_audio_event_request *event,unsigned tracks,unsigned chunks,void *workspace,size_t bytes)
{return create_stream(r,event,tracks,chunks,workspace,bytes,NULL,0);}
struct ssx3_audio_stream_result ssx3_audio_stream_attach(struct ssx3_audio_stream_registry *r,
 const struct ssx3_audio_event_request *event,unsigned tracks,unsigned chunks,
 struct ssx3_native_strm *strm,unsigned route)
{
 if(!strm)return (struct ssx3_audio_stream_result){.game_handle=-9,.retained_slot=-1,.native_error=EINVAL};
 /* Native arrays/chunks are real allocations. No unused Xbox-shaped
  * workspace or guest-layout prefix is required by this typed caller. */
 return create_stream(r,event,tracks,chunks,NULL,0,strm,route);
}
struct ssx3_audio_track_query_result ssx3_audio_stream_track_query(struct ssx3_audio_stream_registry *r,int32_t handle)
{
 struct ssx3_audio_track_query_result out={0};
 if(!r||!r->slots){out.native_error=EINVAL;return out;}
 if(handle<0){out.game_result=-8;return out;}
 unsigned index=(uint32_t)handle&0xffu;
 if(index>=r->capacity){out.game_result=-8;return out;}
 int error=ssx3_native_audio_actor_lock(r->actor);if(error){out.native_error=error;return out;}
 struct ssx3_audio_stream_slot *slot=&r->slots[index];
 struct ssx3_native_music_stream *stream=slot->voice?ssx3_native_music_voice_stream(slot->voice):slot->stream;
 if(!stream)out.game_result=-8;
 else if(slot->operations||slot->retiring||slot->reset_pending||slot->starting||slot->transition_pending)out.native_error=EBUSY;
 else {struct ssx3_native_music_track_status status;
  out.native_error=ssx3_native_music_stream_track_status(stream,(uint32_t)handle,&status);
  if(!out.native_error){memcpy(&out.state,&status.state,sizeof out.state);memcpy(&out.elapsed_ms,&status.elapsed_ms,sizeof out.elapsed_ms);memcpy(&out.remaining_ms,&status.remaining_ms,sizeof out.remaining_ms);memcpy(&out.extra_ms,&status.extra_ms,sizeof out.extra_ms);}}
 error=ssx3_native_audio_actor_unlock(r->actor);if(error&&!out.native_error)out.native_error=error;
 return out;
}
struct ssx3_audio_stream_mutation_result ssx3_audio_stream_track_prebuffer(struct ssx3_audio_stream_registry *r,int32_t handle,int16_t value)
{
 struct ssx3_audio_stream_mutation_result out={.game_result=-8};
 if(!r||!r->slots){out.native_error=EINVAL;return out;}
 if(handle<0){out.completed=1;return out;}unsigned index=(uint32_t)handle&255u;if(index>=r->capacity){out.completed=1;return out;}
 int error=ssx3_native_audio_actor_lock(r->actor);if(error){out.native_error=error;return out;}
 struct ssx3_audio_stream_slot *slot=&r->slots[index];
 struct ssx3_native_music_stream *stream=slot->voice?ssx3_native_music_voice_stream(slot->voice):slot->stream;
 if(slot->operations||slot->retiring||slot->reset_pending||slot->starting||slot->transition_pending)out.native_error=EBUSY;
 else if(ssx3_native_music_stream_set_track_prebuffer(stream,(uint32_t)handle,value)){out.game_result=0;out.committed=1;}
 if(!out.native_error)out.completed=1;
 error=ssx3_native_audio_actor_unlock(r->actor);if(error&&!out.native_error)out.native_error=error;return out;
}
struct ssx3_audio_stream_query_result ssx3_audio_stream_query(struct ssx3_audio_stream_registry *r,int32_t index)
{
 struct ssx3_audio_stream_query_result out={0};
 if(!r||!r->slots){out.native_error=EINVAL;return out;}
 if(index<0||(size_t)index>=r->capacity){out.game_result=-8;return out;}
 int error=ssx3_native_audio_actor_lock(r->actor);if(error){out.native_error=error;return out;}
 struct ssx3_audio_stream_slot *slot=&r->slots[index];
 struct ssx3_native_music_stream *stream=slot->voice?ssx3_native_music_voice_stream(slot->voice):slot->stream;
 if(!stream)out.game_result=-8;
 else if(slot->operations||slot->retiring||slot->reset_pending||slot->starting||slot->transition_pending)out.native_error=EBUSY;
 else {struct ssx3_native_music_stream_status status;
  out.native_error=ssx3_native_music_stream_status(stream,&status);
  if(!out.native_error){out.active_tracks=status.active_tracks;out.first_track_handle=status.first_track_handle;out.buffered_ms=status.buffered_ms;}}
 error=ssx3_native_audio_actor_unlock(r->actor);if(error&&!out.native_error)out.native_error=error;
 return out;
}
struct ssx3_audio_stream_priority_result ssx3_audio_stream_priority(struct ssx3_audio_stream_registry *r,int32_t index)
{
 struct ssx3_audio_stream_priority_result out={0};
 if(!r||!r->slots){out.native_error=EINVAL;return out;}
 if(index<0||(size_t)index>=r->capacity){out.game_result=-8;return out;}
 int error=ssx3_native_audio_actor_lock(r->actor);if(error){out.native_error=error;return out;}
 struct ssx3_audio_stream_slot *slot=&r->slots[index];
 if(!slot->stream&&!slot->voice)out.game_result=-8;
 else if(slot->operations||slot->retiring||slot->reset_pending||slot->starting||slot->transition_pending)out.native_error=EBUSY;
 else if(slot->voice){
  uint32_t handle=ssx3_native_music_voice_handle(slot->voice);
  struct ssx3_native_music_voice *live=ssx3_native_music_voice_lookup_locked(r->actor,handle);
  if(live)out.native_error=ssx3_native_music_voice_live_volume(live,&out.game_result);
  else out.game_result=-8;
  if(!out.native_error&&out.game_result<0)out.game_result=slot->event.layer.volume;}
 else out.game_result=slot->event.layer.volume;
 error=ssx3_native_audio_actor_unlock(r->actor);if(error&&!out.native_error)out.native_error=error;
 return out;
}
int ssx3_audio_stream_live_gain(struct ssx3_audio_stream_registry *r,int32_t index,struct ssx3_native_music_voice_gain_snapshot *gain)
{
 if(!r||!r->actor||!r->slots||!gain)return EINVAL;
 if(index<0||(size_t)index>=r->capacity)return ENODATA;
 int error=ssx3_native_audio_actor_lock(r->actor);if(error)return error;
 struct ssx3_audio_stream_slot *slot=&r->slots[index];
 if(slot->operations||slot->retiring||slot->reset_pending||slot->starting||slot->transition_pending)error=EBUSY;
 else if(!slot->voice||ssx3_native_music_voice_lookup_locked(r->actor,ssx3_native_music_voice_handle(slot->voice))!=slot->voice)error=ENODATA;
 else error=ssx3_native_music_voice_gain_snapshot(slot->voice,gain);
 int unlock=ssx3_native_audio_actor_unlock(r->actor);return error?error:unlock;
}
struct ssx3_audio_stream_queue_result ssx3_audio_stream_queue(struct ssx3_audio_stream_registry *r,int32_t index,const char *path,int32_t offset,int32_t prebuffer)
{
 struct ssx3_audio_stream_queue_result out={.game_result=-1,.retained_handle=-1};
 if(!r||!r->slots||!path){out.native_error=EINVAL;return out;}
 if(index<0||(size_t)index>=r->capacity){out.game_result=-8;return out;}
 int error=ssx3_native_audio_actor_lock(r->actor);if(error){out.native_error=error;return out;}
 struct ssx3_audio_stream_slot *slot=&r->slots[index];
 struct ssx3_native_music_stream *stream=slot->voice?ssx3_native_music_voice_stream(slot->voice):slot->stream;
 if(!stream)out.game_result=-8;
 else if(slot->retiring||slot->operations||slot->reset_pending||slot->starting||slot->transition_pending)out.native_error=EBUSY;
 else {++slot->operations;struct ssx3_native_music_queue_result queued=ssx3_native_music_stream_queue_owned(stream,path,offset,prebuffer);--slot->operations;
  out.native_error=queued.native_error;out.game_result=queued.game_result;if(queued.committed){out.committed=1;memcpy(&out.retained_handle,&queued.handle,sizeof out.retained_handle);out.game_result=out.retained_handle;}}
 error=ssx3_native_audio_actor_unlock(r->actor);if(error&&!out.native_error)out.native_error=error;
 return out;
}
struct ssx3_audio_stream_queue_result ssx3_audio_stream_queue_existing(struct ssx3_audio_stream_registry *r,
 int32_t index,struct ssx3_native_strm_file_entry *entry,int32_t prebuffer)
{
 struct ssx3_audio_stream_queue_result out={.game_result=-1,.retained_handle=-1};
 if(!r||!r->slots){out.native_error=EINVAL;return out;}
 if(index<0||(size_t)index>=r->capacity){out.game_result=-8;return out;}
 int error=ssx3_native_audio_actor_lock(r->actor);if(error){out.native_error=error;return out;}
 struct ssx3_audio_stream_slot *slot=&r->slots[index];
 struct ssx3_native_music_stream *stream=slot->voice?ssx3_native_music_voice_stream(slot->voice):slot->stream;
 if(!stream)out.game_result=-8;
 else if(slot->retiring||slot->operations||slot->reset_pending||slot->starting||slot->transition_pending)out.native_error=EBUSY;
 else {++slot->operations;
  struct ssx3_native_music_queue_result queued=ssx3_native_music_stream_queue_existing(stream,entry,prebuffer);
  --slot->operations;out.native_error=queued.native_error;out.game_result=queued.game_result;
  if(queued.committed){out.committed=1;memcpy(&out.retained_handle,&queued.handle,sizeof out.retained_handle);out.game_result=out.retained_handle;}
 }
 error=ssx3_native_audio_actor_unlock(r->actor);if(error&&!out.native_error)out.native_error=error;return out;
}
struct ssx3_audio_stream_queue_result ssx3_audio_stream_queue_memory(struct ssx3_audio_stream_registry *r,int32_t index,struct ssx3_scene_backing *backing,size_t offset,int32_t prebuffer)
{
 struct ssx3_audio_stream_queue_result out={.game_result=-1,.retained_handle=-1};
 if(!r||!r->slots||!backing){out.native_error=EINVAL;return out;}
 if(index<0||(size_t)index>=r->capacity){out.game_result=-8;return out;}
 int error=ssx3_native_audio_actor_lock(r->actor);if(error){out.native_error=error;return out;}
 struct ssx3_audio_stream_slot *slot=&r->slots[index];
 struct ssx3_native_music_stream *stream=slot->voice?ssx3_native_music_voice_stream(slot->voice):slot->stream;
 if(!stream)out.game_result=-8;
 else if(slot->retiring||slot->operations||slot->reset_pending||slot->starting||slot->transition_pending)out.native_error=EBUSY;
 else {++slot->operations;
  struct ssx3_native_music_queue_result queued=ssx3_native_music_stream_queue_memory(stream,backing,offset,prebuffer);
  --slot->operations;out.native_error=queued.native_error;out.game_result=queued.game_result;
  if(queued.committed){out.committed=1;memcpy(&out.retained_handle,&queued.handle,sizeof out.retained_handle);out.game_result=out.retained_handle;}
 }
 error=ssx3_native_audio_actor_unlock(r->actor);if(error&&!out.native_error)out.native_error=error;
 return out;
}
struct ssx3_audio_stream_mutation_result ssx3_audio_stream_set_factor(struct ssx3_audio_stream_registry *r,int32_t index,int32_t factor)
{
 struct ssx3_audio_stream_mutation_result out={0};
 if(!r||!r->slots){out.native_error=EINVAL;return out;}
 if(index<0||(size_t)index>=r->capacity){out.game_result=-8;out.completed=1;return out;}
 int error=ssx3_native_audio_actor_lock(r->actor);if(error){out.native_error=error;return out;}
 struct ssx3_audio_stream_slot *slot=&r->slots[index];
 if(!slot->stream&&!slot->voice)out.game_result=-8;
 else if(slot->operations||slot->retiring||slot->reset_pending||slot->starting||slot->transition_pending)out.native_error=EBUSY;
 else {
  if(factor>0x4000)factor=0x4000;
  slot->event.layer.pitch_scale=(uint16_t)factor;out.committed=1;
  if(slot->voice){
   const struct ssx3_native_music_header *header=ssx3_native_music_stream_header(ssx3_native_music_voice_stream(slot->voice));
   if(!header)out.native_error=EINVAL;
   else if(header->auxiliary_0a&&slot->event.layer.controller!=64)out.native_error=ENOTSUP;
   else {++slot->operations;out.native_error=ssx3_native_music_voice_set_factor(slot->voice,factor);--slot->operations;}
  }
 }
 if(!out.native_error)out.completed=1;
 error=ssx3_native_audio_actor_unlock(r->actor);if(error&&!out.native_error)out.native_error=error;
 return out;
}
struct ssx3_audio_stream_mutation_result ssx3_audio_stream_set_pan(struct ssx3_audio_stream_registry *r,int32_t index,int32_t pan,int32_t secondary)
{
 struct ssx3_audio_stream_mutation_result out={0};
 if(!r||!r->slots){out.native_error=EINVAL;return out;}
 if(index<0||(size_t)index>=r->capacity){out.game_result=-8;out.completed=1;return out;}
 int error=ssx3_native_audio_actor_lock(r->actor);if(error){out.native_error=error;return out;}
 struct ssx3_audio_stream_slot *slot=&r->slots[index];
 if(!slot->stream&&!slot->voice)out.game_result=-8;
 else if(slot->operations||slot->retiring||slot->reset_pending||slot->starting||slot->transition_pending)out.native_error=EBUSY;
 else {
  uint16_t bits=(uint16_t)pan;memcpy(&slot->event.layer.pan,&bits,sizeof bits);
  bits=(uint16_t)secondary;memcpy(&slot->event.layer.alternate_pan,&bits,sizeof bits);out.committed=1;
  if(slot->voice){++slot->operations;
   out.native_error=ssx3_native_music_voice_set_pan(slot->voice,pan,secondary);
   --slot->operations;
  }
 }
 if(!out.native_error)out.completed=1;
 error=ssx3_native_audio_actor_unlock(r->actor);if(error&&!out.native_error)out.native_error=error;
 return out;
}
struct ssx3_audio_stream_mutation_result ssx3_audio_stream_set_filter(struct ssx3_audio_stream_registry *r,
 int32_t index,int32_t cutoff)
{
 struct ssx3_audio_stream_mutation_result out={0};
 if(!r||!r->slots){out.native_error=EINVAL;return out;}
 if(index<0||(size_t)index>=r->capacity){out.game_result=-8;out.completed=1;return out;}
 int error=ssx3_native_audio_actor_lock(r->actor);if(error){out.native_error=error;return out;}
 struct ssx3_audio_stream_slot *slot=&r->slots[index];
 if(!slot->stream&&!slot->voice)out.game_result=-8;
 else if(slot->operations||slot->retiring||slot->reset_pending||slot->starting||slot->transition_pending)out.native_error=EBUSY;
 else {
  slot->event.layer.filter_cutoff=(uint16_t)cutoff;out.committed=1;
  if(slot->voice){int32_t ignored=-8;
   out.native_error=ssx3_audio_voice_pool_set_filter_locked(r->actor->effect_pool,
    ssx3_native_music_voice_handle(slot->voice),cutoff,&ignored);
  }
 }
 if(!out.native_error)out.completed=1;
 error=ssx3_native_audio_actor_unlock(r->actor);if(error&&!out.native_error)out.native_error=error;return out;
}
struct ssx3_audio_stream_mutation_result ssx3_audio_stream_ramp_volume(struct ssx3_audio_stream_registry *r,
 int32_t index,int32_t milliseconds,int32_t target)
{
 struct ssx3_audio_stream_mutation_result out={0};
 if(!r||!r->slots){out.native_error=EINVAL;return out;}
 if(index<0||(size_t)index>=r->capacity){out.game_result=-8;out.completed=1;return out;}
 int error=ssx3_native_audio_actor_lock(r->actor);if(error){out.native_error=error;return out;}
 struct ssx3_audio_stream_slot *slot=&r->slots[index];
 if(!slot->stream&&!slot->voice)out.game_result=-8;
 else if(slot->operations||slot->retiring||slot->reset_pending||slot->starting||slot->transition_pending)out.native_error=EBUSY;
 else {
  uint8_t raw=(uint8_t)target;memcpy(&slot->event.layer.volume,&raw,1);out.committed=1;
  if(slot->voice){
   int32_t ignored=-8;
   out.native_error=ssx3_audio_voice_pool_ramp_volume_locked(r->actor->effect_pool,
    ssx3_native_music_voice_handle(slot->voice),milliseconds/10,target,&ignored);
  }
 }
 if(!out.native_error)out.completed=1;
 error=ssx3_native_audio_actor_unlock(r->actor);if(error&&!out.native_error)out.native_error=error;return out;
}
struct ssx3_audio_stream_mutation_result ssx3_audio_stream_set_volume(struct ssx3_audio_stream_registry *r,int32_t index,int32_t volume)
{
 struct ssx3_audio_stream_mutation_result out={0};
 if(!r||!r->slots){out.native_error=EINVAL;return out;}
 if(index<0||(size_t)index>=r->capacity){out.game_result=-8;out.completed=1;return out;}
 int error=ssx3_native_audio_actor_lock(r->actor);if(error){out.native_error=error;return out;}
 struct ssx3_audio_stream_slot *slot=&r->slots[index];
 if(!slot->stream&&!slot->voice)out.game_result=-8;
 else if(slot->operations||slot->retiring||slot->reset_pending||slot->starting||slot->transition_pending)out.native_error=EBUSY;
 else {
  uint8_t raw=(uint8_t)volume;memcpy(&slot->event.layer.volume,&raw,1);out.committed=1;
  /* 18F630 retains its event byte even when 18E5F0 declines the old
   * physical handle after a steal; that signed game result is ignored. */
  if(slot->voice&&ssx3_native_music_voice_lookup_locked(r->actor,ssx3_native_music_voice_handle(slot->voice))==slot->voice){
   ++slot->operations;out.native_error=ssx3_native_music_voice_set_volume(slot->voice,volume);--slot->operations;
  }
 }
 if(!out.native_error)out.completed=1;
 error=ssx3_native_audio_actor_unlock(r->actor);if(error&&!out.native_error)out.native_error=error;
 return out;
}
static struct ssx3_audio_stream_mutation_result set_channel_control(struct ssx3_audio_stream_registry *r,
 int32_t index,int is_send,int8_t lane,int8_t value)
{
 struct ssx3_audio_stream_mutation_result out={0};
 if(!r||!r->slots){out.native_error=EINVAL;return out;}
 if(index<0||(size_t)index>=r->capacity){out.game_result=-8;return out;}
 int error=ssx3_native_audio_actor_lock(r->actor);if(error){out.native_error=error;return out;}
 struct ssx3_audio_stream_slot *slot=&r->slots[index];
 if(!slot->stream&&!slot->voice)out.game_result=-8;
 else if(slot->operations||slot->retiring||slot->reset_pending||slot->starting||slot->transition_pending)out.native_error=EBUSY;
 else {
  if(is_send)slot->event.layer.send=value;else slot->event.layer.velocity=value;
  out.committed=1;
  if(slot->voice&&ssx3_native_music_voice_lookup_locked(r->actor,ssx3_native_music_voice_handle(slot->voice))==slot->voice){
   if(is_send&&lane!=0)out.native_error=ENOTSUP;
   else {++slot->operations;
    out.native_error=is_send?ssx3_native_music_voice_set_send_zero(slot->voice,value):ssx3_native_music_voice_set_level(slot->voice,value);
    --slot->operations;}
  }
 }
 error=ssx3_native_audio_actor_unlock(r->actor);if(error&&!out.native_error)out.native_error=error;
 return out;
}
struct ssx3_audio_stream_mutation_result ssx3_audio_stream_set_level(struct ssx3_audio_stream_registry *r,int32_t index,int8_t value)
{return set_channel_control(r,index,0,0,value);}
struct ssx3_audio_stream_mutation_result ssx3_audio_stream_set_send(struct ssx3_audio_stream_registry *r,int32_t index,int8_t lane,int8_t value)
{return set_channel_control(r,index,1,lane,value);}
int ssx3_audio_stream_start_voice(struct ssx3_audio_stream_registry *r,int32_t index,uint16_t request,uint8_t priority,uint16_t pitch)
{
 if(!r||!r->slots||index<0||(size_t)index>=r->capacity)return EINVAL;
 int error=ssx3_native_audio_actor_lock(r->actor);if(error)return error;
 struct ssx3_audio_stream_slot *slot=&r->slots[index];
 if(!slot->stream||slot->voice||slot->retiring||slot->operations||slot->reset_pending||slot->starting||slot->transition_pending){error=EBUSY;goto done;}
 ++slot->operations;
 error=ssx3_native_music_voice_open(&slot->voice,&slot->stream,r->actor,request,priority,pitch);
 if(!error){error=ssx3_native_music_voice_bind_owner(slot->voice,&slot->voice,&slot->stream,&slot->operations,slot->event.layer.volume);if(!error)slot->voice_bound=1;}
 --slot->operations;
done:
 {int unlock_error=ssx3_native_audio_actor_unlock(r->actor);return error?error:unlock_error;}
}
static void reset_child(struct ssx3_audio_stream_slot *slot,const struct ssx3_native_strm_retirement *child)
{
 if(child->operation_error&&!slot->reset_operation_error)slot->reset_operation_error=child->operation_error;
 if(child->cleanup_error&&!slot->reset_error)slot->reset_error=child->cleanup_error;
}
static int reset_locked(struct ssx3_audio_stream_slot *slot,struct ssx3_native_strm_retirement *out,bool join_io)
{
 *out=(struct ssx3_native_strm_retirement){0};
 if(slot->operations||(!slot->stream&&!slot->voice))return slot->operations?EBUSY:ENOENT;
 slot->reset_pending=1;++slot->operations;int error=0;
 if(!slot->reset_stage){
  if(slot->voice){struct ssx3_native_strm_retirement child={0};error=ssx3_native_music_voice_stop_continue(&slot->voice,&slot->stream,&child);
   reset_child(slot,&child);out->pending_io=child.pending_io;if(!child.completed)goto pending;slot->voice_bound=0;}
  slot->reset_stage=1;
 }
 {struct ssx3_native_strm_retirement child={0};error=ssx3_native_music_stream_reset_continue(slot->stream,&child,join_io);
  reset_child(slot,&child);out->pending_io=child.pending_io;if(!child.completed)goto pending;}
 slot->reset_pending=0;slot->reset_stage=0;slot->voice_bound=0;slot->starting=0;slot->transition_pending=0;out->completed=1;
pending:
 --slot->operations;out->operation_error=slot->reset_operation_error;out->cleanup_error=slot->reset_error;
 if(out->completed){slot->reset_operation_error=slot->reset_error=0;return out->cleanup_error;}
 return error?error:EBUSY;
}
static struct ssx3_audio_stream_reset_result reset_attempt(struct ssx3_audio_stream_registry *r,int32_t index,bool join_io)
{
 struct ssx3_audio_stream_reset_result out={0};
 if(!r||!r->slots||index<0||(size_t)index>=r->capacity){out.native_error=EINVAL;return out;}
 int error=ssx3_native_audio_actor_lock(r->actor);if(error){out.native_error=error;return out;}
 struct ssx3_audio_stream_slot *slot=&r->slots[index];
 struct ssx3_native_strm_retirement child={0};
 if(slot->retiring)error=EBUSY;else {error=reset_locked(slot,&child,join_io);out.admitted=slot->reset_pending||child.completed;}
 out.completed=child.completed;out.pending_io=child.pending_io;out.operation_error=child.operation_error;out.cleanup_error=child.cleanup_error;
 int unlock=ssx3_native_audio_actor_unlock(r->actor);
 if(unlock){if(!out.cleanup_error)out.cleanup_error=unlock;if(!out.completed&&!slot->reset_error)slot->reset_error=unlock;}
 out.native_error=out.completed?(out.operation_error?out.operation_error:out.cleanup_error):(error?error:unlock);return out;
}
struct ssx3_audio_stream_reset_result ssx3_audio_stream_reset_attempt(struct ssx3_audio_stream_registry *r,int32_t index)
{return reset_attempt(r,index,false);}
struct ssx3_audio_stream_reset_result ssx3_audio_stream_reset_join_io(struct ssx3_audio_stream_registry *r,int32_t index)
{return reset_attempt(r,index,true);}
int ssx3_audio_stream_reset(struct ssx3_audio_stream_registry *r,int32_t index)
{return ssx3_audio_stream_reset_attempt(r,index).native_error;}
static struct ssx3_audio_stream_remove_result remove_attempt(struct ssx3_audio_stream_registry *r,int32_t index,struct ssx3_native_file_result *result,bool join_io)
{
 struct ssx3_audio_stream_remove_result out={0};
 if(!r||!result||!r->slots){out.native_error=EINVAL;return out;}
 if(index<0||(size_t)index>=r->capacity){out.absent=1;out.game_result=-8;return out;}
 int error=ssx3_native_audio_actor_lock(r->actor);if(error){out.native_error=error;return out;}
 struct ssx3_audio_stream_slot *slot=&r->slots[index];
 if(!slot->stream&&!slot->voice){out.absent=1;out.game_result=-8;goto done;}
 if(!slot->retiring){struct ssx3_native_strm_retirement child={0};error=reset_locked(slot,&child,join_io);
  if(child.operation_error&&!slot->retirement_operation_error)slot->retirement_operation_error=child.operation_error;
  if(child.cleanup_error&&!slot->retirement_error)slot->retirement_error=child.cleanup_error;
  if(!child.completed){out.pending_io=child.pending_io;goto retained;}
  slot->retiring=1;
 }
 if(slot->operations){error=EBUSY;goto retained;}
 {size_t remaining=0;for(size_t i=0;i<r->capacity;i++)if(r->slots[i].stream||r->slots[i].voice)++remaining;
  if(remaining==1&&r->installed)uninstall(r);}
 ++slot->operations;
 {struct ssx3_native_strm_retirement child={0};error=ssx3_native_music_stream_close_continue(&slot->stream,result,&child,join_io);
  --slot->operations;
  if(child.operation_error&&!slot->retirement_operation_error)slot->retirement_operation_error=child.operation_error;
  if(child.cleanup_error&&!slot->retirement_error)slot->retirement_error=child.cleanup_error;
  if(!child.completed){out.pending_io=child.pending_io;goto retained;}
 }
 out.operation_error=slot->retirement_operation_error;out.cleanup_error=slot->retirement_error;
 memset(slot,0,sizeof(*slot));out.retired=1;goto done;
retained:out.operation_error=slot->retirement_operation_error;out.cleanup_error=slot->retirement_error;
done:
 {int unlock=ssx3_native_audio_actor_unlock(r->actor);
  if(unlock){if(!out.cleanup_error)out.cleanup_error=unlock;if(!out.retired&&!out.absent&&!slot->retirement_error)slot->retirement_error=unlock;}
  if(out.operation_error||out.cleanup_error||(error&&error!=EBUSY&&error!=EAGAIN))out.pending_io=0;
  out.native_error=(out.retired||out.absent)?(out.operation_error?out.operation_error:out.cleanup_error):(error?error:unlock);return out;}
}
struct ssx3_audio_stream_remove_result ssx3_audio_stream_remove(struct ssx3_audio_stream_registry *r,int32_t index,struct ssx3_native_file_result *result)
{return remove_attempt(r,index,result,false);}
struct ssx3_audio_stream_remove_result ssx3_audio_stream_remove_join_io(struct ssx3_audio_stream_registry *r,int32_t index,struct ssx3_native_file_result *result)
{return remove_attempt(r,index,result,true);}
int ssx3_audio_stream_registry_shutdown_continue(struct ssx3_audio_stream_registry *r,struct ssx3_native_file_result *result,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};
 if(!r||!r->slots||!result)return EINVAL;
 if(r->shutdown_active)return EBUSY;
 r->shutdown_active=r->shutdown_started=1;int error=0;
 while(r->shutdown_cursor<r->capacity){
  struct ssx3_audio_stream_remove_result removed=ssx3_audio_stream_remove(r,(int32_t)r->shutdown_cursor,result);
  if(removed.operation_error&&!r->shutdown_operation_error)r->shutdown_operation_error=removed.operation_error;
  if(removed.cleanup_error&&!r->shutdown_cleanup_error)r->shutdown_cleanup_error=removed.cleanup_error;
  if(!removed.retired&&!removed.absent){error=removed.native_error?removed.native_error:EBUSY;break;}
  ++r->shutdown_cursor;
 }
 if(r->shutdown_cursor==r->capacity)r->shutdown_complete=1;
 r->shutdown_active=0;out->completed=r->shutdown_complete;
 out->operation_error=r->shutdown_operation_error;out->cleanup_error=r->shutdown_cleanup_error;
 return out->completed?out->cleanup_error:error;
}
int ssx3_audio_stream_registry_shutdown(struct ssx3_audio_stream_registry *r,struct ssx3_native_file_result *result)
{
 struct ssx3_native_strm_retirement out={0};int error=ssx3_audio_stream_registry_shutdown_continue(r,result,&out);
 return out.completed&&out.operation_error?out.operation_error:error;
}
int ssx3_audio_stream_registry_close(struct ssx3_audio_stream_registry *r)
{
 if(!r||!r->slots)return EINVAL;
 for(size_t i=0;i<r->capacity;i++)if(r->slots[i].stream||r->slots[i].voice||r->slots[i].operations)return EBUSY;
 if(r->installed)return EBUSY;
 if(!r->device||r->device->stream_registry!=r)return EINVAL;
 r->device->stream_registry=NULL;free(r->slots);memset(r,0,sizeof(*r));return 0;
}

int ssx3_audio_stream_reset_handoff_error(struct ssx3_audio_stream_registry *r,int32_t index,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};if(!r||!r->slots||index<0||(size_t)index>=r->capacity)return EINVAL;
 int error=ssx3_native_audio_actor_lock(r->actor);if(error)return error;
 struct ssx3_audio_stream_slot *slot=&r->slots[index];
 if(slot->operations||slot->retiring){ssx3_native_audio_actor_unlock(r->actor);return EBUSY;}
 if(slot->reset_pending&&!slot->stream&&!slot->voice){ssx3_native_audio_actor_unlock(r->actor);return ENODATA;}
 struct ssx3_native_music_stream *stream=slot->voice?ssx3_native_music_voice_stream(slot->voice):slot->stream;
 int first=slot->reset_error;struct ssx3_native_strm_retirement child={.completed=1};
 if(slot->reset_pending&&stream)error=ssx3_native_music_stream_reset_handoff_error(stream,&child);
 if(!first)first=child.operation_error;out->operation_error=first;out->cleanup_error=child.cleanup_error;
 if(child.completed){slot->reset_error=0;if(first&&!slot->reset_operation_error)slot->reset_operation_error=first;out->completed=1;}
 int unlock=ssx3_native_audio_actor_unlock(r->actor);if(unlock&&!out->cleanup_error)out->cleanup_error=unlock;
 return error?error:unlock;
}
