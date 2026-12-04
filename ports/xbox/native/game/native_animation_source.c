#include "native_animation_source.h"
#include "native_scene_refpack.h"
#include <stdatomic.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
int ssx3_animation_source_construct(struct ssx3_animation_source *source,
 struct ssx3_animation_process *mapping,struct ssx3_animation_registry *registry)
{
 if(!source||!mapping||!registry||mapping->registry!=registry)return EINVAL;
 if(source->mapping||source->registry||source->bank||source->file.bytes||source->file.file||
    source->archive||source->archive_request_live)return EBUSY;
 int error=ssx3_animation_registry_enter(registry);if(error)return error;
 if(registry->source_owners==UINT_MAX){ssx3_animation_registry_leave(registry);return EOVERFLOW;}
 ++registry->source_owners;
 *source=(struct ssx3_animation_source){.mapping=mapping,.registry=registry};
 /* Ownership transfers before unlock; a real unlock error leaves the source
  * bound and available to its enclosing owner's failure cleanup. */
 error=ssx3_animation_registry_leave(registry);source->operation_error=error;return error;
}
enum ssx3_animation_runtime_result ssx3_animation_source_destruct(struct ssx3_animation_source *source)
{
 if(!source)return SSX3_ANIMATION_RUNTIME_INVALID;
 if(source->retirement.active)return SSX3_ANIMATION_RUNTIME_BUSY;
 source->native_error=0;
 if(source->bank||source->file.bytes||source->file.file||source->archive||source->archive_request_live)
  return SSX3_ANIMATION_RUNTIME_BUSY;
 if(!source->registry&&!source->mapping)return SSX3_ANIMATION_RUNTIME_OK;
 if(!source->registry||!source->mapping)return SSX3_ANIMATION_RUNTIME_INVALID;
 struct ssx3_animation_registry *registry=source->registry;
 int error=ssx3_animation_registry_enter(registry);
 if(error){source->native_error=error;return SSX3_ANIMATION_RUNTIME_NATIVE;}
 if(!registry->source_owners){ssx3_animation_registry_leave(registry);return SSX3_ANIMATION_RUNTIME_INVALID;}
 --registry->source_owners;source->registry=NULL;source->mapping=NULL;
 error=ssx3_animation_registry_leave(registry);
 if(error){source->native_error=error;return SSX3_ANIMATION_RUNTIME_NATIVE;}
 return SSX3_ANIMATION_RUNTIME_OK;
}
static int file_error(const struct ssx3_native_file_result *result)
{
 if(result->native_error)return result->native_error;
 switch(result->status){
 case SSX3_NATIVE_FILE_NOT_FOUND:return ENOENT;
 case SSX3_NATIVE_FILE_INVALID:return EINVAL;
 case SSX3_NATIVE_FILE_UNSUPPORTED:return ENOTSUP;
 case SSX3_NATIVE_FILE_STOPPED:case SSX3_NATIVE_FILE_CANCELLED:return ECANCELED;
 case SSX3_NATIVE_FILE_PRIORITY:return EBUSY;
 default:return EIO;
 }
}
static enum ssx3_animation_runtime_result failed_file(struct ssx3_animation_source *source,
 const struct ssx3_native_file_result *result)
{source->native_error=file_error(result);return SSX3_ANIMATION_RUNTIME_FILE;}
/* Request storage belongs to the runtime until the actual channel retires it. */
static int archive_finish(struct ssx3_animation_source *runtime,struct ssx3_native_file_channel *channel)
{
 if(!runtime->archive_request_live)return 1;
 int error=0;
 int waited=ssx3_native_file_wait(channel,&runtime->archive_request,&error);
 runtime->archive_wait_error=waited?0:(error?error:EIO);
 if(!ssx3_native_file_retire(channel,&runtime->archive_request))return 0;
 runtime->archive_request_live=0;runtime->archive_result=runtime->archive_request.result;
 if(runtime->archive_request.job==SSX3_NATIVE_FILE_MOUNT_BIGF&&
    runtime->archive_result.status==SSX3_NATIVE_FILE_OK)
  runtime->archive=runtime->archive_result.provider;
 if(runtime->archive_request.job==SSX3_NATIVE_FILE_UNMOUNT&&
    !runtime->archive_request.input.unmount.provider)runtime->archive=NULL;
 if(!waited&&!runtime->archive_result.native_error)
  runtime->archive_result.native_error=runtime->archive_wait_error;
 return waited&&runtime->archive_result.status==SSX3_NATIVE_FILE_OK&&!runtime->archive_result.native_error;
}
static int archive_start(struct ssx3_animation_source *runtime,struct ssx3_native_file_channel *channel,int mount)
{
 if(runtime->archive_request_live&&!archive_finish(runtime,channel))return 0;
 memset(&runtime->archive_request,0,sizeof runtime->archive_request);
 runtime->archive_wait_error=0;runtime->archive_request.priority=100;
 if(mount) {
  runtime->archive_request.job=SSX3_NATIVE_FILE_MOUNT_BIGF;
  runtime->archive_request.input.mount.path="data/char/anm.big";
  runtime->archive_request.input.mount.prefix="data/char/anm.big";
 } else {
  runtime->archive_request.job=SSX3_NATIVE_FILE_UNMOUNT;
  runtime->archive_request.input.unmount.provider=runtime->archive;
 }
 if(!ssx3_native_file_submit(channel,&runtime->archive_request)) {
  runtime->archive_result=runtime->archive_request.result;return 0;
 }
 runtime->archive_request_live=1;
 return archive_finish(runtime,channel);
}
static enum ssx3_animation_runtime_result source_load_body(
 struct ssx3_animation_source *runtime,struct ssx3_native_file_channel *channel,const int *live_priority,const char *member)
{
 if(!runtime||!runtime->mapping||!runtime->registry||!channel||!live_priority||!member||runtime->bank||
    runtime->file.bytes||runtime->file.file||runtime->archive||
    runtime->archive_request_live)
  return SSX3_ANIMATION_RUNTIME_INVALID;
 if(runtime->retirement.active)return SSX3_ANIMATION_RUNTIME_BUSY;
 runtime->native_error=0;
 int error=ssx3_animation_registry_enter(runtime->registry);
 if(error){runtime->native_error=error;return SSX3_ANIMATION_RUNTIME_NATIVE;}
 int occupied=runtime->registry->bank[0]!=NULL;
 error=ssx3_animation_registry_leave(runtime->registry);
 if(error){runtime->native_error=error;return SSX3_ANIMATION_RUNTIME_NATIVE;}
 if(occupied)return SSX3_ANIMATION_RUNTIME_BUSY;
 /* Both source callers ignore a genuine missing-archive decline. Native
  * I/O, synchronization and unsupported failures remain real failures. A
  * named provider already registered by another owner can resolve a decline. */
 if(!archive_start(runtime,channel,1)&&
    (runtime->archive_request_live||runtime->archive_wait_error||
     runtime->archive_result.native_error||runtime->archive_result.status!=SSX3_NATIVE_FILE_NOT_FOUND))
  return failed_file(runtime,&runtime->archive_result);
 int read_ok=ssx3_ui_raw_file_load(&runtime->file,channel,member,*live_priority);
 /* Allocation alone is not a read. Admit only a fully transferred real
  * payload after its read/close have joined; retain partial owners on error. */
 if(!runtime->file.read_completed||runtime->file.read_result.status!=SSX3_NATIVE_FILE_OK||
    runtime->file.read_result.native_error||runtime->file.read_result.transferred!=runtime->file.size){
  const struct ssx3_native_file_result *failure=runtime->file.read_completed?
   &runtime->file.read_result:&runtime->file.result;
  return failed_file(runtime,failure);
 }
 if(!read_ok||runtime->file.file||runtime->file.result.status!=SSX3_NATIVE_FILE_OK||runtime->file.result.native_error)
  return failed_file(runtime,&runtime->file.result);
 /* 176B60 expands a RefPack file and performs the original ordering
  * fence after the actual expansion attempt. Raw files remain untouched. */
 size_t expanded_size=0;
 enum ssx3_scene_expand_status expansion=ssx3_scene_refpack_allocation(
  runtime->file.bytes,runtime->file.size,&expanded_size);
 if(expansion==SSX3_SCENE_EXPAND_INVALID)return SSX3_ANIMATION_RUNTIME_DECODE;
 if(expansion==SSX3_SCENE_EXPAND_OK) {
  if(!expanded_size)return SSX3_ANIMATION_RUNTIME_DECODE;
  unsigned char *expanded=malloc(expanded_size);
  if(!expanded){atomic_thread_fence(memory_order_seq_cst);runtime->native_error=ENOMEM;return SSX3_ANIMATION_RUNTIME_NOMEM;}
  size_t written=0;
  enum ssx3_scene_expand_status status=ssx3_scene_refpack_decode(
   runtime->file.bytes,runtime->file.size,expanded,expanded_size,&written);
  atomic_thread_fence(memory_order_seq_cst);
  if(status!=SSX3_SCENE_EXPAND_OK||written!=expanded_size) {
   free(expanded);return SSX3_ANIMATION_RUNTIME_DECODE;
  }
  free(runtime->file.bytes);runtime->file.bytes=expanded;runtime->file.size=expanded_size;
 }
 if(runtime->file.size<16||(runtime->file.bytes[3]&0x80u))return SSX3_ANIMATION_RUNTIME_DECODE;
 size_t clip_count=(size_t)runtime->file.bytes[2]|((size_t)runtime->file.bytes[3]<<8);
 struct ssx3_animation_bank *bank=calloc(1,sizeof *bank);
 if(!bank){runtime->native_error=ENOMEM;return SSX3_ANIMATION_RUNTIME_NOMEM;}
 runtime->bank=bank;
 enum ssx3_animation_decode_result decoded=ssx3_animation_bank_open(
  bank,runtime->file.bytes,runtime->file.size,clip_count);
 if(decoded!=SSX3_ANIMATION_DECODE_OK){
  if(decoded==SSX3_ANIMATION_DECODE_NOMEM)runtime->native_error=ENOMEM;
  return decoded==SSX3_ANIMATION_DECODE_NOMEM?SSX3_ANIMATION_RUNTIME_NOMEM:SSX3_ANIMATION_RUNTIME_DECODE;
 }
 error=ssx3_animation_registry_enter(runtime->registry);
 if(error){runtime->native_error=error;return SSX3_ANIMATION_RUNTIME_NATIVE;}
 enum ssx3_animation_runtime_result publication=SSX3_ANIMATION_RUNTIME_OK;
 if(runtime->registry->bank[0])publication=SSX3_ANIMATION_RUNTIME_BUSY;
 else{
  runtime->registry->bank[0]=bank;runtime->bank_published=1;
  if(!ssx3_animation_process_register_bank(runtime->mapping,0))publication=SSX3_ANIMATION_RUNTIME_INVALID;
 }
 error=ssx3_animation_registry_leave(runtime->registry);
 if(error){runtime->native_error=error;return SSX3_ANIMATION_RUNTIME_NATIVE;}
 if(publication!=SSX3_ANIMATION_RUNTIME_OK)return publication;
 /* 1756D0 is still called with a null handle on mount failure; its native
  * lookup produces no request, and its ignored result cannot retire a
  * different registered provider. */
 if(runtime->archive&&!archive_start(runtime,channel,0))return failed_file(runtime,&runtime->archive_result);
 return SSX3_ANIMATION_RUNTIME_OK;
}
enum ssx3_animation_runtime_result ssx3_animation_source_unload(
 struct ssx3_animation_source *runtime,struct ssx3_native_file_channel *channel)
{
 if(!runtime||!channel)return SSX3_ANIMATION_RUNTIME_INVALID;
 if(runtime->retirement.active)return SSX3_ANIMATION_RUNTIME_BUSY;
 runtime->native_error=0;
 if(runtime->bank_published) {
  if(!runtime->mapping||!runtime->registry)return SSX3_ANIMATION_RUNTIME_BUSY;
  int error=ssx3_animation_registry_enter(runtime->registry);
  if(error){runtime->native_error=error;return SSX3_ANIMATION_RUNTIME_NATIVE;}
  int valid=runtime->registry->bank[0]==runtime->bank&&
   ssx3_animation_process_unregister_bank(runtime->mapping,0);
  if(valid){
   runtime->registry->bank[0]=NULL;runtime->bank_published=0;
   ssx3_animation_bank_close(runtime->bank);
   free(runtime->bank);runtime->bank=NULL;
  }
  error=ssx3_animation_registry_leave(runtime->registry);
  if(error){runtime->native_error=error;return SSX3_ANIMATION_RUNTIME_NATIVE;}
  if(!valid)return SSX3_ANIMATION_RUNTIME_BUSY;
 }
 if(runtime->bank) {
  ssx3_animation_bank_close(runtime->bank);
  free(runtime->bank);runtime->bank=NULL;
 }
 if((runtime->file.bytes||runtime->file.file)&&!ssx3_ui_file_close(&runtime->file,channel,100))
  return failed_file(runtime,&runtime->file.result);
 if(runtime->archive_request_live&&!archive_finish(runtime,channel))return failed_file(runtime,&runtime->archive_result);
 return SSX3_ANIMATION_RUNTIME_OK;
}
enum ssx3_animation_runtime_result ssx3_animation_source_cleanup_archive(
 struct ssx3_animation_source *runtime,struct ssx3_native_file_channel *channel)
{
 if(!runtime||!channel)return SSX3_ANIMATION_RUNTIME_INVALID;
 if(runtime->retirement.active)return SSX3_ANIMATION_RUNTIME_BUSY;
 runtime->native_error=0;
 if(runtime->bank||runtime->file.bytes||runtime->file.file)return SSX3_ANIMATION_RUNTIME_BUSY;
 if(runtime->archive_request_live&&!archive_finish(runtime,channel))return failed_file(runtime,&runtime->archive_result);
 if(runtime->archive&&!archive_start(runtime,channel,0))return failed_file(runtime,&runtime->archive_result);
 return SSX3_ANIMATION_RUNTIME_OK;
}

enum ssx3_animation_runtime_result ssx3_animation_source_load(struct ssx3_animation_source *source,struct ssx3_native_file_channel *channel,const int *priority,const char *member)
{
 if(source&&source->retirement.active)return SSX3_ANIMATION_RUNTIME_BUSY;
 enum ssx3_animation_runtime_result result=source_load_body(source,channel,priority,member);
 if(source&&result!=SSX3_ANIMATION_RUNTIME_OK&&!source->operation_error)
  source->operation_error=source->native_error?source->native_error:result==SSX3_ANIMATION_RUNTIME_NOMEM?ENOMEM:result==SSX3_ANIMATION_RUNTIME_BUSY?EBUSY:result==SSX3_ANIMATION_RUNTIME_INVALID?EINVAL:EIO;
 return result;
}
static int source_archive_retire_continue(struct ssx3_animation_source *source,struct ssx3_native_file_channel *channel,int cleanup_job,struct ssx3_sound_cancel_outcome *out)
{
 *out=(struct ssx3_sound_cancel_outcome){0};if(!source->archive_request_live){out->completed=1;return 0;}
 struct ssx3_runtime_cancel *c=&source->retirement;
 struct ssx3_native_file_wait_outcome wait={0};int e=ssx3_native_file_wait_continue(channel,&source->archive_request,&wait);
 struct ssx3_sound_cancel_outcome child={.operation_error=wait.operation_error,.cleanup_error=wait.cleanup_error};ssx3_runtime_cancel_join(c,&child);
 if(!wait.completed)return ssx3_runtime_cancel_pending(c,out,e);
 struct ssx3_native_file_retire_outcome retired={0};e=ssx3_native_file_retire_continue(channel,&source->archive_request,&retired);
 child=(struct ssx3_sound_cancel_outcome){.operation_error=retired.worker_error,.cleanup_error=retired.cleanup_error};ssx3_runtime_cancel_join(c,&child);
 if(!retired.completed)return ssx3_runtime_cancel_pending(c,out,e);
 source->archive_request_live=0;source->archive_result=retired.request_result;
 if(retired.request_result.status==SSX3_NATIVE_FILE_OK){
  if(source->archive_request.job==SSX3_NATIVE_FILE_MOUNT_BIGF)source->archive=retired.request_result.provider;
  if(source->archive_request.job==SSX3_NATIVE_FILE_UNMOUNT)source->archive=NULL;
 }else if(cleanup_job)ssx3_runtime_cancel_cleanup(c,file_error(&retired.request_result));
 else if(!(source->archive_request.job==SSX3_NATIVE_FILE_MOUNT_BIGF&&retired.request_result.status==SSX3_NATIVE_FILE_NOT_FOUND)&&!c->outcome.operation_error)c->outcome.operation_error=file_error(&retired.request_result);
 *out=c->outcome;out->completed=1;return out->cleanup_error;
}
int ssx3_animation_source_close_continue(struct ssx3_animation_source *source,struct ssx3_native_file_channel *channel,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!source||!channel)return EINVAL;
 struct ssx3_runtime_cancel *c=&source->retirement;ssx3_runtime_cancel_begin(c,source->operation_error);
 if(c->cursor==0){if(source->bank_published){
   if(!source->mapping||!source->registry)return ssx3_runtime_cancel_pending(c,out,EINVAL);
   int e=ssx3_animation_registry_enter(source->registry);if(e){ssx3_runtime_cancel_cleanup(c,e);return ssx3_runtime_cancel_pending(c,out,e);}
   int valid=source->registry->bank[0]==source->bank&&ssx3_animation_process_unregister_bank(source->mapping,0);
   if(valid){source->registry->bank[0]=NULL;source->bank_published=0;ssx3_animation_bank_close(source->bank);free(source->bank);source->bank=NULL;}
   e=ssx3_animation_registry_leave(source->registry);ssx3_runtime_cancel_cleanup(c,e);
   if(!valid)return ssx3_runtime_cancel_pending(c,out,e?e:EBUSY);
  }
  if(source->bank){ssx3_animation_bank_close(source->bank);free(source->bank);source->bank=NULL;}c->cursor=1;
 }
 if(c->cursor==1){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_ui_file_close_continue(&source->file,channel,100,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);c->cursor=2;
 }
 if(c->cursor==2){struct ssx3_sound_cancel_outcome child={0};int e=source_archive_retire_continue(source,channel,0,&child);
  if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);c->cursor=3;
 }
 if(c->cursor==3){if(source->archive){
   if(!source->archive_request_live){source->archive_request=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={source->archive}};
    if(!ssx3_native_file_submit(channel,&source->archive_request)){
     int e=file_error(&source->archive_request.result);ssx3_runtime_cancel_cleanup(c,e);return ssx3_runtime_cancel_pending(c,out,e);
    }source->archive_request_live=1;
   }
   struct ssx3_sound_cancel_outcome child={0};int e=source_archive_retire_continue(source,channel,1,&child);
   if(!child.completed||source->archive)return ssx3_runtime_cancel_pending(c,out,e);
  }c->cursor=4;
 }
 if(c->cursor==4){if(source->registry||source->mapping){
   if(!source->registry||!source->mapping)return ssx3_runtime_cancel_pending(c,out,EINVAL);
   struct ssx3_animation_registry *registry=source->registry;int e=ssx3_animation_registry_enter(registry);
   if(e){ssx3_runtime_cancel_cleanup(c,e);return ssx3_runtime_cancel_pending(c,out,e);}
   if(!registry->source_owners){e=ssx3_animation_registry_leave(registry);ssx3_runtime_cancel_cleanup(c,e);return ssx3_runtime_cancel_pending(c,out,e?e:EINVAL);}
   --registry->source_owners;source->registry=NULL;source->mapping=NULL;
   e=ssx3_animation_registry_leave(registry);ssx3_runtime_cancel_cleanup(c,e);
  }c->cursor=5;
 }
 int e=ssx3_runtime_cancel_complete(c,out);memset(source,0,sizeof *source);return e;
}
