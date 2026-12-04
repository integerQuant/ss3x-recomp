#include "native_movie_audio.h"
#include "native_sound_device.h"
#include "native_audio_voice_pool.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

static int32_t signed_bits(uint32_t bits)
{int32_t value;memcpy(&value,&bits,sizeof value);return value;}
int ssx3_native_movie_audio_open(struct ssx3_native_movie_audio **out,
 struct ssx3_audio_stream_registry *registry,struct ssx3_native_strm *strm,unsigned route,
 struct ssx3_native_strm_file_entry *request)
{
 if(!out||*out||!registry||!registry->device||!strm)return EINVAL;
 if(!registry->device->initialized)return ENODEV;
 struct ssx3_native_movie_audio *audio=calloc(1,sizeof *audio);if(!audio)return ENOMEM;
 audio->registry=registry;audio->stream=audio->retained_slot=audio->track=-1;*out=audio;
 struct ssx3_audio_event_request event;ssx3_audio_event_initialize(&event);
 /*17416D constructs one actual track and30 chunks.190F80 attaches to the
  * parent's routed audio STRM rather than allocating another file ring. */
 struct ssx3_audio_stream_result created=ssx3_audio_stream_attach(registry,&event,1,30,strm,route);
 audio->stream=created.game_handle;
 if(created.committed)audio->retained_slot=created.retained_slot;
 if(created.native_error)return created.native_error;
 struct ssx3_audio_stream_queue_result queued=ssx3_audio_stream_queue_existing(registry,audio->stream,request,-1);
 audio->track=queued.committed?queued.retained_handle:queued.game_result;
 if(queued.native_error)return queued.native_error;
 audio->opened=1;return 0;
}
static struct ssx3_audio_stream_mutation_result mutate(struct ssx3_native_movie_audio *audio,
 int kind,int32_t value)
{
 struct ssx3_audio_stream_mutation_result out={0};
 if(!audio||!audio->opened||audio->closing){out.native_error=EINVAL;return out;}
 int32_t handle=kind==1?audio->track:audio->stream;
 if(handle==-1){out.completed=1;return out;}
 struct ssx3_audio_stream_registry *registry=audio->registry;
 int error=ssx3_native_audio_actor_lock(registry->actor);if(error){out.native_error=error;return out;}
 if(kind==0)out=ssx3_audio_stream_set_factor(registry,handle,value);
 else if(kind==1)out=ssx3_audio_stream_track_prebuffer(registry,handle,0);
 else out=ssx3_audio_stream_set_volume(registry,handle,value);
 error=ssx3_native_audio_actor_unlock(registry->actor);if(error&&!out.native_error)out.native_error=error;
 return out;
}
struct ssx3_audio_stream_mutation_result ssx3_native_movie_audio_set_rate(struct ssx3_native_movie_audio *audio,int32_t rate)
{return mutate(audio,0,rate);}
struct ssx3_audio_stream_mutation_result ssx3_native_movie_audio_start(struct ssx3_native_movie_audio *audio)
{return mutate(audio,1,0);}
struct ssx3_audio_stream_mutation_result ssx3_native_movie_audio_set_volume(struct ssx3_native_movie_audio *audio,int32_t volume)
{return mutate(audio,2,volume);}
int ssx3_native_movie_audio_drained(struct ssx3_native_movie_audio *audio,int *drained)
{
 if(!audio||!audio->opened||audio->closing||!drained)return EINVAL;
 struct ssx3_audio_stream_registry *registry=audio->registry;
 int error=ssx3_native_audio_actor_lock(registry->actor);if(error)return error;
 struct ssx3_audio_stream_query_result stream=ssx3_audio_stream_query(registry,audio->stream);
 struct ssx3_audio_track_query_result track={0};int result=0;
 error=stream.native_error;
 if(!error&&stream.game_result>=0){
  track=ssx3_audio_stream_track_query(registry,signed_bits(stream.first_track_handle));
  error=track.native_error;
  if(!error&&track.game_result>=0)result=track.remaining_ms==0;
 }
 int unlock=ssx3_native_audio_actor_unlock(registry->actor);
 if(error||unlock)return error?error:unlock;
 *drained=result;return 0;
}
int ssx3_native_movie_audio_close_continue(struct ssx3_native_movie_audio **owner,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};if(!owner||!*owner)return EINVAL;
 struct ssx3_native_movie_audio *audio=*owner;audio->closing=1;int error=0;
 if(audio->retained_slot>=0){struct ssx3_native_file_result file={0};
  struct ssx3_audio_stream_remove_result removed=ssx3_audio_stream_remove(audio->registry,audio->retained_slot,&file);
  if(removed.operation_error&&!audio->operation_error)audio->operation_error=removed.operation_error;
  if(removed.cleanup_error&&!audio->cleanup_error)audio->cleanup_error=removed.cleanup_error;
  if(removed.retired||removed.absent)audio->retained_slot=-1;
  else error=removed.native_error?removed.native_error:EBUSY;
 }
 out->operation_error=audio->operation_error;out->cleanup_error=audio->cleanup_error;
 if(audio->retained_slot>=0)return error;
 out->completed=1;free(audio);*owner=NULL;return out->cleanup_error;
}
int ssx3_native_movie_audio_close(struct ssx3_native_movie_audio **owner)
{
 struct ssx3_native_strm_retirement out={0};return ssx3_native_movie_audio_close_continue(owner,&out);
}
