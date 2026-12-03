#include "native_strm_owner.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

struct ssx3_native_strm_io {
 struct ssx3_native_file_request request;
 struct ssx3_native_strm *owner;
 unsigned pins;
 bool done,published,boost_pending;
};

/* Implemented by the STRM state machine: it consumes the actual request
 * result and advances the selected file/ring before scheduling more work. */
void ssx3_native_strm_file_completed(struct ssx3_native_strm *,enum ssx3_native_file_job,struct ssx3_native_file_result);

static void completed(struct ssx3_native_file_request *request,void *context)
{
 struct ssx3_native_strm_io *io=context;
 struct ssx3_native_strm *owner=io->owner;
 enum ssx3_native_file_job job=request->job;
 struct ssx3_native_file_result result=request->result;
 if(!ssx3_native_file_retire(owner->channel,request)){
  pthread_mutex_lock(&owner->lock);owner->orphan=io;
  if(!owner->native_error)owner->native_error=EIO;
  pthread_cond_broadcast(&owner->changed);pthread_mutex_unlock(&owner->lock);return;
 }
 /* Retirement can change status and consume a CLOSE handle even while
  * recording a later worker error. Read the final native result and the
  * actual ownership transfer before the request allocation can be freed. */
 result=request->result;
 bool close_consumed=job==SSX3_NATIVE_FILE_CLOSE&&!request->input.close.file;
 pthread_mutex_lock(&owner->lock);
 ++owner->callbacks;
 if(close_consumed)owner->file=NULL;
 if(owner->active==io)owner->active=NULL;
 if(owner->orphan==io)owner->orphan=NULL;
 io->done=true;bool release=io->pins==0;
 pthread_mutex_unlock(&owner->lock);
 if(release)free(io);
 ssx3_native_strm_file_completed(owner,job,result);
 pthread_mutex_lock(&owner->lock);
 --owner->callbacks;pthread_cond_broadcast(&owner->changed);
 pthread_mutex_unlock(&owner->lock);
}

static int submit(struct ssx3_native_strm *owner,struct ssx3_native_strm_io *io)
{
 pthread_mutex_lock(&owner->lock);
 if(owner->active||owner->orphan){pthread_mutex_unlock(&owner->lock);free(io);return EBUSY;}
 owner->active=io;io->pins=1;++owner->launchers;
 pthread_mutex_unlock(&owner->lock);
 int submitted=ssx3_native_file_submit(owner->channel,&io->request);
 int installed=submitted&&ssx3_native_file_set_completion(owner->channel,&io->request,completed,io);
 pthread_mutex_lock(&owner->lock);
 int error=0;
 if(!submitted){
  owner->active=NULL;
  error=io->request.result.native_error?io->request.result.native_error:EIO;
  if(owner->failure.status==SSX3_NATIVE_FILE_OK&&!owner->failure.native_error)owner->failure=io->request.result;
  if(!owner->failure.native_error)owner->failure.native_error=error;
  if(!owner->native_error)owner->native_error=error;
  io->done=true;
 }else if(!installed){
  owner->orphan=io;error=EIO;
  if(owner->failure.status==SSX3_NATIVE_FILE_OK&&!owner->failure.native_error)
   owner->failure=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=error};
  if(!owner->native_error)owner->native_error=error;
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
 struct ssx3_native_strm_io *io=make_io(owner,SSX3_NATIVE_FILE_CLOSE,priority);if(!io)return ENOMEM;
 io->request.input.close.file=owner->file;return submit(owner,io);
}
int ssx3_native_strm_reap_orphan(struct ssx3_native_strm *owner)
{
 if(!owner)return EINVAL;
 pthread_mutex_lock(&owner->lock);struct ssx3_native_strm_io *io=owner->orphan;
 pthread_mutex_unlock(&owner->lock);if(!io)return 0;
 int wait_error=0;(void)ssx3_native_file_wait(owner->channel,&io->request,&wait_error);
 completed(&io->request,io);
 pthread_mutex_lock(&owner->lock);bool still_orphaned=owner->orphan!=NULL;pthread_mutex_unlock(&owner->lock);
 return wait_error?wait_error:(still_orphaned?EIO:0);
}

/* Pin the exact published request across the channel admission and callback.
 * Never acquire the channel mutex with the STRM mutex held: file callbacks
 * retire through the channel before they acquire the STRM mutex. */
int ssx3_native_strm_join_worker(struct ssx3_native_strm *owner,bool *joined)
{
 if(!owner||!joined)return EINVAL;*joined=false;
 int error=pthread_mutex_lock(&owner->lock);if(error)return error;
 struct ssx3_native_strm_io *io=owner->active;
 if(!io||!io->published){
  if(owner->callbacks||owner->launchers){
   *joined=true;
   while(!owner->native_error&&(owner->callbacks||owner->launchers)&&
         (!owner->active||!owner->active->published)){
    error=pthread_cond_wait(&owner->changed,&owner->lock);if(error)break;
   }
  }
  if(!error&&owner->native_error)error=owner->native_error;
  int unlock=pthread_mutex_unlock(&owner->lock);return error?error:unlock;
 }
 if(io->pins==UINT_MAX){pthread_mutex_unlock(&owner->lock);return EOVERFLOW;}
 ++io->pins;*joined=true;
 error=pthread_mutex_unlock(&owner->lock);if(error)return error;
 struct ssx3_native_file_dependency dependency={0};
 error=ssx3_native_file_dependency_begin(owner->channel,&io->request,&dependency);
 if(!error){
  error=pthread_mutex_lock(&owner->lock);
  if(!error){
   while(!owner->native_error&&!io->done){error=pthread_cond_wait(&owner->changed,&owner->lock);if(error)break;}
   if(!error&&owner->native_error)error=owner->native_error;
   int unlock=pthread_mutex_unlock(&owner->lock);if(!error)error=unlock;
  }
 }
 int release=ssx3_native_file_dependency_end(owner->channel,&dependency);
 if(release&&dependency.worker)return error?error:release; /* still admitted: retain request */
 if(!error)error=release; /* a completed revoke can report a late unlock error */
 int lock=pthread_mutex_lock(&owner->lock);if(lock)return error?error:lock;
 --io->pins;bool free_io=io->done&&!io->pins;
 int unlock=pthread_mutex_unlock(&owner->lock);if(free_io)free(io);
 return error?error:unlock;
}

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
