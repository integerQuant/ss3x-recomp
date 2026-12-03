#include "native_autoload_state_stream.h"
#include "native_first_state_owner.h"
#include "native_game_save_restore.h"
#include "native_game_services.h"
#include <errno.h>

/* The provider delivers actual completed ranges on Source before continuing
 * its read. 763E0 commits the leading record as soon as it is available. */
static int consume_range(void *context,size_t offset,const void *bytes,size_t length)
{
 struct ssx3_autoload_state_stream *stream=context;
 if(!stream||stream->active!=1||offset>0x80000u||offset!=stream->delivered||
    bytes!=stream->bytes+offset||length>0x80000u-offset)return EINVAL;
 stream->last_range=length;stream->range_ready=1;
 stream->delivered+=length;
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
  stream->committed=1;
 }
 return 0;
}
int ssx3_autoload_state_stream_begin(struct ssx3_autoload_state_stream *stream,
 struct ssx3_native_first_state_process *process,struct ssx3_native_save_device *device,
 const uint16_t *name,int *error)
{
 if(!error)return 0;*error=0;
 if(!stream||stream->active||!process||!process->services||!device||!name){*error=EINVAL;return 0;}
 *stream=(struct ssx3_autoload_state_stream){.process=process,.device=device};
 if(!ssx3_game_services_state_buffer_open(process->services,&stream->bytes,error)){
  if(*error==ENOMEM)stream->branch_admitted=1;
  return 0;
 }
 stream->branch_admitted=1;
 stream->active=1;
 int e=ssx3_native_save_device_set_read_progress(device,consume_range,stream);
 if(!e)e=ssx3_native_save_device_begin_data(device,name,SSX3_SAVE_LOAD_DATA,
  stream->signature,stream->bytes,0x80000u,NULL,NULL);
 if(e){int ignored=0;ssx3_native_save_device_set_read_progress(device,NULL,NULL);
  ssx3_game_services_state_buffer_release(process->services,0,&ignored);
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
  if(!stream->callback_error&&!stream->crc_declined&&stream->last_range==stream->requested&&stream->delivered<0x80000u){
   size_t remaining=0x80000u-stream->delivered;
   stream->pending_admission=remaining<0x4000u?remaining:0x4000u;
   e=ssx3_native_save_device_admit_read(stream->device,stream->pending_admission);
   if(e==EPIPE)stream->pending_admission=0;
   else {if(e){*error=e;return 0;}
    stream->requested=stream->pending_admission;stream->pending_admission=0;}
  }
 }
 if(*done)stream->complete=1;return 1;
}
int ssx3_autoload_state_stream_retire(struct ssx3_autoload_state_stream *stream,
 int discard_if_cancelled,struct ssx3_native_save_result *result,int *error)
{
 if(!error)return 0;*error=0;
 if(!stream||!stream->active||!result){*error=EINVAL;return 0;}
 if(stream->active==1&&!stream->complete&&!stream->cancel_requested){*error=EBUSY;return 0;}
 int e=0;
 if(stream->active==1){e=ssx3_native_save_device_retire(stream->device,&stream->retired_result);
  if(e){*error=e;return 0;}stream->active=2;}
 *result=stream->retired_result;
 e=ssx3_native_save_device_set_read_progress(stream->device,NULL,NULL);
 if(e){*error=e;return 0;}
 int release_error=0;
 if(!ssx3_game_services_state_buffer_release(stream->process->services,
    (discard_if_cancelled&&result->consumer_cancelled)||stream->crc_declined,&release_error)){
  *error=release_error;return 0;
 }
 stream->active=0;return 1;
}
int ssx3_autoload_state_stream_cancel(struct ssx3_autoload_state_stream *stream,int *accepted,int *error)
{
 if(!error)return 0;*error=0;
 if(!stream||stream->active!=1||!accepted){*error=EINVAL;return 0;}
 int e=ssx3_native_save_device_cancel(stream->device,accepted);
 if(e){*error=e;return 0;}stream->cancel_requested=1;return 1;
}
