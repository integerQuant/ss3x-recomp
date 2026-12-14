#include "audio/sound_loader.h"
#include "services/async_file_load.h"
#include "scripts/script_sound_effects.h"
#include "audio/audio_voice_pool.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static int open_queue(struct ssx3_sound_load_queue *q)
{q->read=q->write=0;q->items=malloc(6*sizeof *q->items);return q->items?0:ENOMEM;}
static int32_t queue_pop(struct ssx3_sound_load_queue *q)
{if(q->read==q->write)return -1;int32_t value=q->items[q->read];q->read=(q->read+1)%6;return value;}
static void queue_push(struct ssx3_sound_load_queue *q,int32_t value)
{size_t next=(q->write+1)%6;if(next!=q->read){q->items[q->write]=value;q->write=next;}}
static int start_next(struct ssx3_sound_loader *loader);
static int32_t queue_front(const struct ssx3_sound_load_queue *q)
{return q->read==q->write?-1:q->items[q->read];}
static int prepare_effect(struct ssx3_sound_loader *loader,struct ssx3_script_sound_effects *effects,int32_t id)
{
 if(id<0||(size_t)id>=effects->count)return EINVAL;
 struct ssx3_script_sound_effect *entry=&effects->states[id];
 if(entry->cleanup_mode)return EBUSY;
 if(entry->mode!=0&&entry->mode!=1)return ENOTSUP;
 int error=0;
 int done=0;loader->preparing=entry;error=ssx3_script_sound_effects_reset_continue(effects,(size_t)id,&done);
 if(entry->reset_error&&!loader->prepare_error)loader->prepare_error=entry->reset_error;
 if(!done)return error?error:EBUSY;loader->preparing=NULL;
 if(error){if(!loader->prepare_error)loader->prepare_error=error;return error;}
 /* A detached real bank/voice may still borrow this fixed buffer. */
 if(entry->mode==1&&entry->mode1_buffer&&atomic_load_explicit(&entry->mode1_buffer->references,memory_order_acquire)!=1)return EBUSY;
 /*FDA50 -> FD7A0 also retires every linked effect before state2. The list
  * is stable on Source; reset preserves these actual native list links. */
 for(struct ssx3_script_sound_effect *p=entry->next;p&&p!=entry;p=p->next){
  uintptr_t address=(uintptr_t)p,base=(uintptr_t)effects->states;
  if(address<base||address-base>=effects->count*sizeof *p||(address-base)%sizeof *p)return EFAULT;
  if(p->cleanup_mode)return EBUSY;
  done=0;loader->preparing=p;error=ssx3_script_sound_effects_reset_continue(effects,(size_t)(p-effects->states),&done);
  if(p->reset_error&&!loader->prepare_error)loader->prepare_error=p->reset_error;
  if(!done)return error?error:EBUSY;loader->preparing=NULL;
  if(error){if(!loader->prepare_error)loader->prepare_error=error;return error;}
 }
 entry->state=2;return 0;
}
static int start_next(struct ssx3_sound_loader *loader)
{
 if(loader->discard_queued)return 0;
 if(loader->active&&loader->start_error)return loader->start_error;
 if(loader->active&&loader->start_phase==2)return 0;
 if(!loader->active){
  if(loader->operation_error||loader->cleanup_error)return loader->operation_error?loader->operation_error:loader->cleanup_error;
  if(loader->effect.read==loader->effect.write){loader->restart_pending=0;return 0;}
  loader->active=1;loader->start_phase=0;loader->start_error=0;loader->restart_pending=0;
 }
 if(!loader->effects||!loader->files)return EINVAL;
 int32_t id=queue_front(&loader->effect),kind=queue_front(&loader->kind),source=queue_front(&loader->source);
 if(id<0||(size_t)id>=loader->effects->count||source<0||source>=6)return EINVAL;
 if(kind<0||kind>2)return ENOTSUP;
 if(loader->start_phase==0){int error=prepare_effect(loader,loader->effects,id);if(error){if(loader->prepare_error)loader->start_error=loader->prepare_error;else if(error!=EBUSY&&error!=EAGAIN)loader->start_error=error;return loader->start_error?loader->start_error:error;}loader->start_phase=1;}
 if(loader->request)return EBUSY; /* A failed admission still owns its real child. */
 int ok;
 if(kind==1){
  struct ssx3_sound_effect_buffer *buffer=loader->effects->states[id].mode1_buffer;
  loader->request_allocated=buffer==NULL;
  if(buffer){
   int error=ssx3_sound_effect_buffer_retain(buffer);if(error)return error;
   loader->request_buffer=buffer;
   ok=ssx3_native_async_file_start(&loader->request,loader->files,
    loader->paths[source],buffer->bytes,buffer->size,&loader->file_result);
   if(!loader->request)ssx3_sound_effect_buffer_release(&loader->request_buffer);
  }
  else ok=ssx3_native_async_file_start_allocated(&loader->request,loader->files,
   loader->paths[source],&loader->file_result);
 }else {
  loader->request_allocated=0;
  ok=ssx3_native_async_file_start(&loader->request,loader->files,loader->paths[source],
   loader->destination,loader->destination_size,&loader->file_result);
 }
 if(!ok){loader->start_error=loader->file_result.native_error?loader->file_result.native_error:EIO;return loader->start_error;}
 loader->start_phase=2;loader->restart_pending=0;return 0;
}
int ssx3_sound_loader_enqueue(struct ssx3_sound_loader *loader,struct ssx3_script_sound_effects *effects,
 struct ssx3_native_file_channel *files,int32_t effect,const char *path,int32_t kind,int32_t options,int *queued)
{
 if(!loader||!effects||!files||!path||!queued||!loader->effect.items||!loader->source.items||!loader->kind.items||!loader->options.items)return EINVAL;
 *queued=0;
 if(loader->discard_queued||loader->cancel_phase||loader->finish_phase)return EBUSY;
 if(loader->operation_error||loader->cleanup_error)return loader->operation_error?loader->operation_error:loader->cleanup_error;
 if((loader->effects&&loader->effects!=effects)||(loader->files&&loader->files!=files))return EBUSY;
 if(effect<0||(size_t)effect>=effects->count)return EINVAL;
 size_t n=strnlen(path,sizeof loader->paths[0]);if(n==sizeof loader->paths[0])return ENAMETOOLONG;
 loader->effects=effects;loader->files=files;
 size_t write=loader->effect.write;
 queue_push(&loader->effect,effect);queue_push(&loader->kind,kind);queue_push(&loader->options,options);
 /*FC990 copies/rotates its path slot even when the full queues decline. */
 memcpy(loader->paths[loader->path_cursor],path,n+1);
 queue_push(&loader->source,(int32_t)loader->path_cursor);loader->path_cursor=(loader->path_cursor+1)%6;
 *queued=loader->effect.write!=write;
 return start_next(loader);
}
int ssx3_sound_loader_load_effect_file(struct ssx3_sound_loader *loader,struct ssx3_script_sound_effects *effects,
 struct ssx3_native_file_channel *files,size_t id,const char *path,int priority,int32_t options,int synchronous,int *admitted)
{
 if(!loader||!effects||!files||!path||!admitted||id>=effects->count||id>INT32_MAX)return EINVAL;
 *admitted=0;
 struct ssx3_script_sound_effect *entry=&effects->states[id];
 /*FD600's same-file return precedes cancellation in both FDBC0/FDC10. */
 if(entry->state==1&&entry->file_name&&!strcmp(entry->file_name,path)){*admitted=1;return 0;}
 if(entry->mode!=0&&entry->mode!=1)return ENOTSUP;
 /* FD7D0's synchronous mode-1 fixed-buffer path is not yet converted. */
 if(synchronous&&entry->mode==1)return ENOTSUP;
 int error=ssx3_sound_loader_remove_effect(loader,effects,(int32_t)id);if(error)return error;
 if(synchronous){
  int loaded=0;
  if(!ssx3_script_sound_effects_attach_file(effects,id,path,files,priority,&loaded,&error))return error?error:EIO;
  *admitted=loaded;return 0;
 }
 return ssx3_sound_loader_enqueue(loader,effects,files,(int32_t)id,path,entry->mode,options,admitted);
}
static int publish_bank(struct ssx3_sound_loader *loader)
{
 struct ssx3_script_sound_effects *effects=loader->effects;
 int error=ssx3_native_audio_actor_lock(effects->banks->actor);if(error)return error;
 effects->shutdown_removal_installed=1;
 int32_t id=queue_front(&loader->effect),kind=queue_front(&loader->kind);
 int committed;
 if(kind==1&&!loader->request_allocated){
  if(id<0||(size_t)id>=effects->count){ssx3_native_audio_actor_unlock(effects->banks->actor);return EINVAL;}
  committed=ssx3_script_sound_registry_register_borrowed(effects->banks,loader->request_buffer,
   loader->completed_bytes,&loader->pending_bank,&error);
 }else committed=ssx3_script_sound_registry_register_file(effects->banks,&loader->pending_buffer,
  loader->completed_bytes,&loader->pending_bank,&error);
 if(committed)loader->finish_phase=queue_front(&loader->kind)==1||loader->finish_phase==5?6:4;
 int unlock=ssx3_native_audio_actor_unlock(effects->banks->actor);
 int failure=error?error:unlock?unlock:committed?0:EIO;
 if(committed&&failure&&!loader->finish_error)loader->finish_error=failure;return failure;
}
int ssx3_sound_loader_update(struct ssx3_sound_loader *loader)
{
 if(!loader)return EINVAL;
 if(loader->cancel_phase)return ssx3_sound_loader_remove_effect(loader,loader->effects,loader->cancel_effect);
 if(!loader->active)return 0;
 int error=start_next(loader);if(error)return error;
 if(!loader->effects||(!loader->request&&!loader->finish_phase))return EBUSY;
 int32_t kind=queue_front(&loader->kind),id=queue_front(&loader->effect),source=queue_front(&loader->source);
 if(id<0||(size_t)id>=loader->effects->count||source<0||source>=6)return EINVAL;
 if(loader->finish_phase==0){
  int ready=0;error=ssx3_native_async_file_poll(loader->request,&ready,&loader->file_result);
  if(error)return error;if(!ready)return 0;
  if(loader->file_result.native_error)return loader->file_result.native_error;
  if(loader->file_result.status!=SSX3_NATIVE_FILE_OK||loader->file_result.cancelled)
   return ssx3_sound_loader_remove_effect(loader,loader->effects,id);
  if(!ssx3_native_async_file_join(loader->request,&loader->completed_bytes,&loader->file_result))
   return loader->file_result.native_error?loader->file_result.native_error:EIO;
  loader->finish_phase=1;
 }
 if(loader->finish_phase==1){
  if(loader->completed_bytes){
   if(kind==1){if(loader->request_allocated){size_t bytes=0;
    if(!ssx3_native_async_file_take_buffer(loader->request,&loader->pending_buffer,&bytes))return EBUSY;
    if(bytes!=loader->completed_bytes)return EFAULT;}
   }else {
    if(loader->completed_bytes>loader->destination_size||!loader->destination)return EFAULT;
    loader->pending_buffer=malloc(loader->completed_bytes);if(!loader->pending_buffer)return ENOMEM;
    memcpy(loader->pending_buffer,loader->destination,loader->completed_bytes);
   }
  }
  loader->finish_phase=2;
 }
 if(loader->finish_phase==2){struct ssx3_native_async_file_retirement child={0};
  error=ssx3_native_async_file_close_continue(&loader->request,&loader->file_result,&child);
  if(child.operation_error&&!loader->finish_error)loader->finish_error=child.operation_error;
  if(child.cleanup_error&&!loader->finish_cleanup_error)loader->finish_cleanup_error=child.cleanup_error;
  if(child.cleanup_error&&!loader->cleanup_error)loader->cleanup_error=child.cleanup_error;
  if(!child.completed)return error?error:EBUSY;
  loader->finish_phase=loader->completed_bytes?3:6;if(error)return error;
 }
 if(loader->finish_phase==3){error=publish_bank(loader);if(error)return error;}
 if(loader->finish_phase==4){
  struct ssx3_script_sound_effects *effects=loader->effects;
  /*Authenticated18DFF0 always returns8 (18E018), so FD17F's type7
   * rebind branch is unreachable in this title. Preserve the actual first
   * publication/removal and its notification consumers before copying. */
  struct ssx3_audio_bank_remove_result removed=ssx3_audio_bank_remove(effects->banks,effects->voices,effects->notifications,loader->pending_bank);
  if(removed.committed||removed.absent){loader->pending_bank=-1;loader->finish_phase=5;}
  if(removed.native_error){if((removed.committed||removed.absent)&&!loader->finish_cleanup_error)loader->finish_cleanup_error=removed.native_error;return removed.native_error;}
  if(loader->finish_phase!=5)return EBUSY;
 }
 if(loader->finish_phase==5){
  if(!loader->pending_buffer){loader->pending_buffer=malloc(loader->completed_bytes);if(!loader->pending_buffer)return ENOMEM;
   memcpy(loader->pending_buffer,loader->destination,loader->completed_bytes);}
  error=publish_bank(loader);if(error)return error;
 }
 if(loader->finish_phase==6){
  struct ssx3_script_sound_effect *entry=&loader->effects->states[id];
  if(entry->bank_slot!=-1||entry->file_operation)return EBUSY;
  size_t n=strnlen(loader->paths[source],sizeof loader->paths[source]);if(n==sizeof loader->paths[source])return EINVAL;
  char *name=malloc(n+1);if(!name)return ENOMEM;memcpy(name,loader->paths[source],n+1);
  free(entry->file_name);entry->file_name=name;entry->bank_slot=loader->pending_bank;
  entry->state=loader->completed_bytes?1:0;loader->pending_bank=-1;
  (void)queue_pop(&loader->effect);(void)queue_pop(&loader->source);(void)queue_pop(&loader->kind);(void)queue_pop(&loader->options);
  ssx3_sound_effect_buffer_release(&loader->request_buffer);
  loader->active=0;loader->start_phase=loader->finish_phase=0;loader->request_allocated=0;loader->completed_bytes=0;
  if(loader->finish_error&&!loader->operation_error)loader->operation_error=loader->finish_error;
  if(loader->finish_cleanup_error&&!loader->cleanup_error)loader->cleanup_error=loader->finish_cleanup_error;
  int first=loader->operation_error?loader->operation_error:loader->cleanup_error;loader->finish_error=loader->finish_cleanup_error=0;
  if(first){loader->restart_pending=1;return first;}return start_next(loader);
 }
 return 0;
}
static int start_after_remove(struct ssx3_sound_loader *loader)
{
 int error=start_next(loader);
 if((error==EBUSY||error==EAGAIN)&&loader->active&&!loader->start_error&&!loader->prepare_error)return 0;
 return error;
}
static int remove_effect(struct ssx3_sound_loader *loader,struct ssx3_script_sound_effects *effects,int32_t effect,int *done)
{
 if(!loader||!effects||!loader->effect.items||!loader->source.items||!loader->kind.items||!loader->options.items)return EINVAL;
 if(loader->effects&&loader->effects!=effects)return EBUSY;
 if(loader->finish_phase){int error=ssx3_sound_loader_update(loader);if(error)return error;}
 if(loader->restart_pending){int error=start_next(loader);if(error)return error;}
 if(!loader->cancel_phase&&loader->active){
  int32_t head=loader->effect.read==loader->effect.write?-1:loader->effect.items[loader->effect.read];
  if(head==effect){
   if(loader->start_error&&!loader->remove_operation_error)loader->remove_operation_error=loader->start_error;
   if(loader->prepare_error&&!loader->remove_error)loader->remove_error=loader->prepare_error;
   if(loader->start_phase<2&&!loader->request){
    if(loader->preparing){struct ssx3_script_sound_effect *p=loader->preparing;
     uintptr_t at=(uintptr_t)p,base=(uintptr_t)effects->states;
     if(at<base||at-base>=effects->count*sizeof *p||(at-base)%sizeof *p)return EFAULT;
     int retired=0,error=ssx3_script_sound_effects_reset_continue(effects,(size_t)(p-effects->states),&retired);
     if(p->reset_error&&!loader->remove_error)loader->remove_error=p->reset_error;
     if(!retired)return error?error:EBUSY;loader->preparing=NULL;
     if(error&&!loader->remove_error)loader->remove_error=error;
    }
    /*No child was ever published. Retire the failed native admission itself;
     * there is no request to stop/join, no payload, and no FDA90 callback.
     * Preparation may still own old resources on an earlier failure, so only
     * its completed state2 preparation can become an idle failed entry here. */
    if(loader->start_phase==1&&head>=0&&(size_t)head<effects->count)effects->states[head].state=0;
    (void)queue_pop(&loader->effect);(void)queue_pop(&loader->source);(void)queue_pop(&loader->kind);(void)queue_pop(&loader->options);
    loader->active=0;loader->start_phase=0;loader->start_error=loader->prepare_error=0;*done=1;
    if(loader->discard_queued)return 0;
    loader->restart_pending=1;return start_after_remove(loader);
   }
   loader->cancel_effect=queue_pop(&loader->effect);loader->cancel_source=queue_pop(&loader->source);
   loader->cancel_kind=queue_pop(&loader->kind);(void)queue_pop(&loader->options);
   loader->cancel_phase=1;
  }
 }
 if(loader->cancel_phase){
  if(loader->cancel_kind<0||loader->cancel_kind>2)return ENOTSUP;
  if(loader->cancel_phase!=3&&!loader->request)return EBUSY;
  if(loader->cancel_phase==1){struct ssx3_native_async_file_retirement child={0};int32_t result=-1;
   int error=ssx3_native_async_file_stop_continue(loader->request,&result,&child);
   if(child.operation_error&&!loader->remove_operation_error)loader->remove_operation_error=child.operation_error;
   if(child.cleanup_error&&!loader->remove_error)loader->remove_error=child.cleanup_error;
   if(!child.completed)return error?error:EBUSY;loader->cancel_result=result;loader->cancel_phase=2;
  }
  if(loader->cancel_phase==2){struct ssx3_native_async_file_retirement child={0};struct ssx3_native_file_result result={0};size_t transferred=0;
   int error=ssx3_native_async_file_retire_continue(loader->request,&transferred,&result,&child);
   if(child.operation_error&&!loader->remove_operation_error)loader->remove_operation_error=child.operation_error;
   if(child.cleanup_error&&!loader->remove_error)loader->remove_error=child.cleanup_error;
   if(!child.completed)return error?error:EBUSY;loader->cancel_phase=4;
  }
  if(loader->cancel_phase==4){struct ssx3_native_async_file_retirement child={0};struct ssx3_native_file_result result={0};
   int error=ssx3_native_async_file_close_continue(&loader->request,&result,&child);
   if(child.operation_error&&!loader->remove_operation_error)loader->remove_operation_error=child.operation_error;
   if(child.cleanup_error&&!loader->remove_error)loader->remove_error=child.cleanup_error;
   if(!child.completed)return error?error:EBUSY;
   ssx3_sound_effect_buffer_release(&loader->request_buffer);loader->cancel_status=loader->cancel_result==1?1:2;loader->cancel_phase=3;
  }
  if(loader->cancel_phase==3){
   int32_t id=loader->cancel_effect,source=loader->cancel_source;
   if(id<0||(size_t)id>=effects->count||source<0||source>=6)return EINVAL;
   struct ssx3_script_sound_effect *entry=&effects->states[id];
   if(entry->bank_slot!=-1||entry->file||entry->source_archive||entry->file_operation)return EBUSY;
   size_t length=strnlen(loader->paths[source],sizeof loader->paths[source]);
   if(length==sizeof loader->paths[source])return EINVAL;
   char *name=malloc(length+1);if(!name)return ENOMEM;
   memcpy(name,loader->paths[source],length+1);free(entry->file_name);entry->file_name=name;
   /* FDD00 -> FDA90: concrete 11BA60 is a return, then nonzero status
    * stores state zero and the source -1 bank handle. */
   entry->bank_slot=-1;entry->state=0;loader->active=0;loader->cancel_phase=0;
   loader->start_phase=0;loader->start_error=loader->prepare_error=0;*done=1;
   if(loader->discard_queued){loader->effect.read=loader->effect.write;loader->source.read=loader->source.write;loader->kind.read=loader->kind.write;loader->options.read=loader->options.write;return 0;}
   loader->restart_pending=1;return start_after_remove(loader);
  }
 }
 size_t count=(loader->effect.write+6-loader->effect.read)%6;
 for(size_t i=0;i<count;i++){
  int32_t value=queue_pop(&loader->effect);
  if(value==effect){(void)queue_pop(&loader->source);(void)queue_pop(&loader->kind);(void)queue_pop(&loader->options);}
  else {queue_push(&loader->effect,value);value=queue_pop(&loader->source);queue_push(&loader->source,value);
   value=queue_pop(&loader->kind);queue_push(&loader->kind,value);
   value=queue_pop(&loader->options);queue_push(&loader->options,value);}
 }
 /* FC7D0 starts the first remaining operation if no request is active. */
 *done=1;if(!loader->active)return start_after_remove(loader);
 return 0;
}
int ssx3_sound_loader_remove_effect_continue(struct ssx3_sound_loader *loader,struct ssx3_script_sound_effects *effects,int32_t effect,
 struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!loader||!effects||!loader->effect.items||!loader->source.items||!loader->kind.items||!loader->options.items)return EINVAL;
 if(loader->effects&&loader->effects!=effects)return EBUSY;
 if(loader->remove_running||(loader->remove_active&&loader->remove_effect!=effect))return EBUSY;
 loader->remove_active=loader->remove_running=1;loader->remove_effect=effect;int completed=0;
 int error=remove_effect(loader,effects,effect,&completed);loader->remove_running=0;
 out->operation_error=loader->remove_operation_error;out->cleanup_error=loader->remove_error;out->completed=(unsigned)completed;
 if(!completed)return error?error:EBUSY;
 if(error&&!out->operation_error)out->operation_error=error;
 loader->remove_error=loader->remove_operation_error=0;loader->remove_active=0;return out->cleanup_error;
}
int ssx3_sound_loader_remove_effect(struct ssx3_sound_loader *loader,struct ssx3_script_sound_effects *effects,int32_t effect)
{
 struct ssx3_sound_cancel_outcome out={0};int error=ssx3_sound_loader_remove_effect_continue(loader,effects,effect,&out);
 return out.operation_error?out.operation_error:error;
}
int ssx3_sound_loader_construct(struct ssx3_sound_loader *loader)
{
 if(!loader||loader->effect.items||loader->source.items||loader->kind.items||loader->options.items)return EINVAL;
 loader->active=0;loader->request=NULL;loader->destination=NULL;loader->destination_size=0;loader->pending_bank=-1;
 int error=open_queue(&loader->effect);if(error)return error;
 error=open_queue(&loader->source);if(error)return error;
 error=open_queue(&loader->kind);if(error)return error;
 return open_queue(&loader->options);
}
int ssx3_sound_loader_quiesce_continue(struct ssx3_sound_loader *loader,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!loader)return EINVAL;
 loader->discard_queued=1;int error=0;
 if(loader->start_error&&!loader->operation_error)loader->operation_error=loader->start_error;
 if(loader->prepare_error&&!loader->cleanup_error)loader->cleanup_error=loader->prepare_error;
 if(loader->finish_phase){error=ssx3_sound_loader_update(loader);
  if(loader->finish_error&&!loader->operation_error)loader->operation_error=loader->finish_error;
  if(loader->finish_cleanup_error&&!loader->cleanup_error)loader->cleanup_error=loader->finish_cleanup_error;
  if(error&&loader->finish_phase)goto pending;
 }
 if(loader->active||loader->cancel_phase||loader->remove_active){
  int32_t effect=loader->remove_active?loader->remove_effect:loader->cancel_phase?loader->cancel_effect:queue_front(&loader->effect);
  struct ssx3_sound_cancel_outcome child={0};error=ssx3_sound_loader_remove_effect_continue(loader,loader->effects,effect,&child);
  if(child.operation_error&&!loader->operation_error)loader->operation_error=child.operation_error;
  if(child.cleanup_error&&!loader->cleanup_error)loader->cleanup_error=child.cleanup_error;
  if(!child.completed)goto pending;
 }
 if(loader->request||loader->pending_buffer||loader->pending_bank!=-1||loader->preparing){error=EBUSY;goto pending;}
 loader->effect.read=loader->effect.write;loader->source.read=loader->source.write;
 loader->kind.read=loader->kind.write;loader->options.read=loader->options.write;
 loader->restart_pending=loader->start_phase=0;
 out->operation_error=loader->operation_error;out->cleanup_error=loader->cleanup_error;out->completed=1;
 loader->operation_error=loader->cleanup_error=0;return out->cleanup_error;
pending:out->operation_error=loader->operation_error;out->cleanup_error=loader->cleanup_error;return error?error:EBUSY;
}
int ssx3_sound_loader_quiesce(struct ssx3_sound_loader *loader)
{
 struct ssx3_sound_cancel_outcome out={0};int error=ssx3_sound_loader_quiesce_continue(loader,&out);return out.operation_error?out.operation_error:error;
}
int ssx3_sound_loader_retire_continue(struct ssx3_sound_loader *loader,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;int error=ssx3_sound_loader_quiesce_continue(loader,out);if(!out->completed)return error;
 free(loader->destination);loader->destination=NULL;loader->destination_size=0;loader->discard_queued=0;return error;
}
int ssx3_sound_loader_retire(struct ssx3_sound_loader *loader)
{
 struct ssx3_sound_cancel_outcome out={0};int error=ssx3_sound_loader_retire_continue(loader,&out);return out.operation_error?out.operation_error:error;
}
int ssx3_sound_loader_ready_to_close(const struct ssx3_sound_loader *loader)
{
 if(!loader)return EINVAL;
 if(loader->active||loader->remove_active||loader->remove_running||loader->preparing||loader->request||loader->request_buffer||loader->pending_buffer||loader->pending_bank!=-1||loader->cancel_phase||loader->finish_phase||loader->effect.read!=loader->effect.write||loader->source.read!=loader->source.write||loader->kind.read!=loader->kind.write||loader->options.read!=loader->options.write)return EBUSY;
 return 0;
}
int ssx3_sound_loader_close(struct ssx3_sound_loader *loader)
{
 int error=ssx3_sound_loader_ready_to_close(loader);if(error)return error;
 free(loader->destination);free(loader->options.items);free(loader->kind.items);free(loader->source.items);free(loader->effect.items);memset(loader,0,sizeof *loader);return 0;
}
