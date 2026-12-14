#include "services/io/async_file_load.h"
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
struct ssx3_native_async_file_load;
struct async_callback {struct ssx3_native_async_file_load *owner;struct async_callback *previous;};
static _Thread_local struct async_callback *current_callback;
struct child {struct ssx3_native_file_request request;struct ssx3_native_async_file_load *owner;unsigned loans,retired;};
struct ssx3_native_async_file_load {
 struct ssx3_native_file_channel *channel;pthread_mutex_t lock;pthread_cond_t changed;
 char *path;unsigned char *destination;size_t requested,transferred;
 struct ssx3_native_file *file;struct child *active,*orphan;
 struct ssx3_native_file_result failure;unsigned launchers,callbacks,close_stage;int done,close_failed,allocate_buffer,stop_requested,was_cancelled,join_admitted;
 int operation_error,pending_error,cancel_pending,join_running,join_error;_Atomic int cleanup_error;
};
static int callback_current(const struct ssx3_native_async_file_load *o)
{for(struct async_callback *c=current_callback;c;c=c->previous)if(c->owner==o)return 1;return 0;}
static void cleanup_failure(struct ssx3_native_async_file_load *o,int error)
{if(error){int expected=0;atomic_compare_exchange_strong(&o->cleanup_error,&expected,error);}}
static void completed(struct ssx3_native_file_request *,void *);
static void remember(struct ssx3_native_async_file_load *o,struct ssx3_native_file_result result)
{
 if(o->failure.status==SSX3_NATIVE_FILE_OK&&!o->failure.native_error)o->failure=result;
 else if(result.native_error&&!o->failure.native_error)o->failure.native_error=result.native_error;
}
static int result_error(const struct ssx3_native_file_result *result)
{return result->native_error?result->native_error:result->status==SSX3_NATIVE_FILE_UNSUPPORTED?ENOTSUP:result->status==SSX3_NATIVE_FILE_RESOURCE?EIO:0;}
static void remember_job(struct ssx3_native_async_file_load *o,enum ssx3_native_file_job job,struct ssx3_native_file_result result)
{
 remember(o,result);int error=result_error(&result);
 if(job==SSX3_NATIVE_FILE_CLOSE&&!error&&result.status!=SSX3_NATIVE_FILE_OK)error=EIO;
 if(job==SSX3_NATIVE_FILE_CLOSE){cleanup_failure(o,error);}
 else if(error&&!o->operation_error)o->operation_error=error;
}
static void retirement_snapshot(struct ssx3_native_async_file_load *o,struct ssx3_native_async_file_retirement *out)
{out->completed=o->done&&!o->active&&!o->orphan&&!o->callbacks&&!o->launchers&&!o->file;out->operation_error=o->operation_error;out->cleanup_error=o->cleanup_error;}
/* Called with o->lock held; the real cancellation may invoke completed on
 * this thread, so both owner and child stay leased across the unlocked call. */
static int cancel_active(struct ssx3_native_async_file_load *o)
{
 struct child *c=o->active;if(!c)return 0;
 ++c->loans;++o->launchers;pthread_mutex_unlock(&o->lock);
 enum ssx3_native_file_cancel_outcome outcome;
 int e=ssx3_native_file_cancel(o->channel,&c->request,&outcome);
 pthread_mutex_lock(&o->lock);--o->launchers;
 o->cancel_pending=e&&outcome==SSX3_NATIVE_FILE_CANCEL_UNCHANGED;
 if(e&&outcome!=SSX3_NATIVE_FILE_CANCEL_UNCHANGED)cleanup_failure(o,e);
 if(!--c->loans&&c->retired)free(c);
 pthread_cond_broadcast(&o->changed);return e;
}
/* launch is entered with the owner lock held and returns with it held. An
 * installed callback can run synchronously, so no lock is held across it. */
static void launch(struct ssx3_native_async_file_load *o,enum ssx3_native_file_job job,size_t amount)
{
 struct child *c=calloc(1,sizeof *c);
 if(!c){struct ssx3_native_file_result e={.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=ENOMEM};remember_job(o,job,e);o->pending_error=ENOMEM;if(!o->file)o->done=1;else o->close_failed=1;pthread_cond_broadcast(&o->changed);return;}
 c->owner=o;c->request.job=job;c->request.priority=job==SSX3_NATIVE_FILE_OPEN?100:99;
 if(job==SSX3_NATIVE_FILE_OPEN)c->request.input.open.path=o->path;
 else if(job==SSX3_NATIVE_FILE_SIZE)c->request.input.size.file=o->file;
 else if(job==SSX3_NATIVE_FILE_READ){c->request.input.read.file=o->file;c->request.input.read.offset=(int32_t)o->transferred;c->request.input.read.buffer=o->destination?o->destination+o->transferred:NULL;c->request.input.read.bytes=amount;}
 else c->request.input.close.file=o->file;
 o->active=c;o->pending_error=0;++o->launchers;pthread_mutex_unlock(&o->lock);
 int submitted=ssx3_native_file_submit(o->channel,&c->request);
 int installed=submitted&&ssx3_native_file_set_completion(o->channel,&c->request,completed,c);
 pthread_mutex_lock(&o->lock);--o->launchers;
 if(!submitted){o->active=NULL;remember_job(o,job,c->request.result);o->pending_error=result_error(&c->request.result);if(!o->pending_error)o->pending_error=EIO;free(c);if(!o->file)o->done=1;else o->close_failed=1;}
 else if(!installed){o->orphan=c;o->pending_error=EIO;remember_job(o,job,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=EIO});}
 /* A stop can race the period before submit. Retry it after publication of
  * the child so a pending request is not missed. */
 if(submitted&&o->stop_requested&&o->active){int e=cancel_active(o);if(e)o->pending_error=e;}
 pthread_cond_broadcast(&o->changed);
}
static void completed(struct ssx3_native_file_request *q,void *context)
{
 struct child *c=context;struct ssx3_native_async_file_load *o=c->owner;
 enum ssx3_native_file_job job=q->job;struct ssx3_native_file *closing=job==SSX3_NATIVE_FILE_CLOSE?q->input.close.file:NULL;
 struct ssx3_native_file_retire_outcome retired={0};int retirement=ssx3_native_file_retire_continue(o->channel,q,&retired);
 cleanup_failure(o,retired.cleanup_error);
 if(!retired.completed){
  pthread_mutex_lock(&o->lock);o->orphan=c;o->pending_error=retirement?retirement:EIO;
  pthread_cond_broadcast(&o->changed);pthread_mutex_unlock(&o->lock);return;
 }
 struct ssx3_native_file_result result=retired.request_result;
 pthread_mutex_lock(&o->lock);++o->callbacks;o->active=NULL;if(o->orphan==c)o->orphan=NULL;
 if(result.cancelled)o->was_cancelled=1;
 if(result.status!=SSX3_NATIVE_FILE_OK||result.native_error)remember_job(o,job,result);
 if(retired.worker_error&&!o->operation_error)o->operation_error=retired.worker_error;
 if(q->result.status!=SSX3_NATIVE_FILE_OK||q->result.native_error)remember(o,q->result);
 if(retired.cleanup_error)remember(o,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=retired.cleanup_error});
 if(job==SSX3_NATIVE_FILE_OPEN){o->file=result.file;if(!o->file)o->done=1;}
 else if(job==SSX3_NATIVE_FILE_SIZE){
  if(result.status==SSX3_NATIVE_FILE_OK&&!result.native_error&&!o->stop_requested){
   if(result.size>INT32_MAX)remember_job(o,job,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=EOVERFLOW});
   else {o->requested=(size_t)result.size;o->destination=malloc(o->requested?o->requested:1);
    if(!o->destination)remember_job(o,job,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=ENOMEM});}
  }
 }
 else if(job==SSX3_NATIVE_FILE_READ)o->transferred+=result.transferred;
 else {if(!q->input.close.file){o->file=NULL;if(o->failure.file==closing)o->failure.file=NULL;}else {remember_job(o,job,result);o->pending_error=result_error(&result);if(!o->pending_error)o->pending_error=EIO;o->close_failed=1;}o->done=1;}
 struct async_callback callback={o,current_callback};current_callback=&callback;
 int okay=o->failure.status==SSX3_NATIVE_FILE_OK&&!o->failure.native_error&&!o->stop_requested;
 if(job==SSX3_NATIVE_FILE_OPEN&&o->file&&okay&&o->allocate_buffer)launch(o,SSX3_NATIVE_FILE_SIZE,0);
 else if(okay&&((job==SSX3_NATIVE_FILE_OPEN&&o->file&&!o->allocate_buffer)||
                 (job==SSX3_NATIVE_FILE_SIZE&&o->destination)||
                 (job==SSX3_NATIVE_FILE_READ&&result.transferred>=262144u))){
  size_t remaining=o->requested-o->transferred;if(remaining>262144u)remaining=262144u;launch(o,SSX3_NATIVE_FILE_READ,remaining);
 }else if(job!=SSX3_NATIVE_FILE_CLOSE&&o->file)launch(o,SSX3_NATIVE_FILE_CLOSE,0);
 current_callback=callback.previous;c->retired=1;if(!c->loans)free(c);--o->callbacks;pthread_cond_broadcast(&o->changed);pthread_mutex_unlock(&o->lock);
}
int ssx3_native_async_file_start(struct ssx3_native_async_file_load **out,struct ssx3_native_file_channel *channel,const char *path,void *buffer,size_t bytes,struct ssx3_native_file_result *result)
{
 if(!out||*out||!channel||!path||(!buffer&&bytes)||bytes>INT32_MAX||!result)return 0;
 *result=(struct ssx3_native_file_result){0};struct ssx3_native_async_file_load *o=calloc(1,sizeof *o);if(!o){result->status=SSX3_NATIVE_FILE_RESOURCE;result->native_error=ENOMEM;return 0;}
 size_t length=strlen(path);
 o->path=malloc(length+1);if(!o->path){free(o);result->status=SSX3_NATIVE_FILE_RESOURCE;result->native_error=ENOMEM;return 0;}
 memcpy(o->path,path,length+1);
 int e=pthread_mutex_init(&o->lock,NULL);if(e){free(o->path);free(o);result->status=SSX3_NATIVE_FILE_RESOURCE;result->native_error=e;return 0;}
 e=pthread_cond_init(&o->changed,NULL);if(e){pthread_mutex_destroy(&o->lock);free(o->path);free(o);result->status=SSX3_NATIVE_FILE_RESOURCE;result->native_error=e;return 0;}
 atomic_init(&o->cleanup_error,0);o->channel=channel;o->destination=buffer;o->requested=bytes;*out=o;
 pthread_mutex_lock(&o->lock);launch(o,SSX3_NATIVE_FILE_OPEN,0);*result=o->failure;pthread_mutex_unlock(&o->lock);
 return result->status==SSX3_NATIVE_FILE_OK&&!result->native_error;
}
int ssx3_native_async_file_start_allocated(struct ssx3_native_async_file_load **out,struct ssx3_native_file_channel *channel,const char *path,struct ssx3_native_file_result *result)
{
 if(!out||*out||!channel||!path||!result)return 0;
 *result=(struct ssx3_native_file_result){0};struct ssx3_native_async_file_load *o=calloc(1,sizeof *o);
 if(!o){result->status=SSX3_NATIVE_FILE_RESOURCE;result->native_error=ENOMEM;return 0;}
 size_t length=strlen(path);
 o->path=malloc(length+1);if(!o->path){free(o);result->status=SSX3_NATIVE_FILE_RESOURCE;result->native_error=ENOMEM;return 0;}
 memcpy(o->path,path,length+1);
 int e=pthread_mutex_init(&o->lock,NULL);if(e){free(o->path);free(o);result->status=SSX3_NATIVE_FILE_RESOURCE;result->native_error=e;return 0;}
 e=pthread_cond_init(&o->changed,NULL);if(e){pthread_mutex_destroy(&o->lock);free(o->path);free(o);result->status=SSX3_NATIVE_FILE_RESOURCE;result->native_error=e;return 0;}
 atomic_init(&o->cleanup_error,0);o->channel=channel;o->allocate_buffer=1;*out=o;
 pthread_mutex_lock(&o->lock);launch(o,SSX3_NATIVE_FILE_OPEN,0);*result=o->failure;pthread_mutex_unlock(&o->lock);
 return result->status==SSX3_NATIVE_FILE_OK&&!result->native_error;
}
int ssx3_native_async_file_take_buffer(struct ssx3_native_async_file_load *o,unsigned char **out,size_t *bytes)
{
 if(!o||!out||*out||!bytes||callback_current(o))return 0;pthread_mutex_lock(&o->lock);
 if(!o->allocate_buffer||o->stop_requested||o->was_cancelled||!o->done||o->active||o->orphan||o->callbacks||o->launchers||o->file||
    o->failure.status!=SSX3_NATIVE_FILE_OK||o->failure.native_error||!o->destination){pthread_mutex_unlock(&o->lock);return 0;}
 *out=o->destination;*bytes=o->transferred;o->destination=NULL;pthread_mutex_unlock(&o->lock);return 1;
}
static int stop_continue(struct ssx3_native_async_file_load *o,int32_t *game_result,struct ssx3_native_async_file_retirement *out,int force)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_async_file_retirement){0};
 if(!o||!game_result)return EINVAL;*game_result=-1;if(callback_current(o))return EDEADLK;
 int error=pthread_mutex_lock(&o->lock);if(error){cleanup_failure(o,error);out->cleanup_error=o->cleanup_error;return error;}
 if(force||(!o->stop_requested&&(o->active||!o->join_admitted))){o->stop_requested=1;o->cancel_pending=1;*game_result=1;}
 if(o->cancel_pending){if(o->active)error=cancel_active(o);else o->cancel_pending=0;}
 retirement_snapshot(o,out);out->completed=!o->cancel_pending;
 int unlock=pthread_mutex_unlock(&o->lock);cleanup_failure(o,unlock);out->cleanup_error=o->cleanup_error;
 return error?error:unlock;
}
int ssx3_native_async_file_stop_continue(struct ssx3_native_async_file_load *o,int32_t *game_result,struct ssx3_native_async_file_retirement *out)
{return stop_continue(o,game_result,out,0);}
int ssx3_native_async_file_stop(struct ssx3_native_async_file_load *o,int *error)
{
 if(!error)return 0;int32_t result=-1;struct ssx3_native_async_file_retirement out={0};
 *error=stop_continue(o,&result,&out,1);return out.completed&&!*error;
}
int ssx3_native_async_file_stop_attempt(struct ssx3_native_async_file_load *o,int32_t *game_result,int *error)
{
 if(!error)return 0;struct ssx3_native_async_file_retirement out={0};
 *error=ssx3_native_async_file_stop_continue(o,game_result,&out);return out.completed&&!*error;
}
int ssx3_native_async_file_retirement_status(struct ssx3_native_async_file_load *o,struct ssx3_native_async_file_retirement *out)
{
 if(!o||!out)return EINVAL;*out=(struct ssx3_native_async_file_retirement){0};if(callback_current(o))return EDEADLK;
 int error=pthread_mutex_lock(&o->lock);if(error)return error;retirement_snapshot(o,out);return pthread_mutex_unlock(&o->lock);
}
int ssx3_native_async_file_is_done(struct ssx3_native_async_file_load *o)
{if(!o||callback_current(o))return 0;pthread_mutex_lock(&o->lock);int done=o->done&&!o->active&&!o->orphan&&!o->file;pthread_mutex_unlock(&o->lock);return done;}
int ssx3_native_async_file_poll_progress(struct ssx3_native_async_file_load *o,int *ready,int *pending,struct ssx3_native_file_result *result)
{
 if(!o||!ready||!pending||!result)return EINVAL;
 *ready=0;*pending=0;if(callback_current(o))return EDEADLK;int error=pthread_mutex_lock(&o->lock);if(error)return error;
 *result=o->failure;result->cancelled|=o->was_cancelled;
 if(result->native_error||o->close_failed||result->status==SSX3_NATIVE_FILE_RESOURCE)
  error=result->native_error?result->native_error:EIO;
 else if(result->status==SSX3_NATIVE_FILE_UNSUPPORTED)
  error=result->native_error?result->native_error:ENOTSUP;
 else {*ready=o->done&&!o->active&&!o->orphan&&!o->file;
  if(!*ready&&!o->stop_requested&&!o->orphan&&!o->pending_error&&!o->operation_error&&!o->cleanup_error&&
     (o->active||o->callbacks||o->launchers))*pending=1;}
 int unlock=pthread_mutex_unlock(&o->lock);if(error||unlock)*pending=0;return error?error:unlock;
}
int ssx3_native_async_file_poll(struct ssx3_native_async_file_load *o,int *ready,struct ssx3_native_file_result *result)
{int pending=0;return ssx3_native_async_file_poll_progress(o,ready,&pending,result);}
int ssx3_native_async_file_can_publish(struct ssx3_native_async_file_load *o)
{if(!o||callback_current(o))return 0;pthread_mutex_lock(&o->lock);int ready=o->done&&!o->active&&!o->orphan&&!o->callbacks&&!o->launchers&&!o->file&&!o->stop_requested&&!o->was_cancelled&&o->failure.status==SSX3_NATIVE_FILE_OK&&!o->failure.native_error;pthread_mutex_unlock(&o->lock);return ready;}
static int join_attempt(struct ssx3_native_async_file_load *o,size_t *transferred,struct ssx3_native_file_result *result,int *completed_out,int *retired_out,int cleanup)
{
 if(completed_out)*completed_out=0;
 if(retired_out)*retired_out=0;
 if(!o||!transferred||!result)return 0;
 if(callback_current(o)){*result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=EDEADLK};return 0;}
 int error=pthread_mutex_lock(&o->lock);
 if(error){if(cleanup)cleanup_failure(o,error);*result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=error};return 0;}
 if(o->join_running){*result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=EBUSY};pthread_mutex_unlock(&o->lock);return 0;}
 o->join_running=1;o->join_error=0;o->close_failed=0;
 if(!o->stop_requested)o->join_admitted=1;
 while(!o->done||o->callbacks||o->launchers||o->file){
  if(o->close_failed){*result=o->failure;result->cancelled|=o->was_cancelled;*transferred=o->transferred;o->join_running=0;{int unlock=pthread_mutex_unlock(&o->lock);if(cleanup)cleanup_failure(o,unlock);}return 0;}
  if(!o->active&&!o->orphan&&!o->launchers&&o->file){o->done=0;launch(o,SSX3_NATIVE_FILE_CLOSE,0);if(!o->active){*result=o->failure;result->cancelled|=o->was_cancelled;*transferred=o->transferred;o->join_running=0;{int unlock=pthread_mutex_unlock(&o->lock);if(cleanup)cleanup_failure(o,unlock);}return 0;}continue;}
  if(o->orphan){struct child *c=o->orphan;enum ssx3_native_file_job job=c->request.job;++c->loans;++o->launchers;
   pthread_mutex_unlock(&o->lock);struct ssx3_native_file_wait_outcome waited={0};int e=ssx3_native_file_wait_continue(o->channel,&c->request,&waited);
   if(waited.completed)completed(&c->request,c);pthread_mutex_lock(&o->lock);
   if(waited.operation_error){if(!o->operation_error)o->operation_error=waited.operation_error;remember(o,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=waited.operation_error});}
   if(waited.cleanup_error){struct ssx3_native_file_result failed={.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=waited.cleanup_error};
    if(cleanup){remember(o,failed);cleanup_failure(o,waited.cleanup_error);}else remember_job(o,job,failed);}
   if(e&&!error)error=e;
   --o->launchers;if(!--c->loans&&c->retired)free(c);
   if(o->orphan){if(!error)error=o->pending_error?o->pending_error:EIO;break;}continue;}
  if(ssx3_native_file_is_designated_actor(o->channel)){enum ssx3_native_file_job job=o->active?o->active->request.job:SSX3_NATIVE_FILE_READ;
   pthread_mutex_unlock(&o->lock);int e=0;ssx3_native_file_pump_actor(o->channel,&e);pthread_mutex_lock(&o->lock);
   if(e){struct ssx3_native_file_result failed={.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=e};
    if(cleanup){remember(o,failed);cleanup_failure(o,e);}else remember_job(o,job,failed);error=e;break;}}
  else {int e=pthread_cond_wait(&o->changed,&o->lock);if(e){*transferred=o->transferred;*result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=e,.cancelled=o->was_cancelled};o->join_error=e;if(cleanup)cleanup_failure(o,e);o->join_running=0;{int unlock=pthread_mutex_unlock(&o->lock);if(cleanup)cleanup_failure(o,unlock);}return 0;}}
 }
 *transferred=o->transferred;*result=o->failure;result->cancelled|=o->was_cancelled;if(error&&!result->native_error){result->status=SSX3_NATIVE_FILE_RESOURCE;result->native_error=error;}
 if(result->native_error&&!o->failure.native_error)o->failure.native_error=result->native_error;
 o->join_error=error;
 if(completed_out)*completed_out=!error&&!result->native_error&&!o->stop_requested&&!o->was_cancelled&&
  result->status!=SSX3_NATIVE_FILE_RESOURCE&&result->status!=SSX3_NATIVE_FILE_UNSUPPORTED;
 /*Cleanup completion is the real absence of file/child/callback loans,
  * even if that completed operation failed. Keep its actual error in result;
  * callers must not mistake retirement for readable/successful payload. */
 if(retired_out)*retired_out=o->done&&!o->active&&!o->orphan&&!o->callbacks&&!o->launchers&&!o->file;
 o->join_running=0;int unlock=pthread_mutex_unlock(&o->lock);if(cleanup)cleanup_failure(o,unlock);return !unlock&&result->status==SSX3_NATIVE_FILE_OK&&!result->native_error;
}
int ssx3_native_async_file_join(struct ssx3_native_async_file_load *o,size_t *bytes,struct ssx3_native_file_result *result)
{return join_attempt(o,bytes,result,NULL,NULL,0);}
int ssx3_native_async_file_join_attempt(struct ssx3_native_async_file_load *o,size_t *bytes,struct ssx3_native_file_result *result)
{int completed=0;join_attempt(o,bytes,result,&completed,NULL,0);return completed;}
int ssx3_native_async_file_retire_attempt(struct ssx3_native_async_file_load *o,size_t *bytes,struct ssx3_native_file_result *result)
{int retired=0;join_attempt(o,bytes,result,NULL,&retired,1);return retired;}
int ssx3_native_async_file_retire_continue(struct ssx3_native_async_file_load *o,size_t *bytes,struct ssx3_native_file_result *result,struct ssx3_native_async_file_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_async_file_retirement){0};
 if(!o||!bytes||!result)return EINVAL;if(callback_current(o))return EDEADLK;int retired=0;join_attempt(o,bytes,result,NULL,&retired,1);
 int error=pthread_mutex_lock(&o->lock);if(error){cleanup_failure(o,error);out->cleanup_error=o->cleanup_error;return error;}retirement_snapshot(o,out);out->completed=retired;
 int pending=o->pending_error?o->pending_error:o->join_error;int unlock=pthread_mutex_unlock(&o->lock);
 cleanup_failure(o,unlock);out->cleanup_error=o->cleanup_error;if(unlock)return unlock;if(retired)return out->cleanup_error;
 return pending?pending:EBUSY;
}
int ssx3_native_async_file_close_continue(struct ssx3_native_async_file_load **owner,struct ssx3_native_file_result *result,struct ssx3_native_async_file_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_async_file_retirement){0};
 if(!owner||!*owner||!result)return EINVAL;
 struct ssx3_native_async_file_load *o=*owner;if(callback_current(o))return EDEADLK;int error=0;
 if(!o->close_stage){
  error=pthread_mutex_lock(&o->lock);if(error){cleanup_failure(o,error);out->cleanup_error=o->cleanup_error;return error;}
  retirement_snapshot(o,out);out->completed=0;
  if(!o->done||o->active||o->orphan||o->callbacks||o->launchers||o->file||o->join_running){
   *result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=EBUSY,.file=o->file};int unlock=pthread_mutex_unlock(&o->lock);
   cleanup_failure(o,unlock);out->cleanup_error=o->cleanup_error;return unlock?unlock:EBUSY;
  }
  error=pthread_mutex_unlock(&o->lock);if(!error)error=pthread_cond_destroy(&o->changed);
  if(error){cleanup_failure(o,error);out->cleanup_error=o->cleanup_error;return error;}o->close_stage=1;
 }
 out->operation_error=o->operation_error;
 error=pthread_mutex_destroy(&o->lock);if(error){cleanup_failure(o,error);out->cleanup_error=o->cleanup_error;return error;}
 *result=o->failure;result->cancelled|=o->was_cancelled;
 out->operation_error=o->operation_error;out->cleanup_error=o->cleanup_error;out->completed=1;
 if(o->allocate_buffer)free(o->destination);free(o->path);free(o);*owner=NULL;return out->cleanup_error;
}
int ssx3_native_async_file_close(struct ssx3_native_async_file_load **owner,struct ssx3_native_file_result *result)
{
 struct ssx3_native_async_file_retirement out={0};int error=ssx3_native_async_file_close_continue(owner,result,&out);
 if(!out.completed){if(result){result->status=SSX3_NATIVE_FILE_RESOURCE;result->native_error=error?error:EBUSY;}return 0;}
 return !error&&result->status==SSX3_NATIVE_FILE_OK&&!result->native_error;
}
