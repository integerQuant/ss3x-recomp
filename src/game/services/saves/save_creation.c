#include "services/saves/save_creation.h"
#include "services/io/async_file_load.h"
#include "services/io/file_channel.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
enum { CREATE_DIRECTORY=1,START_IMAGE,LOAD_IMAGE,CLOSE_IMAGE,WRITE_IMAGE,CREATION_DONE };
static void remember(struct ssx3_native_save_creation *owner,int error)
{if(error&&!owner->result.native_error)owner->result.native_error=error;}
static int source(const struct ssx3_native_save_creation *owner)
{return owner&&owner->files&&ssx3_native_file_is_designated_actor(owner->files);}
int ssx3_native_save_creation_begin(struct ssx3_native_save_creation *owner,
 struct ssx3_native_file_channel *files,struct ssx3_native_save_device *device,
 const uint16_t *name,unsigned kind)
{
 if(!owner||owner->phase||!files||!device||!name||kind>2)return EINVAL;
 if(!ssx3_native_file_is_designated_actor(files))return EPERM;
 if(ssx3_native_save_device_busy(device))return EBUSY;
 size_t count=0;while(count<260&&name[count])count++;
 if(count==260)return EOVERFLOW;
 if(ssx3_native_save_device_mounted(device,0)){
  int key_error=ssx3_native_save_device_require_integrity(device);if(key_error)return key_error;
 }
 *owner=(struct ssx3_native_save_creation){.files=files,.device=device,.phase=CREATE_DIRECTORY,.kind=kind};
 memcpy(owner->name,name,(count+1)*sizeof *name);return 0;
}
int ssx3_native_save_creation_update(struct ssx3_native_save_creation *owner,int *done)
{
 static const char *const paths[]={"data/icon/Replay/SaveImage.xbx",
  "data/icon/Game/SaveImage.xbx","data/icon/Options/SaveImage.xbx"};
 if(!owner||!owner->phase||!done)return EINVAL;
 if(!source(owner))return EPERM;*done=0;if(owner->retire_stage)return EBUSY;
 if(owner->phase==CREATE_DIRECTORY){
  if(owner->cancel_requested){owner->result.consumer_cancelled=1;owner->phase=CREATION_DONE;}
  else {
   int created=0,error=ssx3_native_save_device_create_profile(owner->device,owner->name,&created);
   owner->created=created!=0;remember(owner,error);
   owner->phase=error||ssx3_native_save_device_local(owner->device)?CREATION_DONE:START_IMAGE;
  }
 }else if(owner->phase==START_IMAGE){
  if(owner->cancel_requested){owner->result.consumer_cancelled=1;owner->phase=CREATION_DONE;}
  else {
   struct ssx3_native_file_result result={0};
   int ok=ssx3_native_async_file_start_allocated(&owner->load,owner->files,paths[owner->kind],&result);
   if(!ok)remember(owner,result.native_error?result.native_error:EIO);
   owner->phase=owner->load?LOAD_IMAGE:CREATION_DONE;
  }
 }else if(owner->phase==LOAD_IMAGE){
  struct ssx3_native_file_result result={0};int ready=0;
  int error=ssx3_native_async_file_poll(owner->load,&ready,&result);
  if(!ready&&!ssx3_native_async_file_is_done(owner->load)&&!owner->cancel_requested)return error;
  size_t transferred=0;
  struct ssx3_native_async_file_retirement retired={0};
  error=ssx3_native_async_file_retire_continue(owner->load,&transferred,&result,&retired);
  if(!retired.completed)return error?error:EBUSY;
  remember(owner,retired.cleanup_error);
  remember(owner,result.native_error);
  if(result.status!=SSX3_NATIVE_FILE_OK)remember(owner,EIO);
  if(result.cancelled||owner->cancel_requested)owner->result.consumer_cancelled=1;
  if(!owner->result.native_error&&!owner->result.consumer_cancelled&&
     !ssx3_native_async_file_take_buffer(owner->load,&owner->image,&owner->image_bytes))remember(owner,EIO);
  owner->phase=CLOSE_IMAGE;
 }
 if(owner->phase==CLOSE_IMAGE){
  struct ssx3_native_file_result result={0};
  int error=0;
  struct ssx3_native_async_file_retirement retired={0};
  error=ssx3_native_async_file_close_continue(&owner->load,&result,&retired);
  if(!retired.completed)return error?error:EBUSY;
  remember(owner,retired.operation_error);remember(owner,retired.cleanup_error);
  if(owner->cancel_requested)owner->result.consumer_cancelled=1;
  if(owner->result.native_error||owner->result.consumer_cancelled)owner->phase=CREATION_DONE;
  else {
   error=ssx3_native_save_device_begin_image(owner->device,owner->name,owner->image,owner->image_bytes,NULL,NULL);
   if(error){remember(owner,error);owner->phase=CREATION_DONE;}
   else {owner->device_owned=1;owner->phase=WRITE_IMAGE;}
  }
 }else if(owner->phase==WRITE_IMAGE){
  struct ssx3_native_save_result result={0};int complete=0;
  int error=0;
  if(!owner->cancel_requested){error=ssx3_native_save_device_poll(owner->device,&complete,&result);if(error)return error;
   if(!complete)return 0;}
  struct ssx3_native_save_retirement retired={0};error=ssx3_native_save_device_retire_continue(owner->device,&result,&retired);
  if(!retired.completed)return error?error:EBUSY;
  owner->device_owned=0;owner->result=result;remember(owner,retired.cleanup_error);owner->phase=CREATION_DONE;
 }
 if(owner->phase==CREATION_DONE){free(owner->image);owner->image=NULL;owner->image_bytes=0;*done=1;}
 return 0;
}
static void creation_child(struct ssx3_native_save_creation *owner,int operation,int cleanup)
{
 if(operation&&!owner->retire_operation_error)owner->retire_operation_error=operation;
 if(cleanup&&!owner->retire_error)owner->retire_error=cleanup;
}
int ssx3_native_save_creation_cancel_continue(struct ssx3_native_save_creation *owner,struct ssx3_native_save_creation_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_save_creation_retirement){0};
 if(!owner||!owner->phase)return EINVAL;if(!source(owner))return EPERM;
 creation_child(owner,owner->result.native_error?owner->result.native_error:owner->result.progress_error,0);
 owner->cancel_requested=1;int error=0;
 if(owner->load){struct ssx3_native_async_file_retirement child={0};int32_t game=-1;
  error=ssx3_native_async_file_stop_continue(owner->load,&game,&child);creation_child(owner,child.operation_error,child.cleanup_error);
  if(!child.completed)goto pending;}
 if(owner->device_owned){int accepted=0;struct ssx3_native_save_retirement child={0};
  error=ssx3_native_save_device_cancel_continue(owner->device,&accepted,&child);creation_child(owner,child.operation_error,child.cleanup_error);
  if(!child.completed)goto pending;}
 out->completed=1;
pending:
 out->operation_error=owner->retire_operation_error;out->cleanup_error=owner->retire_error;return out->completed?out->cleanup_error:error?error:EBUSY;
}
int ssx3_native_save_creation_cancel(struct ssx3_native_save_creation *owner)
{struct ssx3_native_save_creation_retirement out={0};return ssx3_native_save_creation_cancel_continue(owner,&out);}
int ssx3_native_save_creation_retire_continue(struct ssx3_native_save_creation *owner,struct ssx3_native_save_creation_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_save_creation_retirement){0};if(!owner)return EINVAL;
 if(!owner->phase){out->completed=1;return 0;}if(!source(owner))return EPERM;if(owner->retire_running)return EBUSY;
 owner->retire_running=1;int error=0;
 if(!owner->retire_stage){owner->retire_stage=1;
  creation_child(owner,owner->result.native_error?owner->result.native_error:owner->result.progress_error,0);}
 if(owner->retire_stage==1){struct ssx3_native_save_creation_retirement child={0};error=ssx3_native_save_creation_cancel_continue(owner,&child);
  if(!child.completed)goto pending;owner->retire_stage=2;}
 if(owner->retire_stage==2&&owner->load){size_t transferred=0;struct ssx3_native_file_result result={0};struct ssx3_native_async_file_retirement child={0};
  error=ssx3_native_async_file_retire_continue(owner->load,&transferred,&result,&child);creation_child(owner,child.operation_error,child.cleanup_error);
  if(!child.completed)goto pending;owner->retire_stage=3;}
 else if(owner->retire_stage==2)owner->retire_stage=3;
 if(owner->retire_stage==3&&owner->load){struct ssx3_native_file_result result={0};struct ssx3_native_async_file_retirement child={0};
  error=ssx3_native_async_file_close_continue(&owner->load,&result,&child);creation_child(owner,child.operation_error,child.cleanup_error);
  if(!child.completed)goto pending;owner->retire_stage=4;}
 else if(owner->retire_stage==3)owner->retire_stage=4;
 if(owner->retire_stage==4&&owner->device_owned){struct ssx3_native_save_result result={0};struct ssx3_native_save_retirement child={0};
  error=ssx3_native_save_device_retire_continue(owner->device,&result,&child);creation_child(owner,child.operation_error,child.cleanup_error);
  if(!child.completed)goto pending;owner->device_owned=0;owner->result=result;}
 free(owner->image);owner->image=NULL;owner->image_bytes=0;owner->phase=CREATION_DONE;
 out->operation_error=owner->retire_operation_error;out->cleanup_error=owner->retire_error;
 *owner=(struct ssx3_native_save_creation){0};out->completed=1;return out->cleanup_error;
pending:
 owner->retire_running=0;out->operation_error=owner->retire_operation_error;out->cleanup_error=owner->retire_error;return error?error:EBUSY;
}
int ssx3_native_save_creation_close(struct ssx3_native_save_creation *owner)
{
 if(!owner)return EINVAL;if(!owner->phase)return 0;if(!source(owner))return EPERM;
 if(owner->retire_running||owner->retire_stage||owner->phase!=CREATION_DONE||owner->load||owner->device_owned)return EBUSY;
 free(owner->image);*owner=(struct ssx3_native_save_creation){0};return 0;
}
