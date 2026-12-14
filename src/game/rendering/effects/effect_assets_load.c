#include "rendering/effects/effect_assets.h"
#include "rendering/textures/texture_table.h"
#include "rendering/textures/texture_registry.h"
#include "rendering/frames/source.h"
#include <stdlib.h>
#include <pthread.h>
#include <sched.h>
#include <errno.h>
#include <string.h>

/* Read-only original descriptor order; these are native resource names. */
static const char *const effect_names[SSX3_EFFECT_ASSET_COUNT]={
 "part","ftr0","ftr1","ftr2","fog0","spry","impt","nois","sfal","ftr3",
 "ftr4","spla","ftr5","star","tmb1","tmb2","tmb3","tmb4","tmb5","tmb6",
 "tmb7","tmb8","sprk","exlm","ospk","brth","spx0","spx1","spx2","spx3",
 "spx4","spx5","spx6","mnav","ftr7","ftr8","ftr9","blha","bsha","gcha",
 "orha","rdha","whha","beam","halo","lens","spec","rim_","glow","pspc",
 "shad","sun1","sun2","shal","mhal","btrl","wake","yrbn","orbn","rrbn",
 "brbn","prbn","psmr","strm","smal","flsh","ices","icel","gltr","mist",
 "load","env0","env1","env2","env3","env4","env5","env6","env7","env8","env9"};
struct xsh_collection { uint8_t *bytes; size_t size; struct ssx3_owned_texture_collection decoded; };
static void collection_close(struct xsh_collection *c)
{
 ssx3_texture_collection_close(&c->decoded);free(c->bytes);memset(c,0,sizeof *c);
}
static int collection_decode(struct xsh_collection *c,struct ssx3_effect_assets_outcome *result)
{
 enum ssx3_texture_collection_status status=ssx3_texture_collection_decode(&c->decoded,c->bytes,c->size);
 if(status==SSX3_TEXTURE_COLLECTION_OK)return 1;
 if(status==SSX3_TEXTURE_COLLECTION_NOMEM){result->status=SSX3_EFFECT_ASSETS_ALLOCATION;result->file.native_error=ENOMEM;}
 return 0;
}
struct collection_read {
 struct ssx3_native_file_channel *channel;
 struct ssx3_native_file_request *requests, *failed_request;
 pthread_mutex_t lock;
 pthread_cond_t finished;
 size_t submitted, count, transferred;
 int done;
 struct ssx3_native_file_result failure;
};
static void collection_read_complete(struct ssx3_native_file_request *q,void *context)
{
 struct collection_read *read=context;
 ssx3_native_file_retire(read->channel,q);
 pthread_mutex_lock(&read->lock);
 read->transferred+=q->result.transferred;
 if (q->result.status!=SSX3_NATIVE_FILE_OK || q->result.native_error || q->result.transferred!=q->input.read.bytes) {
  read->failure=q->result;if(read->failure.status==SSX3_NATIVE_FILE_OK)read->failure.status=SSX3_NATIVE_FILE_RESOURCE;read->done=1;
 } else if (read->submitted==read->count) read->done=1;
 if (read->done) {pthread_cond_signal(&read->finished);pthread_mutex_unlock(&read->lock);return;}
 struct ssx3_native_file_request *next=&read->requests[read->submitted];
 if (!ssx3_native_file_submit(read->channel,next)) {
  read->failure=next->result;read->done=1;pthread_cond_signal(&read->finished);
  pthread_mutex_unlock(&read->lock);return;
 }
 ++read->submitted;
 pthread_mutex_unlock(&read->lock);
 /* A request can complete between publication and installation; the channel
  * invokes this callback on the installing actor in that case. */
 if (!ssx3_native_file_set_completion(read->channel,next,collection_read_complete,read)) {
  pthread_mutex_lock(&read->lock);read->failure.status=SSX3_NATIVE_FILE_INVALID;
  read->failed_request=next;read->done=1;pthread_cond_signal(&read->finished);pthread_mutex_unlock(&read->lock);
 }
}
static int collection_open(struct ssx3_native_file_channel *channel,unsigned char priority,
                           const char *path,struct xsh_collection *out,
                           struct ssx3_effect_assets_outcome *result)
{
 struct ssx3_native_file_request open={.job=SSX3_NATIVE_FILE_OPEN,.priority=priority,.input.open={path}};
 struct ssx3_native_file_request size={.job=SSX3_NATIVE_FILE_SIZE,.priority=(unsigned char)(priority-1u)};
 struct ssx3_native_file_request close={.job=SSX3_NATIVE_FILE_CLOSE,.priority=(unsigned char)(priority-1u)};
 struct collection_read read={.channel=channel};int success=0,wait_error=0;struct ssx3_native_file *file=NULL;
 result->status=SSX3_EFFECT_ASSETS_FILE;
 if (!ssx3_native_file_submit(channel,&open)) {result->file=open.result;return 0;}
 int waited=ssx3_native_file_wait(channel,&open,&wait_error);
 if(!ssx3_native_file_retire(channel,&open))return 0;
 if(open.result.native_error&&!wait_error){wait_error=open.result.native_error;waited=0;}
 result->file=open.result;file=open.result.file;
 if(open.result.status!=SSX3_NATIVE_FILE_OK)return 0;
 close.input.close.file=file;size.input.size.file=file;
 if(!waited){result->file.status=SSX3_NATIVE_FILE_RESOURCE;result->file.native_error=wait_error;goto done;}
 if (!ssx3_native_file_submit(channel,&size)) {result->file=size.result;goto done;}
 waited=ssx3_native_file_wait(channel,&size,&wait_error);
 if(!ssx3_native_file_retire(channel,&size))goto done;
 if(size.result.native_error&&!wait_error){wait_error=size.result.native_error;waited=0;}
 if(!waited){result->file.status=SSX3_NATIVE_FILE_RESOURCE;result->file.native_error=wait_error;goto done;}
 result->file=size.result;if (size.result.status!=SSX3_NATIVE_FILE_OK) goto done;
 if (!size.result.size || size.result.size>INT32_MAX) {result->status=SSX3_EFFECT_ASSETS_FORMAT;goto done;}
 out->size=(size_t)size.result.size;out->bytes=malloc(out->size);
 if (!out->bytes) {result->status=SSX3_EFFECT_ASSETS_ALLOCATION;result->file.native_error=errno;goto done;}
 read.count=out->size/0x2000+(out->size%0x2000!=0);
 read.requests=calloc(read.count,sizeof *read.requests);
 if (!read.requests) {result->status=SSX3_EFFECT_ASSETS_ALLOCATION;result->file.native_error=errno;goto done;}
 int error=pthread_mutex_init(&read.lock,NULL);
 if (error) {result->status=SSX3_EFFECT_ASSETS_SYNC;result->file.native_error=error;goto free_requests;}
 error=pthread_cond_init(&read.finished,NULL);
 if (error) {pthread_mutex_destroy(&read.lock);result->status=SSX3_EFFECT_ASSETS_SYNC;result->file.native_error=error;goto free_requests;}
 for (size_t i=0;i<read.count;i++) {
  size_t offset=i*0x2000,n=out->size-offset;if (n>0x2000) n=0x2000;
  read.requests[i]=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_READ,.priority=(unsigned char)(priority-1u),
   .input.read={file,(int32_t)offset,out->bytes+offset,n}};
 }
 if (ssx3_native_file_submit(channel,&read.requests[0])) {
  read.submitted=1;
  if (!ssx3_native_file_set_completion(channel,&read.requests[0],collection_read_complete,&read)) {
   read.failure.status=SSX3_NATIVE_FILE_INVALID;read.failed_request=&read.requests[0];read.done=1;
  }
  int pump_error=0;pthread_mutex_lock(&read.lock);
  while (!read.done) {
   if (!pump_error && ssx3_native_file_is_designated_actor(channel)) {
    pthread_mutex_unlock(&read.lock);ssx3_native_file_pump_actor(channel,&pump_error);pthread_mutex_lock(&read.lock);
   } else {int e=pthread_cond_wait(&read.finished,&read.lock);if(e){if(!pump_error)pump_error=e;
    pthread_mutex_unlock(&read.lock);sched_yield();pthread_mutex_lock(&read.lock);}}
  }
  pthread_mutex_unlock(&read.lock);
  if(pump_error){read.failure.status=SSX3_NATIVE_FILE_RESOURCE;read.failure.native_error=pump_error;}
 } else read.failure=read.requests[0].result;
 if (read.failed_request) {ssx3_native_file_wait(channel,read.failed_request,&wait_error);
  ssx3_native_file_retire(channel,read.failed_request);}
 result->transferred=read.transferred;result->file=read.failure;
 success=read.submitted==read.count && read.transferred==out->size && read.failure.status==SSX3_NATIVE_FILE_OK;
 pthread_cond_destroy(&read.finished);pthread_mutex_destroy(&read.lock);
free_requests:
 free(read.requests);
done:
 if (!ssx3_native_file_submit(channel,&close)) {
  result->status=SSX3_EFFECT_ASSETS_FILE;result->file=close.result;result->file.file=file;success=0;
 } else {
  waited=ssx3_native_file_wait(channel,&close,&wait_error);
  int retired=ssx3_native_file_retire(channel,&close);
  if(close.result.native_error&&!wait_error){wait_error=close.result.native_error;waited=0;}
  /* Retirement consumes the input handle even if it subsequently reports
   * a real worker error. Never retain a freed handle based on status alone. */
  int consumed=retired&&!close.input.close.file;
  if(consumed)result->file.file=NULL;
  if(!waited||!retired||close.result.status!=SSX3_NATIVE_FILE_OK){
   result->status=SSX3_EFFECT_ASSETS_FILE;result->file=close.result;
   if(!waited){result->file.status=SSX3_NATIVE_FILE_RESOURCE;result->file.native_error=wait_error;}
   result->file.file=consumed?NULL:file;
   success=0;
  }
 }
 if (!success) collection_close(out);
 return success;
}
/* Native error cleanup owns a real file left by a declined CLOSE. A
 * successful wait is not sufficient: retire performs the actual close. */
struct close_file_scope {struct ssx3_native_file_channel *channel;
 struct ssx3_effect_assets_outcome *owner;};
static int close_file_with_priority(void *context,int priority)
{
 struct close_file_scope *scope=context;
 struct ssx3_native_file_channel *channel=scope->channel;
 struct ssx3_effect_assets_outcome *owner=scope->owner;
 struct ssx3_native_file_request close={.job=SSX3_NATIVE_FILE_CLOSE,
  .priority=(unsigned char)(priority-1u),.input.close={owner->file.file}};
 if(!ssx3_native_file_submit(channel,&close)){owner->file=close.result;
  owner->file.file=close.input.close.file;owner->status=SSX3_EFFECT_ASSETS_FILE;return 0;}
 int error=0,waited=ssx3_native_file_wait(channel,&close,&error);
 int retired=ssx3_native_file_retire(channel,&close);
 struct ssx3_native_file *remaining=close.input.close.file;
 owner->file=close.result;owner->file.file=remaining;
 if(!waited||!retired||remaining||close.result.status!=SSX3_NATIVE_FILE_OK||close.result.native_error){
  owner->status=SSX3_EFFECT_ASSETS_FILE;
  if(error&&!owner->file.native_error)owner->file.native_error=error;
  return 0;
 }
 return 1;
}
int ssx3_native_effect_assets_close_file(struct ssx3_native_file_channel *channel,
 int priority,struct ssx3_effect_assets_outcome *owner)
{
 if(!owner||!channel)return 0;
 if(!owner->file.file)return 1;
 struct close_file_scope scope={channel,owner};
 return ssx3_native_file_priority_scope(channel,priority,close_file_with_priority,&scope);
}
struct collection_scope { struct ssx3_native_file_channel *channel; const char *path;
 struct xsh_collection *collection; struct ssx3_effect_assets_outcome *result; };
static int collection_scope_run(void *context,int priority)
{
 struct collection_scope *scope=context;
 return collection_open(scope->channel,(unsigned char)priority,scope->path,scope->collection,scope->result);
}
static int collection_open_with_scope(struct ssx3_native_file_channel *channel,int priority,
 const char *path,struct xsh_collection *collection,struct ssx3_effect_assets_outcome *result)
{
 struct collection_scope scope={channel,path,collection,result};
 result->status=SSX3_EFFECT_ASSETS_FILE;result->file.status=SSX3_NATIVE_FILE_PRIORITY;
 return ssx3_native_file_priority_scope(channel,priority,collection_scope_run,&scope);
}
static const struct ssx3_named_texture_asset *collection_find(const struct xsh_collection *c,const char *name)
{
 for (size_t i=0;i<c->decoded.collection.count;i++) {
  const struct ssx3_named_texture_asset *entry=&c->decoded.collection.assets[i];
  if (!strcmp(entry->name,name)) return entry;
 }
 return NULL;
}
struct effect_selector_call {struct ssx3_renderer *renderer;unsigned index;};
static void effect_selector_clear(void *context)
{struct effect_selector_call *c=context;c->renderer->effect_assets->selectors[c->index]=-1;}
static void effect_environment_publish(void *context)
{struct ssx3_renderer *r=context;for(unsigned i=0;i<10;i++)r->effect_assets->environment_selectors[i]=r->effect_assets->selectors[71+i];}
static void effect_load_fail(void *context)
{ssx3_renderer_native_fail(context);}
int ssx3_native_effect_assets_load(struct ssx3_renderer *r,struct ssx3_native_file_channel *channel,int priority,int particle_only,
                                   struct ssx3_effect_assets_outcome *result)
{
 struct xsh_collection sources[2]={{0},{0}};unsigned count=particle_only?1u:2u;int ok=0;
 *result=(struct ssx3_effect_assets_outcome){0};
 if (!collection_open_with_scope(channel,priority,"data/textures/particle.xsh",&sources[0],result)) goto done;
 if (count==2 && !collection_open_with_scope(channel,priority,"data/textures/effects.xsh",&sources[1],result)) goto done;
 result->status=SSX3_EFFECT_ASSETS_FORMAT;
 for (unsigned i=0;i<count;i++) if (!collection_decode(&sources[i],result)) goto done;
 for (unsigned i=0;i<SSX3_EFFECT_ASSET_COUNT;i++) {
  const struct ssx3_named_texture_asset *entry=NULL;
  for (unsigned j=0;j<count;j++) if ((entry=collection_find(&sources[j],effect_names[i]))) break;
  int32_t id=-1;
  if (entry && !ssx3_renderer_texture_load_packed_publish(r,-1,SSX3_TEXTURE_SOURCE_OWNED,entry->packed_image,entry->packed_bytes,&id,&r->effect_assets->selectors[i],&result->texture)) {
   result->status=SSX3_EFFECT_ASSETS_TEXTURE;result->asset_index=i;
   goto done;
  }
  if(!entry){struct effect_selector_call call={r,i};int native=0;
   if(!ssx3_renderer_source_call(r,effect_selector_clear,&call,&native)){
    result->file.native_error=native?native:EIO;goto done;}}
 }
 for (unsigned i=0;i<count;i++) collection_close(&sources[i]);
 {int native=0;if(!ssx3_renderer_source_call(r,effect_environment_publish,r,&native)){
   result->file.native_error=native?native:EIO;goto done;}}
 result->status=SSX3_EFFECT_ASSETS_OK;ok=1;
done:
 for (unsigned i=0;i<count;i++) collection_close(&sources[i]);
 if(!ok){int native=0;if(!ssx3_renderer_source_call(r,effect_load_fail,r,&native)&&!result->file.native_error)
   result->file.native_error=native?native:EIO;}
 return ok;
}
int ssx3_native_effect_assets_unload(struct ssx3_renderer *r)
{
 for (unsigned i=0;i<SSX3_EFFECT_ASSET_COUNT;i++) {
  int32_t id=r->effect_assets->selectors[i];
  if (id!=-1) {
   if (id<0 || !ssx3_renderer_texture_remove(r,(unsigned)id)) {ssx3_renderer_native_fail(r);return 0;}
   r->effect_assets->selectors[i]=-1;
  }
 }
 return 1;
}
void ssx3_native_effect_asset_set(struct ssx3_effect_assets *assets,unsigned index,int32_t value)
{ assets->selectors[index]=value; }

void ssx3_native_environment_asset_set(struct ssx3_effect_assets *assets,unsigned index,int32_t value)
{ assets->environment_selectors[index]=value; }
