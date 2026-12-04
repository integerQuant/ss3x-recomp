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
 int close_operation_error,close_error;
 char *bigfile;
 struct ssx3_speech_directory directory;
};
int ssx3_sound_streams_open_speech(struct ssx3_sound_streams *streams,size_t index,struct ssx3_audio_stream_registry *registry,const struct ssx3_audio_event_request *event,int8_t base_volume,float *live_volume,size_t extra)
{
 if(!streams||!streams->items||index>=streams->count||streams->items[index]||!registry||!event)return EINVAL;
 if(streams->close_started)return EBUSY;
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
 if(stream->closing||streams->close_started)return EBUSY;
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
 struct ssx3_sound_stream *stream=streams->items[index];if(stream->closing||streams->close_started)return EBUSY;const char *source=path;int32_t actual_offset=offset;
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
 if(!stream)return 0;if(stream->closing)return EBUSY;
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
 if(streams->items[index]->closing)return EBUSY;
 *out=ssx3_audio_stream_track_query(streams->items[index]->registry,handle);return out->native_error;
}
int ssx3_sound_stream_retain_slot(struct ssx3_sound_streams *streams,size_t index,struct ssx3_sound_stream **out)
{
 if(!streams||!streams->items||index>=streams->count||!streams->items[index]||!out)return EINVAL;
 struct ssx3_sound_stream *stream=streams->items[index];if(stream->closing||streams->close_started)return EBUSY;if(stream->monitor_loans==UINT_MAX)return EOVERFLOW;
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
 struct ssx3_sound_stream *s=o->items[index];if(s->closing)return EBUSY;return ssx3_audio_stream_live_gain(s->registry,s->game_handle,gain);
}
int ssx3_sound_stream_query(struct ssx3_sound_stream *stream,struct ssx3_audio_stream_query_result *out)
{
 if(!stream||!out||stream->retired)return EINVAL;if(stream->closing)return EBUSY;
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
 if(!stream||!out||stream->retired)return EINVAL;if(stream->closing)return EBUSY;
 *out=ssx3_audio_stream_track_prebuffer(stream->registry,handle,0);return out->native_error;
}
int ssx3_sound_stream_bind_volume(struct ssx3_sound_stream *stream,float *volume)
{if(!stream||stream->retired)return EINVAL;if(stream->closing)return EBUSY;stream->live_volume=volume;return 0;}
void ssx3_sound_stream_release(struct ssx3_sound_stream *stream)
{if(stream&&stream->monitor_loans&&!--stream->monitor_loans&&stream->retired)free(stream);}
int ssx3_sound_stream_track_query(struct ssx3_sound_stream *stream,int32_t handle,struct ssx3_audio_track_query_result *out)
{
 if(!stream||!out||stream->retired)return EINVAL;if(stream->closing)return EBUSY;*out=ssx3_audio_stream_track_query(stream->registry,handle);return out->native_error;
}
int ssx3_sound_stream_set_base_volume(struct ssx3_sound_stream *stream,int32_t volume)
{
 if(!stream||stream->retired)return EINVAL;if(stream->closing)return EBUSY;
 uint8_t bits=(uint8_t)volume;memcpy(&stream->base_volume,&bits,sizeof bits);return 0;
}
int ssx3_sound_stream_set_pan(struct ssx3_sound_stream *stream,int32_t pan,int32_t secondary,struct ssx3_audio_stream_mutation_result *out)
{
 if(!stream||stream->retired||!out)return EINVAL;if(stream->closing)return EBUSY;
 *out=ssx3_audio_stream_set_pan(stream->registry,stream->game_handle,pan,secondary);return out->native_error;
}
int ssx3_sound_stream_set_factor(struct ssx3_sound_stream *stream,int32_t factor,struct ssx3_audio_stream_mutation_result *out)
{
 if(!stream||stream->retired||!out)return EINVAL;if(stream->closing)return EBUSY;
 *out=ssx3_audio_stream_set_factor(stream->registry,stream->game_handle,factor);return out->native_error;
}
int ssx3_sound_stream_reset_continue(struct ssx3_sound_stream *stream,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};
 if(!stream)return EINVAL;
 if(stream->retired||stream->retained_slot<0){out->completed=1;out->operation_error=stream->close_operation_error;out->cleanup_error=stream->close_error;return out->cleanup_error;}
 if(stream->game_handle<0){out->completed=1;return 0;}
 struct ssx3_audio_stream_reset_result result=ssx3_audio_stream_reset_attempt(stream->registry,stream->game_handle);
 out->completed=result.completed;out->pending_io=result.pending_io;out->operation_error=result.operation_error;out->cleanup_error=result.cleanup_error;
 return out->completed?out->cleanup_error:result.native_error;
}
int ssx3_sound_stream_reset(struct ssx3_sound_stream *stream,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_native_strm_retirement out={0};
 int error=ssx3_sound_stream_reset_continue(stream,&out);*completed=out.completed;
 return out.completed&&out.operation_error?out.operation_error:error;
}
int ssx3_sound_stream_reset_is_pending(struct ssx3_sound_stream *stream,int *pending)
{
 if(!stream||!pending||!stream->registry)return EINVAL;*pending=0;if(stream->retired||stream->retained_slot<0)return 0;
 struct ssx3_audio_stream_registry *r=stream->registry;int e=ssx3_native_audio_actor_lock(r->actor);if(e)return e;
 if(stream->game_handle>=0&&(size_t)stream->game_handle<r->capacity)*pending=r->slots[stream->game_handle].reset_pending!=0;
 int unlock=ssx3_native_audio_actor_unlock(r->actor);return unlock;
}
int ssx3_sound_streams_release_track(struct ssx3_sound_streams *streams,size_t index,int32_t handle,struct ssx3_audio_stream_mutation_result *out)
{
 if(!streams||!streams->items||index>=streams->count||!streams->items[index]||!out)return EINVAL;
 if(streams->items[index]->closing)return EBUSY;
 *out=ssx3_audio_stream_track_prebuffer(streams->items[index]->registry,handle,0);
 return out->native_error;
}
int ssx3_sound_streams_bind_volume(struct ssx3_sound_streams *streams,size_t index,float *volume)
{
 if(!streams||!streams->items||index>=streams->count)return EINVAL;
 if(streams->items[index])streams->items[index]->live_volume=volume;
 return 0;
}
static int update_result(struct ssx3_sound_streams *streams,struct ssx3_native_strm_retirement *out,int error)
{streams->update_running=0;out->operation_error=streams->update_error;return streams->update_error?streams->update_error:error;}
int ssx3_sound_streams_update_continue(struct ssx3_sound_streams *streams,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};if(!streams||!streams->items)return EINVAL;
 out->operation_error=streams->update_error;
 if(streams->close_started||streams->update_running||streams->update_aborting)return EBUSY;
 if(streams->update_error)return streams->update_error;streams->update_running=1;
 if(!streams->update_in_progress){streams->update_in_progress=1;streams->update_cursor=0;}
 while(streams->update_cursor<streams->count){
  struct ssx3_sound_stream *stream=streams->items[streams->update_cursor];if(!stream){++streams->update_cursor;continue;}
  if(stream->watchdog>120){
   if(stream->game_handle<0){stream->watchdog=0;++streams->update_cursor;continue;}
   struct ssx3_audio_stream_reset_result result=ssx3_audio_stream_reset_attempt(stream->registry,stream->game_handle);
   if(result.admitted)streams->update_reset_active=1;
   if(result.operation_error&&!streams->update_error)streams->update_error=result.operation_error;
   if(result.cleanup_error&&!streams->update_error)streams->update_error=result.cleanup_error;
   if(result.completed){stream->watchdog=0;streams->update_reset_active=0;++streams->update_cursor;
    if(result.native_error&&!streams->update_error)streams->update_error=result.native_error;}
   if(streams->update_error||result.native_error)return update_result(streams,out,result.native_error);
   if(!result.completed)return update_result(streams,out,EBUSY);continue;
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
  if(result.completed){stream->pending_update_volume_valid=0;++streams->update_cursor;
   if(result.native_error&&!streams->update_error)streams->update_error=result.native_error;}
  if(streams->update_error||result.native_error)return update_result(streams,out,result.native_error);
  if(!result.completed)return update_result(streams,out,EBUSY);
 }
 streams->update_in_progress=0;streams->update_cursor=0;out->completed=1;return update_result(streams,out,0);
}
int ssx3_sound_streams_update(struct ssx3_sound_streams *streams)
{struct ssx3_native_strm_retirement out={0};return ssx3_sound_streams_update_continue(streams,&out);}
int ssx3_sound_streams_abort_update_continue(struct ssx3_sound_streams *streams,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};if(!streams||!streams->items)return EINVAL;
 out->operation_error=streams->update_error;out->cleanup_error=streams->update_abort_error;
 if(streams->update_running)return EBUSY;
 if(streams->update_cursor>streams->count)return EINVAL;
 struct ssx3_sound_stream *stream=streams->update_in_progress&&streams->update_cursor<streams->count?streams->items[streams->update_cursor]:NULL;
 int error=0;
 if(stream&&streams->update_reset_active){
  if(!streams->update_aborting){struct ssx3_native_strm_retirement child={0};
   error=ssx3_audio_stream_reset_handoff_error(stream->registry,stream->game_handle,&child);
   if(child.operation_error&&!streams->update_error)streams->update_error=child.operation_error;
   if(child.cleanup_error&&!streams->update_abort_error)streams->update_abort_error=child.cleanup_error;
   if(!child.completed)goto pending;streams->update_aborting=1;}
  struct ssx3_native_strm_retirement child={0};error=ssx3_sound_stream_reset_continue(stream,&child);
  if(child.operation_error&&!streams->update_error)streams->update_error=child.operation_error;
  if(child.cleanup_error&&!streams->update_abort_error)streams->update_abort_error=child.cleanup_error;
  if(!child.completed)goto pending;stream->watchdog=0;streams->update_reset_active=0;
 }
 if(stream)stream->pending_update_volume_valid=0;
 streams->update_in_progress=0;streams->update_cursor=0;streams->update_aborting=streams->update_reset_active=0;
 out->operation_error=streams->update_error;out->cleanup_error=streams->update_abort_error;out->completed=1;
 streams->update_error=streams->update_abort_error=0;return out->cleanup_error;
pending:
 out->operation_error=streams->update_error;out->cleanup_error=streams->update_abort_error;return error?error:EBUSY;
}
int ssx3_sound_streams_abort_update(struct ssx3_sound_streams *streams)
{
 struct ssx3_native_strm_retirement out={0};int error=ssx3_sound_streams_abort_update_continue(streams,&out);
 return out.completed&&out.operation_error?out.operation_error:error;
}
int ssx3_sound_streams_begin_close_locked(struct ssx3_sound_streams *streams,size_t i,int *timer_wait)
{
 if(timer_wait)*timer_wait=0;
 if(!streams||!streams->items||i>=streams->count)return EINVAL;
 struct ssx3_sound_stream *stream=streams->items[i];if(!stream)return 0;
 if(stream->live_loans){if(timer_wait)*timer_wait=1;return EBUSY;}
 stream->closing=1;return 0;
}
int ssx3_sound_streams_close_one_continue(struct ssx3_sound_streams *streams,size_t i,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};
 if(!streams||!streams->items||i>=streams->count)return EINVAL;if(streams->update_running)return EBUSY;
 struct ssx3_sound_stream *stream=streams->items[i];if(!stream){out->completed=1;return 0;}
 int error=ssx3_native_audio_actor_lock(stream->registry->actor);if(error)return error;
 if(stream->live_loans||stream->close_active){int unlock=ssx3_native_audio_actor_unlock(stream->registry->actor);return unlock?unlock:EBUSY;}
 stream->closing=stream->close_active=1;
 error=ssx3_native_audio_actor_unlock(stream->registry->actor);
 if(error){stream->close_active=0;return error;}
 if(stream->retained_slot>=0){
  struct ssx3_native_file_result result={0};
  struct ssx3_audio_stream_remove_result removed=ssx3_audio_stream_remove_join_io(stream->registry,stream->retained_slot,&result);
  if(removed.operation_error&&!stream->close_operation_error)stream->close_operation_error=removed.operation_error;
  if(removed.cleanup_error&&!stream->close_error)stream->close_error=removed.cleanup_error;
  if(removed.retired||removed.absent)stream->retained_slot=-1;
  else {error=removed.native_error?removed.native_error:EBUSY;goto pending;}
 }
 free(stream->workspace);stream->workspace=NULL;
 if(stream->directory.channel){struct ssx3_native_strm_retirement child={0};error=ssx3_speech_directory_close_continue(&stream->directory,&child);
  if(child.operation_error&&!stream->close_operation_error)stream->close_operation_error=child.operation_error;
  if(child.cleanup_error&&!stream->close_error)stream->close_error=child.cleanup_error;if(!child.completed)goto pending;}
 error=ssx3_native_audio_actor_lock(stream->registry->actor);if(error)goto pending;
 free(stream->bigfile);stream->bigfile=NULL;stream->retired=1;stream->close_active=0;streams->items[i]=NULL;
 out->operation_error=stream->close_operation_error;out->cleanup_error=stream->close_error;out->completed=1;
 {int dispose=!stream->monitor_loans;int unlock=ssx3_native_audio_actor_unlock(stream->registry->actor);
  if(unlock&&!out->cleanup_error)out->cleanup_error=unlock;if(dispose)free(stream);return out->cleanup_error;}
pending:
 stream->close_active=0;out->operation_error=stream->close_operation_error;out->cleanup_error=stream->close_error;return error?error:EBUSY;
}
int ssx3_sound_streams_close_one(struct ssx3_sound_streams *streams,size_t i)
{
 struct ssx3_native_strm_retirement out={0};int error=ssx3_sound_streams_close_one_continue(streams,i,&out);
 return out.completed&&out.operation_error?out.operation_error:error;
}
int ssx3_sound_streams_close_continue(struct ssx3_sound_streams *streams,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};if(!streams)return EINVAL;
 if(streams->close_active||streams->update_running)return EBUSY;streams->close_active=streams->close_started=1;int error=0;
 if(streams->update_in_progress){struct ssx3_native_strm_retirement child={0};error=ssx3_sound_streams_abort_update_continue(streams,&child);
  if(child.operation_error&&!streams->close_operation_error)streams->close_operation_error=child.operation_error;
  if(child.cleanup_error&&!streams->close_error)streams->close_error=child.cleanup_error;if(!child.completed)goto pending;}
 if(streams->items)while(streams->close_cursor<streams->count){struct ssx3_native_strm_retirement child={0};
  error=ssx3_sound_streams_close_one_continue(streams,streams->close_cursor,&child);
  if(child.operation_error&&!streams->close_operation_error)streams->close_operation_error=child.operation_error;
  if(child.cleanup_error&&!streams->close_error)streams->close_error=child.cleanup_error;if(!child.completed)goto pending;
  ++streams->close_cursor;
 }
 free(streams->items);streams->items=NULL;streams->count=0;out->completed=1;
pending:
 streams->close_active=0;out->operation_error=streams->close_operation_error;out->cleanup_error=streams->close_error;
 if(out->completed){streams->close_started=0;streams->close_cursor=0;streams->close_operation_error=streams->close_error=0;return out->cleanup_error;}
 return error?error:EBUSY;
}
int ssx3_sound_streams_close(struct ssx3_sound_streams *streams)
{
 struct ssx3_native_strm_retirement out={0};int error=ssx3_sound_streams_close_continue(streams,&out);
 return out.completed&&out.operation_error?out.operation_error:error;
}
