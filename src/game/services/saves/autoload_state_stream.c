#include "services/saves/autoload_state_stream.h"
#include "frontend/startup/owner.h"
#include "services/saves/game_save_restore.h"
#include "services/game/game_services.h"
#include "replay/replay_file.h"
#include <errno.h>

static int commit_prefix(struct ssx3_autoload_state_stream *stream)
{
 if(!stream->committed&&stream->delivered>=SSX3_GAME_SAVE_STATE_BYTES){
  int accepted=0,error=0;
  if(!ssx3_game_services_restore_state(stream->process->services,
     &stream->process->frontend_rules,stream->bytes,SSX3_GAME_SAVE_STATE_BYTES,&accepted,&error)){
   stream->callback_error=error?error:EIO;return stream->callback_error;
  }
  if(!accepted){
   if(!ssx3_game_services_state_buffer_decline(stream->process->services,&error)){
    stream->callback_error=error?error:EIO;return stream->callback_error;
   }
   stream->crc_declined=1;return EBADMSG;
  }
  stream->process->profile_reset_pending=1;
  stream->committed=1;
 }
 return 0;
}
/* The provider delivers actual completed ranges on Source before continuing
 * its read. 763E0 commits the leading record as soon as it is available. */
static int consume_range(void *context,size_t offset,const void *bytes,size_t length)
{
 struct ssx3_autoload_state_stream *stream=context;
 if(!stream||stream->active!=1||offset>stream->capacity||offset!=stream->delivered||
    bytes!=stream->bytes+offset||length>stream->capacity-offset)return EINVAL;
 stream->last_range=length;stream->range_ready=1;
 stream->delivered+=length;
 int delivery=ssx3_game_services_state_buffer_delivered(stream->process->services,stream->delivered);if(delivery){stream->callback_error=delivery;return delivery;}
 return stream->capacity==SSX3_REPLAY_LEGACY_BYTES&&!ssx3_native_save_device_local(stream->device)?commit_prefix(stream):0;
}
int ssx3_autoload_state_stream_begin(struct ssx3_autoload_state_stream *stream,
 struct ssx3_native_first_state_process *process,struct ssx3_native_save_device *device,
 const uint16_t *name,size_t capacity,int *error)
{
 if(!error)return 0;*error=0;
 if(!stream||stream->active||!process||!process->services||!device||!name||!ssx3_replay_payload_valid(capacity)){*error=EINVAL;return 0;}
 *stream=(struct ssx3_autoload_state_stream){.process=process,.device=device,.capacity=capacity};
 if(!ssx3_game_services_state_buffer_open(process->services,capacity,&stream->bytes,error)){
  if(*error==ENOMEM)stream->branch_admitted=1;
  return 0;
 }
 stream->branch_admitted=1;
 stream->active=1;
 int e=ssx3_native_save_device_set_read_progress(device,consume_range,stream);
 if(!e)e=ssx3_native_save_device_begin_data(device,name,SSX3_SAVE_LOAD_DATA,
  stream->signature,stream->bytes,stream->capacity,NULL,NULL);
 if(e){int ignored=0;ssx3_native_save_device_set_read_progress(device,NULL,NULL);
  ssx3_game_services_state_buffer_release(process->services,capacity!=SSX3_REPLAY_LEGACY_BYTES,&ignored);
  *stream=(struct ssx3_autoload_state_stream){.branch_admitted=1};*error=e;return 0;}
 stream->pending_admission=SSX3_GAME_SAVE_STATE_BYTES;
 e=ssx3_native_save_device_admit_read(device,stream->pending_admission);
 if(e==EPIPE){stream->pending_admission=0;return 1;}
 if(e){*error=e;return 0;}
 stream->requested=stream->pending_admission;stream->pending_admission=0;
 return 1;
}
int ssx3_autoload_state_stream_poll(struct ssx3_autoload_state_stream *stream,int *done,
 struct ssx3_native_save_result *result,int *error)
{
 if(!error)return 0;*error=0;
 if(!stream||stream->active!=1||!done||!result){*error=EINVAL;return 0;}
 if(stream->pending_admission){
  int e=ssx3_native_save_device_admit_read(stream->device,stream->pending_admission);
  if(e==EPIPE)stream->pending_admission=0;
  else {if(e){*error=e;return 0;}
   stream->requested=stream->pending_admission;stream->pending_admission=0;*done=0;return 1;}
 }
 int e=ssx3_native_save_device_poll(stream->device,done,result);
 if(e){*error=e;return 0;}
 if(stream->range_ready){
  stream->range_ready=0;
  if(!stream->callback_error&&!stream->crc_declined&&stream->last_range==stream->requested&&stream->delivered<stream->capacity){
   size_t remaining=stream->capacity-stream->delivered;
   size_t chunk=stream->capacity==SSX3_REPLAY_LEGACY_BYTES&&!ssx3_native_save_device_local(stream->device)?0x4000u:0x10000u;
   stream->pending_admission=remaining<chunk?remaining:chunk;
   e=ssx3_native_save_device_admit_read(stream->device,stream->pending_admission);
   if(e==EPIPE)stream->pending_admission=0;
   else {if(e){*error=e;return 0;}
    stream->requested=stream->pending_admission;stream->pending_admission=0;}
  }
 }
 if(*done)stream->complete=1;return 1;
}
static int stream_retire_wait(struct ssx3_autoload_state_stream *stream,struct ssx3_native_save_retirement *out,int error,int cleanup)
{
 if(cleanup&&error!=EBUSY&&error!=EAGAIN&&error&&!stream->retirement.cleanup_error)stream->retirement.cleanup_error=error;
 *out=stream->retirement;return error?error:EBUSY;
}
int ssx3_autoload_state_stream_retire_continue(struct ssx3_autoload_state_stream *stream,
 int discard_if_cancelled,struct ssx3_native_save_result *result,struct ssx3_native_save_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_save_retirement){0};
 if(!stream||!stream->active||!result)return EINVAL;
 if(stream->callback_error&&!stream->retirement.operation_error)stream->retirement.operation_error=stream->callback_error;
 if(stream->active==1&&!stream->complete&&!stream->cancel_requested)return stream_retire_wait(stream,out,EBUSY,0);
 if(stream->active==1){struct ssx3_native_save_retirement child={0};
  int e=ssx3_native_save_device_retire_continue(stream->device,&stream->retired_result,&child);
  if(child.operation_error&&!stream->retirement.operation_error)stream->retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!stream->retirement.cleanup_error)stream->retirement.cleanup_error=child.cleanup_error;
  if(!child.completed)return stream_retire_wait(stream,out,e,0);stream->active=2;
 }
 *result=stream->retired_result;
 int e=ssx3_native_save_device_set_read_progress(stream->device,NULL,NULL);
 if(e)return stream_retire_wait(stream,out,e,1);
 int extended=stream->capacity!=SSX3_REPLAY_LEGACY_BYTES;
 int verify_first=extended||ssx3_native_save_device_local(stream->device);
 if(verify_first&&!stream->committed&&!stream->crc_declined&&!stream->callback_error&&
    !result->native_error&&!result->progress_error&&!result->short_io&&!result->consumer_cancelled&&
    result->signature_checked&&result->signature_valid){
  if(!stream->complete||stream->cancel_requested)e=ECANCELED;
  else if(stream->delivered!=stream->capacity||result->payload_bytes!=stream->capacity)e=EILSEQ;
  else if(extended)e=ssx3_native_replay_file_admit_extended(stream->bytes,stream->capacity);
  if(!e)e=commit_prefix(stream);
  if(e){
   stream->callback_error=stream->retired_result.progress_error=result->progress_error=e;
   if(!stream->retirement.operation_error)stream->retirement.operation_error=e;
  }
 }
 int release_error=0;
 if(!ssx3_game_services_state_buffer_release(stream->process->services,
    (discard_if_cancelled&&result->consumer_cancelled)||stream->crc_declined||(verify_first&&!stream->committed),&release_error))return stream_retire_wait(stream,out,release_error?release_error:EIO,1);
 *out=stream->retirement;out->completed=1;stream->active=0;stream->retirement=(struct ssx3_native_save_retirement){0};return out->cleanup_error;
}
int ssx3_autoload_state_stream_retire(struct ssx3_autoload_state_stream *stream,
 int discard_if_cancelled,struct ssx3_native_save_result *result,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_native_save_retirement out={0};
 int e=ssx3_autoload_state_stream_retire_continue(stream,discard_if_cancelled,result,&out);*error=e;return out.completed&&!e;
}
int ssx3_autoload_state_stream_cancel_continue(struct ssx3_autoload_state_stream *stream,int *accepted,struct ssx3_native_save_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_save_retirement){0};
 if(!stream||stream->active!=1||!accepted)return EINVAL;*accepted=0;
 if(stream->callback_error&&!stream->retirement.operation_error)stream->retirement.operation_error=stream->callback_error;
 struct ssx3_native_save_retirement child={0};int e=ssx3_native_save_device_cancel_continue(stream->device,accepted,&child);
 if(child.operation_error&&!stream->retirement.operation_error)stream->retirement.operation_error=child.operation_error;
 if(child.cleanup_error&&!stream->retirement.cleanup_error)stream->retirement.cleanup_error=child.cleanup_error;
 if(child.completed)stream->cancel_requested=1;*out=stream->retirement;out->completed=child.completed;
 return out->completed?out->cleanup_error:e?e:EBUSY;
}
int ssx3_autoload_state_stream_cancel(struct ssx3_autoload_state_stream *stream,int *accepted,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_native_save_retirement out={0};
 int e=ssx3_autoload_state_stream_cancel_continue(stream,accepted,&out);*error=e;return out.completed&&!e;
}
