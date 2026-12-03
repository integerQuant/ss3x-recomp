#include "native_async_file_load.h"
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_native_async_file_load;
struct child {struct ssx3_native_file_request request;struct ssx3_native_async_file_load *owner;unsigned loans,retired;};
struct ssx3_native_async_file_load {
 struct ssx3_native_file_channel *channel;pthread_mutex_t lock;pthread_cond_t changed;
 char *path;unsigned char *destination;size_t requested,transferred;
 struct ssx3_native_file *file;struct child *active,*orphan;
 struct ssx3_native_file_result failure;unsigned launchers,callbacks,close_stage;int done,close_failed,allocate_buffer,stop_requested,was_cancelled,join_admitted;
};
static void completed(struct ssx3_native_file_request *,void *);
static void remember(struct ssx3_native_async_file_load *o,struct ssx3_native_file_result result)
{
 if(o->failure.status==SSX3_NATIVE_FILE_OK&&!o->failure.native_error)o->failure=result;
 else if(result.native_error&&!o->failure.native_error)o->failure.native_error=result.native_error;
}
/* Called with o->lock held; the real cancellation may invoke completed on
 * this thread, so both owner and child stay leased across the unlocked call. */
static int cancel_active(struct ssx3_native_async_file_load *o)
{
 struct child *c=o->active;if(!c)return 0;
 ++c->loans;++o->launchers;pthread_mutex_unlock(&o->lock);
 enum ssx3_native_file_cancel_outcome outcome;
 int e=ssx3_native_file_cancel(o->channel,&c->request,&outcome);
 pthread_mutex_lock(&o->lock);--o->launchers;
 if(!--c->loans&&c->retired)free(c);
 pthread_cond_broadcast(&o->changed);return e;
}
/* launch is entered with the owner lock held and returns with it held. An
 * installed callback can run synchronously, so no lock is held across it. */
static void launch(struct ssx3_native_async_file_load *o,enum ssx3_native_file_job job,size_t amount)
{
 struct child *c=calloc(1,sizeof *c);
 if(!c){struct ssx3_native_file_result e={.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=ENOMEM};remember(o,e);if(!o->file)o->done=1;else o->close_failed=1;pthread_cond_broadcast(&o->changed);return;}
 c->owner=o;c->request.job=job;c->request.priority=job==SSX3_NATIVE_FILE_OPEN?100:99;
 if(job==SSX3_NATIVE_FILE_OPEN)c->request.input.open.path=o->path;
 else if(job==SSX3_NATIVE_FILE_SIZE)c->request.input.size.file=o->file;
 else if(job==SSX3_NATIVE_FILE_READ){c->request.input.read.file=o->file;c->request.input.read.offset=(int32_t)o->transferred;c->request.input.read.buffer=o->destination?o->destination+o->transferred:NULL;c->request.input.read.bytes=amount;}
 else c->request.input.close.file=o->file;
 o->active=c;++o->launchers;pthread_mutex_unlock(&o->lock);
 int submitted=ssx3_native_file_submit(o->channel,&c->request);
 int installed=submitted&&ssx3_native_file_set_completion(o->channel,&c->request,completed,c);
 pthread_mutex_lock(&o->lock);--o->launchers;
 if(!submitted){o->active=NULL;remember(o,c->request.result);free(c);if(!o->file)o->done=1;else o->close_failed=1;}
 else if(!installed){o->orphan=c;remember(o,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=EIO});}
 /* A stop can race the period before submit. Retry it after publication of
  * the child so a pending request is not missed. */
 if(submitted&&o->stop_requested&&o->active){int e=cancel_active(o);if(e)remember(o,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=e});}
 pthread_cond_broadcast(&o->changed);
}
static void completed(struct ssx3_native_file_request *q,void *context)
{
 struct child *c=context;struct ssx3_native_async_file_load *o=c->owner;
 enum ssx3_native_file_job job=q->job;
 ssx3_native_file_retire(o->channel,q);struct ssx3_native_file_result result=q->result;
 pthread_mutex_lock(&o->lock);++o->callbacks;o->active=NULL;if(o->orphan==c)o->orphan=NULL;
 if(result.cancelled)o->was_cancelled=1;
 if(result.status!=SSX3_NATIVE_FILE_OK||result.native_error)remember(o,result);
 if(job==SSX3_NATIVE_FILE_OPEN){o->file=result.file;if(!o->file)o->done=1;}
 else if(job==SSX3_NATIVE_FILE_SIZE){
  if(result.status==SSX3_NATIVE_FILE_OK&&!result.native_error&&!o->stop_requested){
   if(result.size>INT32_MAX)remember(o,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=EOVERFLOW});
   else {o->requested=(size_t)result.size;o->destination=malloc(o->requested?o->requested:1);
    if(!o->destination)remember(o,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=ENOMEM});}
  }
 }
 else if(job==SSX3_NATIVE_FILE_READ)o->transferred+=result.transferred;
 else {if(!q->input.close.file)o->file=NULL;else {remember(o,result);o->close_failed=1;}o->done=1;}
 int okay=o->failure.status==SSX3_NATIVE_FILE_OK&&!o->failure.native_error&&!o->stop_requested;
 if(job==SSX3_NATIVE_FILE_OPEN&&o->file&&okay&&o->allocate_buffer)launch(o,SSX3_NATIVE_FILE_SIZE,0);
 else if(okay&&((job==SSX3_NATIVE_FILE_OPEN&&o->file&&!o->allocate_buffer)||
                 (job==SSX3_NATIVE_FILE_SIZE&&o->destination)||
                 (job==SSX3_NATIVE_FILE_READ&&result.transferred>=8192))){
  size_t remaining=o->requested-o->transferred;if(remaining>8192)remaining=8192;launch(o,SSX3_NATIVE_FILE_READ,remaining);
 }else if(job!=SSX3_NATIVE_FILE_CLOSE&&o->file)launch(o,SSX3_NATIVE_FILE_CLOSE,0);
 c->retired=1;if(!c->loans)free(c);--o->callbacks;pthread_cond_broadcast(&o->changed);pthread_mutex_unlock(&o->lock);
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
 o->channel=channel;o->destination=buffer;o->requested=bytes;*out=o;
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
 o->channel=channel;o->allocate_buffer=1;*out=o;
 pthread_mutex_lock(&o->lock);launch(o,SSX3_NATIVE_FILE_OPEN,0);*result=o->failure;pthread_mutex_unlock(&o->lock);
 return result->status==SSX3_NATIVE_FILE_OK&&!result->native_error;
}
int ssx3_native_async_file_take_buffer(struct ssx3_native_async_file_load *o,unsigned char **out,size_t *bytes)
{
 if(!o||!out||*out||!bytes)return 0;pthread_mutex_lock(&o->lock);
 if(!o->allocate_buffer||o->stop_requested||o->was_cancelled||!o->done||o->active||o->orphan||o->callbacks||o->launchers||o->file||
    o->failure.status!=SSX3_NATIVE_FILE_OK||o->failure.native_error||!o->destination){pthread_mutex_unlock(&o->lock);return 0;}
 *out=o->destination;*bytes=o->transferred;o->destination=NULL;pthread_mutex_unlock(&o->lock);return 1;
}
int ssx3_native_async_file_stop(struct ssx3_native_async_file_load *o,int *error)
{
 if(!o||!error)return 0;*error=0;pthread_mutex_lock(&o->lock);
 o->stop_requested=1;int e=cancel_active(o);pthread_mutex_unlock(&o->lock);
 if(e){*error=e;return 0;}return 1;
}
int ssx3_native_async_file_stop_attempt(struct ssx3_native_async_file_load *o,int32_t *game_result,int *error)
{
 if(!o||!game_result||!error){if(error)*error=EINVAL;return 0;}
 *game_result=-1;*error=pthread_mutex_lock(&o->lock);if(*error)return 0;
 /*17611B..176174: a finished but not yet joined source operation still
  * accepts its first stop. Only a join-admitted operation with no child,
  * or an already stopped operation, returns-1. Read completion alone does
  * not establish that branch. Native cleanup retains its real file owner. */
 if(!o->stop_requested&&(o->active||!o->join_admitted)){
  o->stop_requested=1;*game_result=1;
  *error=cancel_active(o);
 }
 int unlock=pthread_mutex_unlock(&o->lock);if(!*error)*error=unlock;
 return *error==0;
}
int ssx3_native_async_file_is_done(struct ssx3_native_async_file_load *o)
{if(!o)return 0;pthread_mutex_lock(&o->lock);int done=o->done&&!o->active&&!o->orphan&&!o->file;pthread_mutex_unlock(&o->lock);return done;}
int ssx3_native_async_file_poll(struct ssx3_native_async_file_load *o,int *ready,struct ssx3_native_file_result *result)
{
 if(!o||!ready||!result)return EINVAL;
 *ready=0;int error=pthread_mutex_lock(&o->lock);if(error)return error;
 *result=o->failure;result->cancelled|=o->was_cancelled;
 if(result->native_error||o->close_failed||result->status==SSX3_NATIVE_FILE_RESOURCE)
  error=result->native_error?result->native_error:EIO;
 else if(result->status==SSX3_NATIVE_FILE_UNSUPPORTED)
  error=result->native_error?result->native_error:ENOTSUP;
 else *ready=o->done&&!o->active&&!o->orphan&&!o->file;
 int unlock=pthread_mutex_unlock(&o->lock);return error?error:unlock;
}
int ssx3_native_async_file_can_publish(struct ssx3_native_async_file_load *o)
{if(!o)return 0;pthread_mutex_lock(&o->lock);int ready=o->done&&!o->active&&!o->orphan&&!o->callbacks&&!o->launchers&&!o->file&&!o->stop_requested&&!o->was_cancelled&&o->failure.status==SSX3_NATIVE_FILE_OK&&!o->failure.native_error;pthread_mutex_unlock(&o->lock);return ready;}
static int join_attempt(struct ssx3_native_async_file_load *o,size_t *transferred,struct ssx3_native_file_result *result,int *completed_out,int *retired_out)
{
 if(completed_out)*completed_out=0;
 if(retired_out)*retired_out=0;
 if(!o||!transferred||!result)return 0;int error=pthread_mutex_lock(&o->lock);
 if(error){*result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=error};return 0;}
 o->close_failed=0;
 if(!o->stop_requested)o->join_admitted=1;
 while(!o->done||o->callbacks||o->launchers||o->file){
  if(o->close_failed){*result=o->failure;result->cancelled|=o->was_cancelled;*transferred=o->transferred;pthread_mutex_unlock(&o->lock);return 0;}
  if(!o->active&&!o->orphan&&!o->launchers&&o->file){o->done=0;launch(o,SSX3_NATIVE_FILE_CLOSE,0);if(!o->active){*result=o->failure;result->cancelled|=o->was_cancelled;*transferred=o->transferred;pthread_mutex_unlock(&o->lock);return 0;}continue;}
  if(o->orphan){struct child *c=o->orphan;pthread_mutex_unlock(&o->lock);int e=0;
   ssx3_native_file_wait(o->channel,&c->request,&e);if(e&&!error)error=e;completed(&c->request,c);pthread_mutex_lock(&o->lock);continue;}
  if(!error&&ssx3_native_file_is_designated_actor(o->channel)){pthread_mutex_unlock(&o->lock);ssx3_native_file_pump_actor(o->channel,&error);pthread_mutex_lock(&o->lock);}
  else {int e=pthread_cond_wait(&o->changed,&o->lock);if(e){*transferred=o->transferred;*result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=e,.cancelled=o->was_cancelled};pthread_mutex_unlock(&o->lock);return 0;}}
 }
 *transferred=o->transferred;*result=o->failure;result->cancelled|=o->was_cancelled;if(error&&!result->native_error){result->status=SSX3_NATIVE_FILE_RESOURCE;result->native_error=error;}
 if(result->native_error&&!o->failure.native_error)o->failure.native_error=result->native_error;
 if(completed_out)*completed_out=!error&&!result->native_error&&!o->stop_requested&&!o->was_cancelled&&
  result->status!=SSX3_NATIVE_FILE_RESOURCE&&result->status!=SSX3_NATIVE_FILE_UNSUPPORTED;
 /*Cleanup completion is the real absence of file/child/callback loans,
  * even if that completed operation failed. Keep its actual error in result;
  * callers must not mistake retirement for readable/successful payload. */
 if(retired_out)*retired_out=o->done&&!o->active&&!o->orphan&&!o->callbacks&&!o->launchers&&!o->file;
 pthread_mutex_unlock(&o->lock);return result->status==SSX3_NATIVE_FILE_OK&&!result->native_error;
}
int ssx3_native_async_file_join(struct ssx3_native_async_file_load *o,size_t *bytes,struct ssx3_native_file_result *result)
{return join_attempt(o,bytes,result,NULL,NULL);}
int ssx3_native_async_file_join_attempt(struct ssx3_native_async_file_load *o,size_t *bytes,struct ssx3_native_file_result *result)
{int completed=0;join_attempt(o,bytes,result,&completed,NULL);return completed;}
int ssx3_native_async_file_retire_attempt(struct ssx3_native_async_file_load *o,size_t *bytes,struct ssx3_native_file_result *result)
{int retired=0;join_attempt(o,bytes,result,NULL,&retired);return retired;}
int ssx3_native_async_file_close(struct ssx3_native_async_file_load **owner,struct ssx3_native_file_result *result)
{
 if(!owner||!*owner||!result)return 0;
 struct ssx3_native_async_file_load *o=*owner;int error=0;
 if(!o->close_stage){
  error=pthread_mutex_lock(&o->lock);
  if(error){*result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=error};return 0;}
  if(!o->done||o->active||o->orphan||o->callbacks||o->launchers||o->file){
   pthread_mutex_unlock(&o->lock);
   *result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=EBUSY,.file=o->file};return 0;
  }
  error=pthread_mutex_unlock(&o->lock);
  if(!error)error=pthread_cond_destroy(&o->changed);
  if(error){*result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=error};return 0;}
  o->close_stage=1;
 }
 /*The caller serializes close. Retain the owner if its native mutex cannot
  * yet be destroyed; a retry must not destroy the condition variable twice. */
 error=pthread_mutex_destroy(&o->lock);
 if(error){*result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=error};return 0;}
 *result=o->failure;result->cancelled|=o->was_cancelled;
 if(o->allocate_buffer)free(o->destination);
 free(o->path);free(o);*owner=NULL;
 return result->status==SSX3_NATIVE_FILE_OK&&!result->native_error;
}
