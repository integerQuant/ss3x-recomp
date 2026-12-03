#include "native_sound_streams.h"
#include "native_audio_stream_registry.h"
#include "native_music_voice.h"
#include "native_speech_directory.h"
#include "native_renderer_numeric.h"
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

int ssx3_sound_streams_construct(struct ssx3_sound_streams *streams,size_t count)
{
 if(!streams||streams->items||streams->count||!count||count>SIZE_MAX/sizeof *streams->items)return EINVAL;
 streams->count=count;
 streams->items=calloc(count,sizeof *streams->items);
 return streams->items?0:ENOMEM;
}

struct ssx3_sound_stream {
 struct ssx3_audio_stream_registry *registry;
 void *workspace;size_t workspace_bytes;
 int32_t game_handle,retained_slot;
 int8_t base_volume;
 float *live_volume;
 int32_t watchdog;
 int32_t pending_update_volume;unsigned pending_update_volume_valid;
 unsigned monitor_loans,live_loans,closing,retired,close_active;
 char *bigfile;
 struct ssx3_speech_directory directory;
};
int ssx3_sound_streams_open_speech(struct ssx3_sound_streams *streams,size_t index,struct ssx3_audio_stream_registry *registry,const struct ssx3_audio_event_request *event,int8_t base_volume,float *live_volume,size_t extra)
{
 if(!streams||!streams->items||index>=streams->count||streams->items[index]||!registry||!event)return EINVAL;
 /* 18F770(8,300) = 193BA0(300) + 8*40 + 0x138 +
  * 177A20(10,1,1); 196AD0 returns zero. */
 const size_t metadata=(0x9cu+300u*32u)+8u*40u+0x138u+(10u*0x124u+0x220u+12u);
 if(extra>SIZE_MAX-metadata)return EOVERFLOW;
 struct ssx3_sound_stream *stream=calloc(1,sizeof *stream);if(!stream)return ENOMEM;
 stream->registry=registry;stream->retained_slot=-1;stream->game_handle=-9;
 stream->base_volume=base_volume;stream->live_volume=live_volume;
 streams->items[index]=stream;stream->workspace_bytes=extra+metadata;
 stream->workspace=malloc(stream->workspace_bytes);if(!stream->workspace)return ENOMEM;
 struct ssx3_audio_stream_result result=ssx3_audio_stream_create(registry,event,8,300,stream->workspace,stream->workspace_bytes);
 stream->game_handle=result.game_handle;stream->retained_slot=result.retained_slot;
 if(result.native_error)return result.native_error;
 /* 11B5E0 stores the signed game result even when it is negative. */
 return 0;
}
int ssx3_sound_streams_set_bigfile(struct ssx3_sound_streams *streams,size_t index,const char *path,const int *live_priority)
{
 if(!streams||!streams->items||index>=streams->count||!streams->items[index]||!path||!live_priority)return EINVAL;
 struct ssx3_sound_stream *stream=streams->items[index];
 if(stream->bigfile||stream->directory.channel)return EBUSY;
 uint32_t size=0;struct ssx3_native_file_result result={0};
 if(!ssx3_native_file_path_info(stream->registry->files,NULL,path,&size,&result)){
  if(result.status==SSX3_NATIVE_FILE_NOT_FOUND)return 0;
  return result.native_error?result.native_error:EIO;
 }
 size_t length=strlen(path);if(length>=100)return ENAMETOOLONG;
 stream->bigfile=malloc(length+1);if(!stream->bigfile)return ENOMEM;
 memcpy(stream->bigfile,path,length+1);
 return ssx3_speech_directory_open(&stream->directory,stream->registry->files,stream->bigfile,*live_priority);
}
int ssx3_sound_streams_queue_sample(struct ssx3_sound_streams *streams,size_t index,const char *path,int32_t offset,int32_t prebuffer,struct ssx3_audio_stream_queue_result *out)
{
 if(!streams||!streams->items||index>=streams->count||!streams->items[index]||!path||!out)return EINVAL;
 *out=(struct ssx3_audio_stream_queue_result){.game_result=-1,.retained_handle=-1};
 struct ssx3_sound_stream *stream=streams->items[index];const char *source=path;int32_t actual_offset=offset;
 if(stream->bigfile){
  const struct ssx3_speech_directory_entry *entry=ssx3_speech_directory_find(&stream->directory,path);
  /* 177010 writes a zero offset when no entry matches; 11B000 ignores its
   * return and still sends the actual archive path to 18FD60. */
  uint32_t sum=(entry?entry->offset:0u)+(uint32_t)offset;memcpy(&actual_offset,&sum,sizeof sum);source=stream->bigfile;
 }
 *out=ssx3_audio_stream_queue(stream->registry,stream->game_handle,source,actual_offset,prebuffer);
 return out->native_error;
}
int ssx3_sound_streams_query(struct ssx3_sound_streams *streams,size_t index,struct ssx3_audio_stream_query_result *out)
{
 if(!streams||!streams->items||index>=streams->count||!out)return EINVAL;
 memset(out,0,sizeof *out);struct ssx3_sound_stream *stream=streams->items[index];
 if(!stream)return 0;
 *out=ssx3_audio_stream_query(stream->registry,stream->game_handle);return out->native_error;
}
int ssx3_sound_streams_first_track_query(struct ssx3_sound_streams *streams,size_t index,struct ssx3_audio_track_query_result *out)
{
 if(!out)return EINVAL;struct ssx3_audio_stream_query_result query;
 int error=ssx3_sound_streams_query(streams,index,&query);if(error)return error;
 memset(out,0,sizeof *out);struct ssx3_sound_stream *stream=streams->items[index];if(!stream)return 0;
 /* 11AE00 performs two separate actor-locked operations and consumes the
  * first handle even when the source stream query declines. */
 *out=ssx3_audio_stream_track_query(stream->registry,(int32_t)query.first_track_handle);
 return out->native_error;
}
int ssx3_sound_streams_track_query(struct ssx3_sound_streams *streams,size_t index,int32_t handle,struct ssx3_audio_track_query_result *out)
{
 if(!streams||!streams->items||index>=streams->count||!streams->items[index]||!out)return EINVAL;
 *out=ssx3_audio_stream_track_query(streams->items[index]->registry,handle);return out->native_error;
}
int ssx3_sound_stream_retain_slot(struct ssx3_sound_streams *streams,size_t index,struct ssx3_sound_stream **out)
{
 if(!streams||!streams->items||index>=streams->count||!streams->items[index]||!out)return EINVAL;
 struct ssx3_sound_stream *stream=streams->items[index];if(stream->monitor_loans==UINT_MAX)return EOVERFLOW;
 ++stream->monitor_loans;*out=stream;return 0;
}
int ssx3_sound_stream_retain_live_slot(struct ssx3_sound_streams *streams,size_t index,struct ssx3_sound_stream **out)
{
 if(!streams||!streams->items||index>=streams->count||!streams->items[index]||!out)return EINVAL;
 struct ssx3_sound_stream *stream=streams->items[index];
 if(stream->closing||stream->retired)return EBUSY;
 if(stream->live_loans==UINT_MAX)return EOVERFLOW;
 ++stream->live_loans;*out=stream;return 0;
}
void ssx3_sound_stream_release_live(struct ssx3_sound_stream *stream)
{if(stream&&stream->live_loans)--stream->live_loans;}
int ssx3_sound_streams_live_gain(struct ssx3_sound_streams *o,size_t index,struct ssx3_native_music_voice_gain_snapshot *gain)
{
 if(!o||!o->items||index>=o->count||!o->items[index]||!gain)return EINVAL;
 struct ssx3_sound_stream *s=o->items[index];return ssx3_audio_stream_live_gain(s->registry,s->game_handle,gain);
}
int ssx3_sound_stream_query(struct ssx3_sound_stream *stream,struct ssx3_audio_stream_query_result *out)
{
 if(!stream||!out||stream->retired)return EINVAL;
 *out=ssx3_audio_stream_query(stream->registry,stream->game_handle);return out->native_error;
}
int ssx3_sound_stream_first_track_query(struct ssx3_sound_stream *stream,struct ssx3_audio_track_query_result *out)
{
 if(!stream||!out)return EINVAL;struct ssx3_audio_stream_query_result query;
 int error=ssx3_sound_stream_query(stream,&query);if(error)return error;
 *out=ssx3_audio_stream_track_query(stream->registry,(int32_t)query.first_track_handle);return out->native_error;
}
int ssx3_sound_stream_release_track(struct ssx3_sound_stream *stream,int32_t handle,struct ssx3_audio_stream_mutation_result *out)
{
 if(!stream||!out||stream->retired)return EINVAL;
 *out=ssx3_audio_stream_track_prebuffer(stream->registry,handle,0);return out->native_error;
}
int ssx3_sound_stream_bind_volume(struct ssx3_sound_stream *stream,float *volume)
{if(!stream||stream->retired)return EINVAL;stream->live_volume=volume;return 0;}
void ssx3_sound_stream_release(struct ssx3_sound_stream *stream)
{if(stream&&stream->monitor_loans&&!--stream->monitor_loans&&stream->retired)free(stream);}
int ssx3_sound_stream_track_query(struct ssx3_sound_stream *stream,int32_t handle,struct ssx3_audio_track_query_result *out)
{
 if(!stream||!out)return EINVAL;*out=ssx3_audio_stream_track_query(stream->registry,handle);return out->native_error;
}
int ssx3_sound_stream_set_base_volume(struct ssx3_sound_stream *stream,int32_t volume)
{
 if(!stream||stream->retired)return EINVAL;
 uint8_t bits=(uint8_t)volume;memcpy(&stream->base_volume,&bits,sizeof bits);return 0;
}
int ssx3_sound_stream_set_pan(struct ssx3_sound_stream *stream,int32_t pan,int32_t secondary,struct ssx3_audio_stream_mutation_result *out)
{
 if(!stream||stream->retired||!out)return EINVAL;
 *out=ssx3_audio_stream_set_pan(stream->registry,stream->game_handle,pan,secondary);return out->native_error;
}
int ssx3_sound_stream_set_factor(struct ssx3_sound_stream *stream,int32_t factor,struct ssx3_audio_stream_mutation_result *out)
{
 if(!stream||stream->retired||!out)return EINVAL;
 *out=ssx3_audio_stream_set_factor(stream->registry,stream->game_handle,factor);return out->native_error;
}
int ssx3_sound_stream_reset(struct ssx3_sound_stream *stream,int *completed)
{
 if(completed)*completed=0;
 if(!stream||!completed||stream->retired)return EINVAL;
 /* 11B0C0 ignores the source's signed invalid-handle return. */
 if(stream->game_handle<0){*completed=1;return 0;}
 struct ssx3_audio_stream_reset_result result=ssx3_audio_stream_reset_attempt(stream->registry,stream->game_handle);
 *completed=(int)result.completed;return result.native_error;
}
int ssx3_sound_stream_reset_is_pending(struct ssx3_sound_stream *stream,int *pending)
{
 if(!stream||!pending||stream->retired||!stream->registry)return EINVAL;*pending=0;
 struct ssx3_audio_stream_registry *r=stream->registry;int e=ssx3_native_audio_actor_lock(r->actor);if(e)return e;
 if(stream->game_handle>=0&&(size_t)stream->game_handle<r->capacity)*pending=r->slots[stream->game_handle].reset_pending!=0;
 int unlock=ssx3_native_audio_actor_unlock(r->actor);return unlock;
}
int ssx3_sound_streams_release_track(struct ssx3_sound_streams *streams,size_t index,int32_t handle,struct ssx3_audio_stream_mutation_result *out)
{
 if(!streams||!streams->items||index>=streams->count||!streams->items[index]||!out)return EINVAL;
 *out=ssx3_audio_stream_track_prebuffer(streams->items[index]->registry,handle,0);
 return out->native_error;
}
int ssx3_sound_streams_bind_volume(struct ssx3_sound_streams *streams,size_t index,float *volume)
{
 if(!streams||!streams->items||index>=streams->count)return EINVAL;
 if(streams->items[index])streams->items[index]->live_volume=volume;
 return 0;
}
int ssx3_sound_streams_update(struct ssx3_sound_streams *streams)
{
 if(!streams||!streams->items)return EINVAL;
 /* 11B950 reloads the live slot on each iteration. */
 if(!streams->update_in_progress){streams->update_in_progress=1;streams->update_cursor=0;}
 while(streams->update_cursor<streams->count){
  struct ssx3_sound_stream *stream=streams->items[streams->update_cursor];if(!stream){++streams->update_cursor;continue;}
  if(stream->watchdog>120){
   if(stream->game_handle<0){stream->watchdog=0;++streams->update_cursor;continue;}
   struct ssx3_audio_stream_reset_result result=ssx3_audio_stream_reset_attempt(stream->registry,stream->game_handle);
   if(result.completed){stream->watchdog=0;++streams->update_cursor;}
   if(result.native_error)return result.native_error;
   if(!result.completed)return EBUSY;continue;
  }
  if(!stream->pending_update_volume_valid&&!stream->live_volume){++streams->update_cursor;continue;}
  if(!stream->pending_update_volume_valid){
   float base=ssx3_native_original_i32_f32(stream->base_volume);
   double product=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(base),*stream->live_volume);
   uint32_t bits=ssx3_native_pc24_integer_low_word(product);int32_t value;memcpy(&value,&bits,sizeof value);
   if(value<0)value=0;else if(value>=127)value=127;
   stream->pending_update_volume=value;stream->pending_update_volume_valid=1;
  }
  struct ssx3_audio_stream_mutation_result result=ssx3_audio_stream_set_volume(stream->registry,stream->game_handle,stream->pending_update_volume);
  if(result.completed){stream->pending_update_volume_valid=0;++streams->update_cursor;}
  if(result.native_error)return result.native_error;
  if(!result.completed)return EBUSY;
 }
 streams->update_in_progress=0;streams->update_cursor=0;return 0;
}
/* Caller holds the stream registry's actor across this admission. */
int ssx3_sound_streams_abort_update(struct ssx3_sound_streams *streams)
{
 if(!streams||!streams->items)return EINVAL;
 if(!streams->update_in_progress)return 0;
 if(streams->update_cursor>=streams->count)return EINVAL;
 struct ssx3_sound_stream *stream=streams->items[streams->update_cursor];
 if(stream){
  if(stream->watchdog>120&&stream->game_handle>=0){
   struct ssx3_audio_stream_reset_result r=ssx3_audio_stream_reset_attempt(stream->registry,stream->game_handle);
   if(!r.completed)return r.native_error?r.native_error:EBUSY;
   stream->watchdog=0;if(r.native_error)return r.native_error;
  }
  stream->pending_update_volume_valid=0;
 }
 streams->update_in_progress=0;streams->update_cursor=0;return 0;
}
int ssx3_sound_streams_begin_close_locked(struct ssx3_sound_streams *streams,size_t i,int *timer_wait)
{
 if(timer_wait)*timer_wait=0;
 if(!streams||!streams->items||i>=streams->count)return EINVAL;
 struct ssx3_sound_stream *stream=streams->items[i];if(!stream)return 0;
 if(stream->live_loans){if(timer_wait)*timer_wait=1;return EBUSY;}
 stream->closing=1;return 0;
}
int ssx3_sound_streams_close_one(struct ssx3_sound_streams *streams,size_t i)
{
 if(!streams||!streams->items||i>=streams->count)return EINVAL;
 struct ssx3_sound_stream *stream=streams->items[i];if(!stream)return 0;
 int error=ssx3_native_audio_actor_lock(stream->registry->actor);if(error)return error;
 if(stream->live_loans||stream->close_active){ssx3_native_audio_actor_unlock(stream->registry->actor);return EBUSY;}
 stream->closing=stream->close_active=1;
 error=ssx3_native_audio_actor_unlock(stream->registry->actor);if(error)return error;
 if(stream->retained_slot>=0){
  struct ssx3_native_file_result result={0};
  /*11B770 ->1902A0/178900 keeps Source in destruction until this actual
   * stream's file request retires. Join that worker dependency, not an
   * invented completion or another monitor's outstanding lifetime loan. */
  struct ssx3_audio_stream_remove_result removed=ssx3_audio_stream_remove_join_io(stream->registry,stream->retained_slot,&result);
  if(removed.retired||removed.absent)stream->retained_slot=-1;
  if(removed.native_error)error=removed.native_error;
  else if(stream->retained_slot>=0)error=EBUSY;
 }
 if(!error){free(stream->workspace);stream->workspace=NULL;
  if(stream->directory.channel)error=ssx3_speech_directory_close(&stream->directory);}
 int lock_error=ssx3_native_audio_actor_lock(stream->registry->actor);if(lock_error)return error?error:lock_error;
 stream->close_active=0;
 if(!error){free(stream->bigfile);stream->bigfile=NULL;stream->retired=1;streams->items[i]=NULL;}
 int dispose=!error&&!stream->monitor_loans;
 int unlock=ssx3_native_audio_actor_unlock(stream->registry->actor);
 if(dispose)free(stream);
 return error?error:unlock;
}

int ssx3_sound_streams_close(struct ssx3_sound_streams *streams)
{
 if(!streams)return EINVAL;
 /* 11B770 visits the actual live slots in physical order. */
 if(streams->items)for(size_t i=0;i<streams->count;i++){int error=ssx3_sound_streams_close_one(streams,i);if(error)return error;}
 free(streams->items);streams->items=NULL;streams->count=0;return 0;
}
