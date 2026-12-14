#include "services/io/strm_owner.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

struct strm_callback {struct ssx3_native_strm *owner;struct strm_callback *previous;};
static _Thread_local struct strm_callback *current_callback;

struct ssx3_native_strm_io {
 struct ssx3_native_file_request request;
 struct ssx3_native_strm *owner;
 unsigned pins;
 struct ssx3_native_file_dependency dependency;
 bool done,published,boost_pending,cleanup,join_held,join_running;
};

/* Implemented by the STRM state machine: it consumes the actual request
 * result and advances the selected file/ring before scheduling more work. */
void ssx3_native_strm_file_completed(struct ssx3_native_strm *,enum ssx3_native_file_job,struct ssx3_native_file_result,bool,int);

void ssx3_native_strm_io_failure(struct ssx3_native_strm *,enum ssx3_native_file_job,struct ssx3_native_file_result,bool);

static void completed(struct ssx3_native_file_request *request,void *context)
{
 struct ssx3_native_strm_io *io=context;
 struct ssx3_native_strm *owner=io->owner;
 enum ssx3_native_file_job job=request->job;struct ssx3_native_file *closing=job==SSX3_NATIVE_FILE_CLOSE?request->input.close.file:NULL;
 struct ssx3_native_file_retire_outcome retired={0};int retirement=ssx3_native_file_retire_continue(owner->channel,request,&retired);
 if(!retired.completed){
  pthread_mutex_lock(&owner->lock);owner->orphan=io;
  if(retired.cleanup_error)ssx3_native_strm_io_failure(owner,job,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=retired.cleanup_error},true);
  owner->pending_error=retirement?retirement:EIO;
  pthread_cond_broadcast(&owner->changed);pthread_mutex_unlock(&owner->lock);return;
 }
 struct ssx3_native_file_result result=retired.request_result;
 bool close_consumed=job==SSX3_NATIVE_FILE_CLOSE&&!request->input.close.file;
 pthread_mutex_lock(&owner->lock);
 ++owner->callbacks;
 if(retired.cleanup_error)ssx3_native_strm_io_failure(owner,job,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=retired.cleanup_error},true);
 if(close_consumed){owner->file=NULL;if(owner->failure.file==closing)owner->failure.file=NULL;if(owner->cleanup_failure.file==closing)owner->cleanup_failure.file=NULL;}
 if(owner->active==io)owner->active=NULL;
 if(owner->orphan==io)owner->orphan=NULL;
 io->done=true;bool release=io->pins==0,cleanup=io->cleanup;
 pthread_mutex_unlock(&owner->lock);
 if(release)free(io);
 struct strm_callback callback={owner,current_callback};current_callback=&callback;
 ssx3_native_strm_file_completed(owner,job,result,cleanup,retired.worker_error);current_callback=callback.previous;
 pthread_mutex_lock(&owner->lock);
 --owner->callbacks;pthread_cond_broadcast(&owner->changed);
 pthread_mutex_unlock(&owner->lock);
}

static int submit(struct ssx3_native_strm *owner,struct ssx3_native_strm_io *io)
{
 pthread_mutex_lock(&owner->lock);
 if(owner->active||owner->orphan){pthread_mutex_unlock(&owner->lock);free(io);return EBUSY;}
 io->cleanup=owner->retirement_kind!=0;owner->pending_error=0;
 owner->active=io;io->pins=1;++owner->launchers;
 pthread_mutex_unlock(&owner->lock);
 int submitted=ssx3_native_file_submit(owner->channel,&io->request);
 int installed=submitted&&ssx3_native_file_set_completion(owner->channel,&io->request,completed,io);
 pthread_mutex_lock(&owner->lock);
 int error=0;
 if(!submitted){
  owner->active=NULL;
  error=io->request.result.native_error?io->request.result.native_error:EIO;
  struct ssx3_native_file_result result=io->request.result;if(!result.native_error)result.native_error=error;
  ssx3_native_strm_io_failure(owner,io->request.job,result,io->cleanup);
  io->done=true;
 }else if(!installed){
  owner->orphan=io;error=EIO;
  ssx3_native_strm_io_failure(owner,io->request.job,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=error},io->cleanup);
 }
 io->published=submitted;
 bool boost=submitted&&io->boost_pending;io->boost_pending=false;
 unsigned char boost_priority=owner->boost_priority;
 pthread_mutex_unlock(&owner->lock);
 if(boost){int changed=0;int e=ssx3_native_file_reprioritize(owner->channel,&io->request,boost_priority,&changed);if(e&&!error)error=e;}
 pthread_mutex_lock(&owner->lock);
 --owner->launchers;io->pins--;bool release=io->done&&!io->pins;
 pthread_cond_broadcast(&owner->changed);pthread_mutex_unlock(&owner->lock);
 if(release)free(io);
 return error;
}
static struct ssx3_native_strm_io *make_io(struct ssx3_native_strm *owner,enum ssx3_native_file_job job,unsigned char priority)
{
 if(!owner||!owner->channel)return NULL;
 struct ssx3_native_strm_io *io=calloc(1,sizeof(*io));if(!io)return NULL;
 io->owner=owner;io->request.job=job;io->request.priority=priority;return io;
}
int ssx3_native_strm_submit_open(struct ssx3_native_strm *owner,const char *path,unsigned char priority)
{
 if(!owner||!path)return EINVAL;
 struct ssx3_native_strm_io *io=make_io(owner,SSX3_NATIVE_FILE_OPEN,priority);if(!io)return ENOMEM;
 io->request.input.open.path=path;return submit(owner,io);
}
int ssx3_native_strm_submit_read(struct ssx3_native_strm *owner,int32_t offset,void *buffer,size_t bytes,unsigned char priority)
{
 if(!owner||!owner->file||(!buffer&&bytes))return EINVAL;
 struct ssx3_native_strm_io *io=make_io(owner,SSX3_NATIVE_FILE_READ,priority);if(!io)return ENOMEM;
 io->request.input.read.file=owner->file;io->request.input.read.offset=offset;
 io->request.input.read.buffer=buffer;io->request.input.read.bytes=bytes;return submit(owner,io);
}
int ssx3_native_strm_submit_close(struct ssx3_native_strm *owner,unsigned char priority)
{
 if(!owner||!owner->file)return EINVAL;
 struct ssx3_native_strm_io *io=make_io(owner,SSX3_NATIVE_FILE_CLOSE,priority);if(!io){ssx3_native_strm_io_failure(owner,SSX3_NATIVE_FILE_CLOSE,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=ENOMEM},owner->retirement_kind!=0);return ENOMEM;}
 io->request.input.close.file=owner->file;return submit(owner,io);
}
int ssx3_native_strm_reap_orphan_continue(struct ssx3_native_strm *owner,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};if(!owner)return EINVAL;
 int error=pthread_mutex_lock(&owner->lock);if(error)return error;
 out->operation_error=owner->native_error;out->cleanup_error=owner->cleanup_error;
 struct ssx3_native_strm_io *io=owner->orphan;
 if(!io){out->completed=1;int unlock=pthread_mutex_unlock(&owner->lock);if(unlock&&!out->cleanup_error)out->cleanup_error=unlock;return out->cleanup_error;}
 if(io->pins==UINT_MAX||owner->calls==UINT_MAX){pthread_mutex_unlock(&owner->lock);return EOVERFLOW;}
 ++io->pins;++owner->calls;error=pthread_mutex_unlock(&owner->lock);if(error)return error;
 struct ssx3_native_file_wait_outcome waited={0};int wait_result=ssx3_native_file_wait_continue(owner->channel,&io->request,&waited);
 if(waited.completed)completed(&io->request,io);
 error=pthread_mutex_lock(&owner->lock);if(error)return error;
 if(waited.operation_error)ssx3_native_strm_io_failure(owner,io->request.job,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=waited.operation_error},false);
 if(waited.cleanup_error)ssx3_native_strm_io_failure(owner,io->request.job,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=waited.cleanup_error},true);
 out->completed=io->done;--owner->calls;--io->pins;bool release=io->done&&!io->pins;
 out->operation_error=owner->native_error;out->cleanup_error=owner->cleanup_error;
 out->pending_io=owner->active||owner->orphan||owner->joining||owner->callbacks||owner->launchers;
 int unlock=pthread_mutex_unlock(&owner->lock);if(release)free(io);
 if(unlock&&!out->cleanup_error)out->cleanup_error=unlock;
 return out->completed?out->cleanup_error:error?error:wait_result?wait_result:EBUSY;
}
int ssx3_native_strm_reap_orphan(struct ssx3_native_strm *owner)
{struct ssx3_native_strm_retirement out={0};int e=ssx3_native_strm_reap_orphan_continue(owner,&out);return out.completed&&out.operation_error?out.operation_error:e;}
static int join_worker(struct ssx3_native_strm *owner,bool *joined,int cleanup)
{
 if(!owner||!joined)return EINVAL;*joined=false;
 for(struct strm_callback *c=current_callback;c;c=c->previous)if(c->owner==owner)return EDEADLK;
 int error=pthread_mutex_lock(&owner->lock);if(error)return error;
 struct ssx3_native_strm_io *io=owner->joining?owner->joining:owner->active?owner->active:owner->orphan;
 if(!io||!io->published){
  if(owner->callbacks||owner->launchers){*joined=true;
   while((owner->callbacks||owner->launchers)&&(!owner->active||!owner->active->published)){
    error=pthread_cond_wait(&owner->changed,&owner->lock);if(error)break;
   }
  }
  int failure=cleanup?0:owner->native_error;int unlock=pthread_mutex_unlock(&owner->lock);return error?error:failure?failure:unlock;
 }
 if(io->join_running){pthread_mutex_unlock(&owner->lock);return EBUSY;}
 if(!io->join_held){if(io->pins==UINT_MAX||owner->calls==UINT_MAX){pthread_mutex_unlock(&owner->lock);return EOVERFLOW;}
  ++io->pins;++owner->calls;io->join_held=true;owner->joining=io;
 }
 io->join_running=true;*joined=true;bool orphan=owner->orphan==io,done=io->done;
 enum ssx3_native_file_job job=io->request.job;
 error=pthread_mutex_unlock(&owner->lock);if(error)return error;
 if(!done&&!io->dependency.worker){error=ssx3_native_file_dependency_begin(owner->channel,&io->request,&io->dependency);
  if(error&&io->dependency.worker)ssx3_native_strm_io_failure(owner,job,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=error},cleanup);}
 struct ssx3_native_file_wait_outcome waited={0};int wait_error=0;
 if(!error&&!done){int wait=ssx3_native_file_wait_continue(owner->channel,&io->request,&waited);wait_error=waited.operation_error;
  if(!waited.completed&&!waited.retired&&!error)error=wait?wait:EIO;
  if(orphan&&waited.completed)completed(&io->request,io);
 }
 int release=ssx3_native_file_dependency_end(owner->channel,&io->dependency);
 int lock=pthread_mutex_lock(&owner->lock);if(lock)return error?error:lock;
 if(waited.cleanup_error)ssx3_native_strm_io_failure(owner,job,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=waited.cleanup_error},cleanup);
 if(wait_error)ssx3_native_strm_io_failure(owner,job,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=wait_error},false);
 if(release&&!io->dependency.worker)ssx3_native_strm_io_failure(owner,job,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=release},cleanup);
 io->join_running=false;
 if(io->dependency.worker){int unlock=pthread_mutex_unlock(&owner->lock);return error?error:release?release:unlock?unlock:EBUSY;}
 owner->joining=NULL;io->join_held=false;--owner->calls;--io->pins;
 bool free_io=io->done&&!io->pins,still_orphan=owner->orphan==io,callback_pending=waited.retired&&!io->done;
 int failure=cleanup?0:owner->native_error;int unlock=pthread_mutex_unlock(&owner->lock);if(free_io)free(io);
 return error?error:release?release:waited.cleanup_error?waited.cleanup_error:callback_pending?EBUSY:still_orphan?wait_error?wait_error:EIO:failure?failure:unlock;
}
int ssx3_native_strm_join_worker(struct ssx3_native_strm *owner,bool *joined)
{return join_worker(owner,joined,0);}
int ssx3_native_strm_join_cleanup(struct ssx3_native_strm *owner,bool *joined)
{return join_worker(owner,joined,1);}

static int32_t signed_bits(uint32_t bits)
{int32_t value;memcpy(&value,&bits,sizeof value);return value;}

/* 178440 -> 177CD0: change the boost only on the original signed threshold
 * crossing. A live request loan permits the file actor to finish concurrently. */
int ssx3_native_strm_set_threshold(struct ssx3_native_strm *owner,uint32_t threshold)
{
 if(!owner)return EINVAL;int error=pthread_mutex_lock(&owner->lock);if(error)return error;
 bool old_boost=signed_bits(owner->produced)<signed_bits(owner->threshold);
 bool new_boost=signed_bits(owner->produced)<signed_bits(threshold);
 owner->threshold=threshold;
 struct ssx3_native_strm_io *io=NULL;unsigned char priority=owner->boost_priority;
 if(old_boost!=new_boost){
  owner->boosted=new_boost;
  if(new_boost&&owner->state==1&&(io=owner->active)){
   if(!io->published){io->boost_pending=true;io=NULL;}
   else {
   if(io->pins==UINT_MAX||owner->calls==UINT_MAX){pthread_mutex_unlock(&owner->lock);return EOVERFLOW;}
   io->pins++;owner->calls++;
   }
  }
 }
 error=pthread_mutex_unlock(&owner->lock);if(error||!io)return error;
 int changed=0;error=ssx3_native_file_reprioritize(owner->channel,&io->request,priority,&changed);
 int lock_error=pthread_mutex_lock(&owner->lock);if(lock_error)return lock_error;
 io->pins--;owner->calls--;bool release=io->done&&!io->pins;
 pthread_cond_broadcast(&owner->changed);int unlock_error=pthread_mutex_unlock(&owner->lock);
 if(release)free(io);return error?error:unlock_error;
}

/* 1774C0 crosses downward when a routed segment is returned. */
int ssx3_native_strm_enable_boost(struct ssx3_native_strm *owner)
{
 if(!owner)return EINVAL;int error=pthread_mutex_lock(&owner->lock);if(error)return error;
 owner->boosted=true;struct ssx3_native_strm_io *io=NULL;unsigned char priority=owner->boost_priority;
 if(owner->state==1&&(io=owner->active)){
  if(!io->published){io->boost_pending=true;io=NULL;}
  else {if(io->pins==UINT_MAX||owner->calls==UINT_MAX){pthread_mutex_unlock(&owner->lock);return EOVERFLOW;}
   io->pins++;owner->calls++;}
 }
 error=pthread_mutex_unlock(&owner->lock);if(error||!io)return error;
 int changed=0;error=ssx3_native_file_reprioritize(owner->channel,&io->request,priority,&changed);
 int lock_error=pthread_mutex_lock(&owner->lock);if(lock_error)return lock_error;
 io->pins--;owner->calls--;bool release=io->done&&!io->pins;
 pthread_cond_broadcast(&owner->changed);int unlock_error=pthread_mutex_unlock(&owner->lock);
 if(release)free(io);return error?error:unlock_error;
}
