#define _POSIX_C_SOURCE 200809L
#include "services/io/file_channel.h"
#include "services/process/process_callbacks.h"
#include "services/process/timer_service.h"
#include "services/numeric/renderer_numeric.h"
#include <pthread.h>
#include <sched.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static _Thread_local struct ssx3_native_file_request *current_callback;
struct ssx3_native_file {
 ssx3_image_fs_entry entry;
 uint64_t base, size, position;
 unsigned request_refs;
 int closed;
 struct ssx3_native_file_provider *provider;
 struct ssx3_native_file_worker *worker;
};
struct bigf_member { const char *name; uint32_t offset,size,head,next; };
struct ssx3_native_file_provider {
 struct ssx3_native_file_provider *next;
 struct ssx3_native_file_worker *worker;
 char *prefix;
 ssx3_image_fs_entry entry;
 uint64_t base, size;
 struct ssx3_native_file *backing;
 void *directory;
 struct bigf_member *members;
 size_t count;
 unsigned children;
 int registered;
};
struct ssx3_native_file_worker {
 struct ssx3_native_file_worker *next;struct ssx3_native_file_channel *channel;
 ssx3_image_fs *fs;ssx3_image_fs_view *mount;pthread_t thread;pthread_mutex_t scope_lock;
 struct ssx3_native_file_request *pending,*active,*callback_request,*dependency;
 uint32_t sequence;int limit,callback_retired,started,created,joined,error,start_failed,stopping;
 unsigned handles,outstanding,callbacks,scopes,waiters;
};
struct ssx3_native_file_channel {
 struct ssx3_process_callbacks *callbacks;pthread_mutex_t lock;pthread_cond_t changed;
 struct ssx3_native_file_worker *workers,*default_worker;
 struct ssx3_native_file_provider *providers, **provider_tail;
 uint64_t completion_generation;int completion_set,stopping;
 unsigned handles,active_callbacks,outstanding;
 ssx3_native_file_failure_notification failure_notification;
 void *failure_context;unsigned failure_retries,failure_active;
};
int ssx3_native_file_set_failure_notification(struct ssx3_native_file_channel *c,
 ssx3_native_file_failure_notification callback,void *context,unsigned retries,
 ssx3_native_file_failure_notification *previous,void **previous_context,unsigned *previous_retries,int *installed)
{
 if(!c||!previous||!previous_context||!previous_retries||!installed)return EINVAL;*installed=0;
 int error=pthread_mutex_lock(&c->lock);if(error)return error;
 if(c->failure_active||c->stopping){pthread_mutex_unlock(&c->lock);return EBUSY;}
 *previous=c->failure_notification;*previous_context=c->failure_context;*previous_retries=c->failure_retries;
 c->failure_notification=callback;c->failure_context=context;c->failure_retries=retries;
 *installed=1;
 return pthread_mutex_unlock(&c->lock);
}
int ssx3_native_file_restore_failure_notification(struct ssx3_native_file_channel *c,
 ssx3_native_file_failure_notification expected,void *expected_context,
 ssx3_native_file_failure_notification previous,void *previous_context,unsigned retries,int *restored)
{
 if(!c||!restored)return EINVAL;*restored=0;
 int error=pthread_mutex_lock(&c->lock);if(error)return error;
 if(c->failure_active){pthread_mutex_unlock(&c->lock);return EBUSY;}
 if(c->failure_notification!=expected||c->failure_context!=expected_context){pthread_mutex_unlock(&c->lock);return EINVAL;}
 c->failure_notification=previous;c->failure_context=previous_context;c->failure_retries=retries;*restored=1;
 return pthread_mutex_unlock(&c->lock);
}
static int notify_failure(struct ssx3_native_file_channel *c)
{
 int error=pthread_mutex_lock(&c->lock);if(error)return error;ssx3_native_file_failure_notification callback=c->failure_notification;
 void *context=c->failure_context;if(callback){++c->failure_active;++c->active_callbacks;}
 error=pthread_mutex_unlock(&c->lock);if(error)return error;
 if(callback){callback(context);error=pthread_mutex_lock(&c->lock);if(error)return error;--c->failure_active;--c->active_callbacks;pthread_cond_broadcast(&c->changed);return pthread_mutex_unlock(&c->lock);}
 return 0;
}
/* A failed wait cannot release real request ownership. */
static int channel_wait(struct ssx3_native_file_channel *c,struct ssx3_native_file_worker *w)
{
 int e=pthread_cond_wait(&c->changed,&c->lock);
 if(e){if(!w->error)w->error=e;pthread_mutex_unlock(&c->lock);sched_yield();pthread_mutex_lock(&c->lock);}
 return e;
}
static uint32_t be32(const unsigned char *p)
{ return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3]; }
static int ascii_lower(int c) { return c>='A'&&c<='Z'?c+('a'-'A'):c; }
static uint32_t member_hash(const char *name)
{
 uint32_t hash=2166136261u;
 while(*name)hash=(hash^(uint32_t)ascii_lower((unsigned char)*name++))*16777619u;
 return hash;
}
static int name_equal(const char *a,const char *b)
{
 while (*a && *b && ascii_lower((unsigned char)*a)==ascii_lower((unsigned char)*b)) {++a;++b;}
 return !*a && !*b;
}
static char *copy_string(const char *s,size_t n)
{ char *p=malloc(n+1);if (p) {memcpy(p,s,n);p[n]=0;}return p; }
static void provider_free(struct ssx3_native_file_provider *p)
{
 if (!p) return;
 free(p->members);free(p->prefix);free(p->directory);free(p->backing);free(p);
}
/* 177010 recognizes the optional eight-byte version footer before walking
 * the directory. BIGF still uses two four-byte big-endian fields; the footer
 * does not select the widths used by the other archive signatures. */
static int bigf_record_end(const unsigned char *data,size_t bytes,size_t *end)
{
 if(!data||bytes<16||!end)return 0;
 size_t limit=be32(data+12);if(limit<16||limit>bytes)return 0;
 const unsigned char *footer=data+limit-8;
 if(((footer[0]>='A'&&footer[0]<='Z')||(footer[0]>='a'&&footer[0]<='z'))&&
    footer[1]>='0'&&footer[1]<='9'&&footer[2]>='0'&&footer[2]<='9'&&footer[3]>='0'&&footer[3]<='9'){
  if(limit<24)return 0;limit-=8;
 }
 *end=limit;return 1;
}
/* Publish only after the actual directory walk and each member's extent have
 * been admitted. The source lookup walks to the end, not the header count. */
static struct ssx3_native_file_provider *add_bigf(struct ssx3_native_file_channel *c,
 const char *prefix,const struct ssx3_native_file *backing,void *directory,size_t bytes,
 struct ssx3_native_file_result *result)
{
 const unsigned char *data=directory;struct ssx3_native_file_provider *p=NULL;
 if (!c || !prefix || !backing || !data || bytes<16 || memcmp(data,"BIGF",4)) return 0;
 size_t end=0,count=0,pos=16;
 if(!bigf_record_end(data,bytes,&end))return 0;
 while(pos<end){
  if(end-pos<9)return 0;
  uint32_t off=be32(data+pos),len=be32(data+pos+4);pos+=8;
  const unsigned char *nul=memchr(data+pos,0,end-pos);if(!nul)return 0;
  if((uint64_t)off+len>backing->size)return 0;
  pos=(size_t)(nul-data)+1;++count;
 }
 p=calloc(1,sizeof *p);if (!p) {result->status=SSX3_NATIVE_FILE_RESOURCE;result->native_error=errno;return NULL;}
 p->prefix=copy_string(prefix,strlen(prefix));
 if (!p->prefix) {result->status=SSX3_NATIVE_FILE_RESOURCE;result->native_error=errno;goto fail;}
 p->members=calloc(count?count:1,sizeof *p->members);
 if (!p->members) {result->status=SSX3_NATIVE_FILE_RESOURCE;result->native_error=errno;goto fail;}
 p->entry=backing->entry;p->base=backing->base;p->size=backing->size;p->count=count;
 pos=16;
 for (size_t i=0;i<count;i++) {
  if (end-pos<9) goto fail;
  uint32_t off=be32(data+pos),len=be32(data+pos+4);pos+=8;
  const unsigned char *nul=memchr(data+pos,0,end-pos);if (!nul) goto fail;
  size_t n=(size_t)(nul-(data+pos));
  if ((uint64_t)off+len>backing->size) goto fail;
  p->members[i].name=(const char *)data+pos;
  p->members[i].offset=off;p->members[i].size=len;pos+=n+1;
 }
 for(size_t i=count;i-->0;){
  struct bigf_member *m=&p->members[i],*bucket=&p->members[member_hash(m->name)%count];
  m->next=bucket->head;bucket->head=(uint32_t)i+1;
 }
 p->directory=directory;p->backing=(struct ssx3_native_file *)backing;
 return p;
fail:
 /* Directory ownership transfers only on success. */
 provider_free(p);return NULL;
}
static struct ssx3_native_file *file_new(ssx3_image_fs_entry entry,uint64_t base,uint64_t size)
{
 struct ssx3_native_file *f=malloc(sizeof *f);
 if (f) *f=(struct ssx3_native_file){.entry=entry,.base=base,.size=size};
 return f;
}
static void do_open(struct ssx3_native_file_channel *c,struct ssx3_native_file_request *q,int actual_open)
{
 const char *path=q->input.open.path,*bar=strchr(path,'|'),*member=bar?bar+1:path;
 ssx3_image_fs_entry entry;
 if (!bar) {
  /* 17A3E3 normalizes direct filesystem paths to Xbox backslashes.
   * Translate at the image filesystem boundary; archive names and provider
   * prefixes retain their original lookup semantics. */
  size_t length=strlen(path);char *native_path=NULL;
  const char *lookup=path;
  if(strchr(path,'\\')){
   native_path=copy_string(path,length);
   if(!native_path){q->result.status=SSX3_NATIVE_FILE_RESOURCE;q->result.native_error=ENOMEM;return;}
   for(size_t i=0;i<length;i++)if(native_path[i]=='\\')native_path[i]='/';
   lookup=native_path;
  }
  q->result.source=ssx3_image_fs_lookup(q->worker->fs,(const unsigned char *)lookup,length,&entry);
  free(native_path);
  if (!q->result.source.code && !entry.directory) {
   q->result.file=file_new(entry,0,entry.size);
   q->result.status=q->result.file?SSX3_NATIVE_FILE_OK:SSX3_NATIVE_FILE_RESOURCE;
   if (!q->result.file) q->result.native_error=errno;else q->result.file->worker=q->worker;
   return;
  }
 }
 /* Registration and destruction are serialized by channel lock; lookup is
  * also locked so providers can be registered by the owning actor. */
 uint32_t hash=member_hash(member);
 pthread_mutex_lock(&c->lock);
 for (struct ssx3_native_file_provider *p=c->providers;p;p=p->next) {
  if(p->worker!=q->worker)continue;
  /* 178B20/178980: an empty archive selector searches registered
   * providers in order; a nonempty selector names exactly one prefix. */
  if (bar && bar!=path && (strlen(p->prefix)!=(size_t)(bar-path) || memcmp(p->prefix,path,(size_t)(bar-path)))) continue;
  /* With no delimiter, 178B20 leaves the selector empty after the
   * direct-file attempt. 178980 therefore searches every provider. */
  if(!p->count)continue;
  for(uint32_t link=p->members[hash%p->count].head;link;link=p->members[link-1].next){
   size_t i=link-1;
   if(!name_equal(p->members[i].name,member))continue;
   /* A zero member offset has source-specific close semantics. */
   if (!p->members[i].offset) {q->result.status=SSX3_NATIVE_FILE_UNSUPPORTED;pthread_mutex_unlock(&c->lock);return;}
   q->result.file=file_new(p->entry,p->base+p->members[i].offset,p->members[i].size);
   q->result.status=q->result.file?SSX3_NATIVE_FILE_OK:SSX3_NATIVE_FILE_RESOURCE;
   if (q->result.file) {q->result.file->provider=p;q->result.file->worker=q->worker;++p->children;}
   else q->result.native_error=errno;
   pthread_mutex_unlock(&c->lock);return;
  }
 }
 pthread_mutex_unlock(&c->lock);
 /* The image mount owns its real backing; logical direct-file admission
  * fails at the index lookup rather than issuing repeated host opens. The
  * direct-open failure hook runs after provider search has declined. */
 if(actual_open&&!bar){int error=notify_failure(c);if(error&&!q->result.native_error)q->result.native_error=error;}
 q->result.status=q->result.source.code && q->result.source.code!=SSX3_IMAGE_FS_NOT_FOUND
  ?SSX3_NATIVE_FILE_IO:SSX3_NATIVE_FILE_NOT_FOUND;
}
int ssx3_native_file_path_info(struct ssx3_native_file_channel *c,struct ssx3_native_file_worker *w,const char *path,uint32_t *size,struct ssx3_native_file_result *result)
{
 if(!c||!path||!size||!result)return 0;*result=(struct ssx3_native_file_result){0};
 pthread_mutex_lock(&c->lock);if(!w)w=c->default_worker;
 if(c->stopping||!w||w->channel!=c||w->stopping){pthread_mutex_unlock(&c->lock);result->status=SSX3_NATIVE_FILE_STOPPED;return 0;}
 ++w->scopes;pthread_mutex_unlock(&c->lock);
 struct ssx3_native_file_request entry={.job=SSX3_NATIVE_FILE_OPEN,.input.open={path},.worker=w};do_open(c,&entry,0);
 struct ssx3_native_file *f=entry.result.file;int found=f!=NULL;entry.result.file=NULL;
 if(f){*size=(uint32_t)f->size;pthread_mutex_lock(&c->lock);if(f->provider)--f->provider->children;pthread_mutex_unlock(&c->lock);free(f);}
 else *size=0;
 pthread_mutex_lock(&c->lock);--w->scopes;pthread_mutex_unlock(&c->lock);*result=entry.result;return found;
}
static void do_mount(struct ssx3_native_file_channel *c,struct ssx3_native_file_request *q)
{
 struct ssx3_native_file_request open={.job=SSX3_NATIVE_FILE_OPEN,.input.open={q->input.mount.path},.worker=q->worker};
 do_open(c,&open,1);
 if (open.result.status!=SSX3_NATIVE_FILE_OK) {q->result=open.result;return;}
 struct ssx3_native_file *f=open.result.file;
 unsigned char header[16];size_t got=0;
 if (f->size<sizeof header) {q->result.status=SSX3_NATIVE_FILE_INVALID;goto done;}
 q->result.source=ssx3_image_fs_read_at(q->worker->fs,&f->entry,f->base,header,sizeof header,&got);
 if (q->result.source.code || got!=sizeof header) {q->result.status=SSX3_NATIVE_FILE_IO;goto done;}
 if (memcmp(header,"BIGF",4)) {q->result.status=SSX3_NATIVE_FILE_UNSUPPORTED;goto done;}
 uint32_t bytes=be32(header+12);
 if (bytes<sizeof header || bytes>f->size) {q->result.status=SSX3_NATIVE_FILE_INVALID;goto done;}
 unsigned char *directory=malloc(bytes);
 if (!directory) {q->result.status=SSX3_NATIVE_FILE_RESOURCE;q->result.native_error=errno;goto done;}
 memcpy(directory,header,sizeof header);got=0;
 q->result.source=ssx3_image_fs_read_at(q->worker->fs,&f->entry,f->base+sizeof header,
  directory+sizeof header,bytes-sizeof header,&got);
 if (q->result.source.code || got!=bytes-sizeof header) {free(directory);q->result.status=SSX3_NATIVE_FILE_IO;goto done;}
 q->result.provider=add_bigf(c,q->input.mount.prefix,f,directory,bytes,&q->result);
 if (!q->result.provider) {free(directory);if (q->result.status==SSX3_NATIVE_FILE_OK) q->result.status=SSX3_NATIVE_FILE_INVALID;}
 else {q->result.provider->worker=q->worker;f=NULL;}
done:
 /* An archive member opened by do_open holds its parent provider until
  * ownership transfers to the new provider or this mount fails. */
 if(f&&f->provider){pthread_mutex_lock(&c->lock);--f->provider->children;pthread_mutex_unlock(&c->lock);}
 free(f);
}
static void do_unmount(struct ssx3_native_file_channel *c,struct ssx3_native_file_request *q)
{
 pthread_mutex_lock(&c->lock);
 struct ssx3_native_file_provider **at=&c->providers;
 while (*at && *at!=q->input.unmount.provider) at=&(*at)->next;
 if (!*at || (*at)->worker!=q->worker) {q->result.status=SSX3_NATIVE_FILE_INVALID;pthread_mutex_unlock(&c->lock);return;}
 struct ssx3_native_file_provider *p=*at;
 if (p->children) {q->result.status=SSX3_NATIVE_FILE_UNSUPPORTED;pthread_mutex_unlock(&c->lock);return;}
 *at=p->next;
 if (!*at) c->provider_tail=at;
 p->registered=0;pthread_mutex_unlock(&c->lock);
}
static void execute(struct ssx3_native_file_channel *c,struct ssx3_native_file_request *q)
{
 q->result=(struct ssx3_native_file_result){0};
 pthread_mutex_lock(&c->lock);unsigned cancelled=q->cancel_requested;pthread_mutex_unlock(&c->lock);
 if(cancelled){q->result.status=SSX3_NATIVE_FILE_CANCELLED;q->result.cancelled=1;return;}
 switch(q->job) {
 case SSX3_NATIVE_FILE_OPEN: do_open(c,q,1);break;
 case SSX3_NATIVE_FILE_SIZE: {
  struct ssx3_native_file *f=q->input.size.file;
  pthread_mutex_lock(&c->lock);int closed=f->closed;pthread_mutex_unlock(&c->lock);
  if (closed) q->result.status=SSX3_NATIVE_FILE_INVALID;else q->result.size=f->size;
  break;
 }
 case SSX3_NATIVE_FILE_READ: {
  struct ssx3_native_file *f=q->input.read.file;
  pthread_mutex_lock(&c->lock);int closed=f->closed;pthread_mutex_unlock(&c->lock);
  if (closed) {q->result.status=SSX3_NATIVE_FILE_INVALID;break;}
  size_t bytes=q->input.read.bytes;
  f->position=q->input.read.offset<0?0:(uint32_t)q->input.read.offset;
  if (f->position>f->size) f->position=f->size;
  if ((uint64_t)bytes>f->size-f->position) bytes=(size_t)(f->size-f->position);
  pthread_mutex_lock(&c->lock);unsigned retries=c->failure_retries;pthread_mutex_unlock(&c->lock);
  do {
   q->result.transferred=0;
   q->result.source=ssx3_image_fs_read_at(q->worker->fs,&f->entry,f->base+f->position,
     q->input.read.buffer,bytes,&q->result.transferred);
   if(!q->result.source.code)break;
  } while(retries--);
  f->position+=q->result.transferred;
  if (q->result.source.code) {q->result.status=SSX3_NATIVE_FILE_IO;int error=notify_failure(c);if(error&&!q->result.native_error)q->result.native_error=error;}
  break;
 }
 case SSX3_NATIVE_FILE_CLOSE: break; /* Source closes on request retirement. */
 case SSX3_NATIVE_FILE_MOUNT_BIGF: do_mount(c,q);break;
 case SSX3_NATIVE_FILE_UNMOUNT: do_unmount(c,q);break;
 default: q->result.status=SSX3_NATIVE_FILE_UNSUPPORTED;break;
 }
}
static void *worker(void *arg)
{
 struct ssx3_native_file_worker *w=arg;struct ssx3_native_file_channel *c=w->channel;
 int initialized=ssx3_native_numeric_thread_init();pthread_mutex_lock(&c->lock);
 w->started=1;if(!initialized){w->error=EINVAL;w->start_failed=EINVAL;}pthread_cond_broadcast(&c->changed);
 if(!initialized){pthread_mutex_unlock(&c->lock);return NULL;}
 for (;;) {
  struct ssx3_native_file_request **link;
  for(;;){
   link=&w->pending;
   if(*link&&(*link)->priority<=w->limit)break;
   /* Only this actual blocking dependency may pass a scope, and only once
    * all requests normally eligible under that scope have run. */
   while(*link&&*link!=w->dependency)link=&(*link)->next;
   if(*link)break;
   if(w->stopping&&!w->pending)break;
   channel_wait(c,w);
  }
  if(w->stopping&&!w->pending)break;
  struct ssx3_native_file_request *q=*link;*link=q->next;w->active=q;q->state=2;
  pthread_mutex_unlock(&c->lock);execute(c,q);pthread_mutex_lock(&c->lock);
  if(q->job==SSX3_NATIVE_FILE_OPEN&&q->result.file){++c->handles;++w->handles;}
  q->result.cancelled=q->cancel_requested;
  w->active=NULL;ssx3_native_file_completion completion=q->completion;void *context=q->context;
  if(!completion){q->state=4;c->completion_set=1;++c->completion_generation;pthread_cond_broadcast(&c->changed);continue;}
  q->state=3;++c->active_callbacks;++w->callbacks;w->callback_request=q;w->callback_retired=0;
  pthread_mutex_unlock(&c->lock);struct ssx3_native_file_request *previous=current_callback;current_callback=q;
  completion(q,context);current_callback=previous;pthread_mutex_lock(&c->lock);
  if(!w->callback_retired)q->state=4;w->callback_request=NULL;--w->callbacks;--c->active_callbacks;
  c->completion_set=1;++c->completion_generation;pthread_cond_broadcast(&c->changed);
 }
 pthread_mutex_unlock(&c->lock);return NULL;
}
int ssx3_native_file_worker_open(struct ssx3_native_file_channel *c,struct ssx3_native_file_worker **out,ssx3_image_fs *fs,struct ssx3_native_file_result *result)
{
 if(!c||!out||*out||!fs||!result)return 0;*result=(struct ssx3_native_file_result){0};
 struct ssx3_native_file_worker *w=calloc(1,sizeof *w);if(!w){result->status=SSX3_NATIVE_FILE_RESOURCE;result->native_error=ENOMEM;return 0;}
 w->channel=c;w->fs=fs;w->limit=255;w->sequence=1;
 pthread_mutexattr_t attr;int e=pthread_mutexattr_init(&attr);if(e)goto fail;
 e=pthread_mutexattr_settype(&attr,PTHREAD_MUTEX_RECURSIVE);if(!e)e=pthread_mutex_init(&w->scope_lock,&attr);pthread_mutexattr_destroy(&attr);if(e)goto fail;
 result->source=ssx3_image_fs_acquire_mount(fs,&w->mount);if(result->source.code){result->status=SSX3_NATIVE_FILE_IO;pthread_mutex_destroy(&w->scope_lock);free(w);return 0;}
 pthread_mutex_lock(&c->lock);if(c->stopping){pthread_mutex_unlock(&c->lock);result->status=SSX3_NATIVE_FILE_STOPPED;goto release;}
 w->next=c->workers;c->workers=w;*out=w;pthread_mutex_unlock(&c->lock);
 return 1;
release:
 result->source=ssx3_image_fs_release_view(fs,&w->mount);if(result->source.code){pthread_mutex_lock(&c->lock);w->next=c->workers;c->workers=w;*out=w;pthread_mutex_unlock(&c->lock);return 0;}
 pthread_mutex_destroy(&w->scope_lock);free(w);return 0;
fail:free(w);result->status=SSX3_NATIVE_FILE_RESOURCE;result->native_error=e;return 0;
}
int ssx3_native_file_channel_open(struct ssx3_native_file_channel **out,ssx3_image_fs *fs,struct ssx3_process_callbacks *callbacks,struct ssx3_native_file_result *result)
{
 if(!out||*out||!fs||!callbacks||!result)return 0;*result=(struct ssx3_native_file_result){0};
 struct ssx3_native_file_channel *c=calloc(1,sizeof *c);if(!c){result->status=SSX3_NATIVE_FILE_RESOURCE;result->native_error=ENOMEM;return 0;}
 c->callbacks=callbacks;c->provider_tail=&c->providers;pthread_mutexattr_t attr;int e=pthread_mutexattr_init(&attr);if(e)goto fail;
 e=pthread_mutexattr_settype(&attr,PTHREAD_MUTEX_RECURSIVE);if(!e)e=pthread_mutex_init(&c->lock,&attr);pthread_mutexattr_destroy(&attr);if(e)goto fail;
 e=pthread_cond_init(&c->changed,NULL);if(e){pthread_mutex_destroy(&c->lock);goto fail;}
 *out=c;return ssx3_native_file_worker_open(c,&c->default_worker,fs,result);
fail:free(c);result->status=SSX3_NATIVE_FILE_RESOURCE;result->native_error=e;return 0;
}
/* 179920 creates the actual device worker lazily at the first queued
 * request or priority scope. The channel lock serializes concurrent starts. */
static int worker_ensure_started(struct ssx3_native_file_worker *w)
{
 struct ssx3_native_file_channel *c=w->channel;
 if(w->stopping||w->start_failed)return 0;
 if(!w->created){int e=pthread_create(&w->thread,NULL,worker,w);if(e){w->error=e;w->start_failed=e;return 0;}w->created=1;}
 while(!w->started)channel_wait(c,w);
 return !w->start_failed;
}
int ssx3_native_file_submit(struct ssx3_native_file_channel *c,struct ssx3_native_file_request *q)
{
 if (!c || !q) return 0;
 if (q->state) return 0; /* already published; its result belongs to the worker */
 if ((q->job==SSX3_NATIVE_FILE_OPEN && !q->input.open.path) ||
  (q->job==SSX3_NATIVE_FILE_SIZE && !q->input.size.file) ||
  (q->job==SSX3_NATIVE_FILE_READ && (!q->input.read.file || (!q->input.read.buffer && q->input.read.bytes))) ||
  (q->job==SSX3_NATIVE_FILE_CLOSE && !q->input.close.file) ||
  (q->job==SSX3_NATIVE_FILE_MOUNT_BIGF && (!q->input.mount.path || !q->input.mount.prefix)) ||
  (q->job==SSX3_NATIVE_FILE_UNMOUNT && !q->input.unmount.provider)) {
  q->result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_INVALID};return 0;
 }
 int error=pthread_mutex_lock(&c->lock);
 if (error) {q->result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=error};return 0;}
 struct ssx3_native_file *f=NULL;
 if (q->job==SSX3_NATIVE_FILE_SIZE) f=q->input.size.file;
 else if (q->job==SSX3_NATIVE_FILE_READ) f=q->input.read.file;
 else if (q->job==SSX3_NATIVE_FILE_CLOSE) f=q->input.close.file;
 struct ssx3_native_file_worker *w=q->worker?q->worker:(f?f->worker:(q->job==SSX3_NATIVE_FILE_UNMOUNT?q->input.unmount.provider->worker:c->default_worker));
 if(c->stopping||!w||w->channel!=c||w->stopping){q->result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_STOPPED};pthread_mutex_unlock(&c->lock);return 0;}
 if(!worker_ensure_started(w)){q->result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=w->error};pthread_mutex_unlock(&c->lock);return 0;}
 if (f && (f->closed||f->worker!=w)) {q->result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_INVALID};pthread_mutex_unlock(&c->lock);return 0;}
 if(q->job==SSX3_NATIVE_FILE_UNMOUNT&&q->input.unmount.provider->worker!=w){q->result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_INVALID};pthread_mutex_unlock(&c->lock);return 0;}
 q->worker=w;q->retained_file=f;q->cancel_requested=0;if (f) ++f->request_refs;
 q->completion=NULL;q->context=NULL;
 q->key=((uint32_t)q->priority<<24)|w->sequence;
 w->sequence=(w->sequence+1u)&0xffffffu;if (!w->sequence) w->sequence=1;
 struct ssx3_native_file_request **at=&w->pending;
 while (*at && (*at)->key<q->key) at=&(*at)->next;
 q->next=*at;*at=q;q->state=1;++c->outstanding;++w->outstanding;pthread_cond_broadcast(&c->changed);
 pthread_mutex_unlock(&c->lock);return 1;
}
int ssx3_native_file_reprioritize(struct ssx3_native_file_channel *c,struct ssx3_native_file_request *q,unsigned char priority,int *changed)
{
 if(!c||!q||!changed)return EINVAL;*changed=0;
 int error=pthread_mutex_lock(&c->lock);if(error)return error;
 if(q->state==1){
  struct ssx3_native_file_worker *w=q->worker;
  if(!w||w->channel!=c){pthread_mutex_unlock(&c->lock);return EINVAL;}
  struct ssx3_native_file_request **at=&w->pending;
  while(*at&&*at!=q)at=&(*at)->next;
  if(!*at){pthread_mutex_unlock(&c->lock);return EINVAL;}
  *at=q->next;q->priority=priority;
  q->key=(q->key&UINT32_C(0x00ffffff))|((uint32_t)priority<<24);
  at=&w->pending;while(*at&&(*at)->key<q->key)at=&(*at)->next;
  q->next=*at;*at=q;*changed=1;pthread_cond_broadcast(&c->changed);
 }
 return pthread_mutex_unlock(&c->lock);
}
int ssx3_native_file_dependency_begin(struct ssx3_native_file_channel *c,
 struct ssx3_native_file_request *q,struct ssx3_native_file_dependency *d)
{
 if(!c||!q||!d||d->worker||d->request)return EINVAL;
 int error=pthread_mutex_lock(&c->lock);if(error)return error;
 if(q->state==1){struct ssx3_native_file_worker *w=q->worker;
  if(!w||w->channel!=c)error=EINVAL;
  else {
   if(w->dependency)error=EBUSY;
   else {w->dependency=q;d->worker=w;d->request=q;pthread_cond_broadcast(&c->changed);}
  }
 }
 int unlock=pthread_mutex_unlock(&c->lock);return error?error:unlock;
}
int ssx3_native_file_dependency_end(struct ssx3_native_file_channel *c,struct ssx3_native_file_dependency *d)
{
 if(!c||!d)return EINVAL;if(!d->worker&&!d->request)return 0;
 int error=pthread_mutex_lock(&c->lock);if(error)return error;
 if(!d->worker||!d->request||d->worker->channel!=c||d->worker->dependency!=d->request)error=EINVAL;
 else {d->worker->dependency=NULL;d->worker=NULL;d->request=NULL;pthread_cond_broadcast(&c->changed);}
 int unlock=pthread_mutex_unlock(&c->lock);return error?error:unlock;
}
int ssx3_native_file_cancel(struct ssx3_native_file_channel *c,
 struct ssx3_native_file_request *q,enum ssx3_native_file_cancel_outcome *outcome)
{
 if(!c||!q||!outcome)return EINVAL;
 *outcome=SSX3_NATIVE_FILE_CANCEL_UNCHANGED;
 int error=pthread_mutex_lock(&c->lock);if(error)return error;
 if(q->state!=1&&q->state!=2){pthread_mutex_unlock(&c->lock);return 0;}
 struct ssx3_native_file_worker *w=q->worker;
 if(!w||w->channel!=c){pthread_mutex_unlock(&c->lock);return EINVAL;}
 switch(q->job){
 case SSX3_NATIVE_FILE_OPEN:case SSX3_NATIVE_FILE_SIZE:
 case SSX3_NATIVE_FILE_READ:case SSX3_NATIVE_FILE_MOUNT_BIGF:break;
 default:pthread_mutex_unlock(&c->lock);return 0;
 }
 if(q->state==2){
  q->cancel_requested=1;*outcome=SSX3_NATIVE_FILE_CANCEL_ACTIVE;
  return pthread_mutex_unlock(&c->lock);
 }
 struct ssx3_native_file_request **link=&w->pending;
 while(*link&&*link!=q)link=&(*link)->next;
 if(!*link){pthread_mutex_unlock(&c->lock);return EINVAL;}
 *link=q->next;q->next=NULL;q->cancel_requested=1;
 q->result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_CANCELLED,.cancelled=1};
 q->state=4;*outcome=SSX3_NATIVE_FILE_CANCEL_PENDING;
 ssx3_native_file_completion completion=q->completion;void *context=q->context;
 if(completion){
  ++w->callbacks;++c->active_callbacks;
  struct ssx3_native_file_request *previous=current_callback;current_callback=q;
  completion(q,context);current_callback=previous;
  /* The callback may have consumed q. Only the actual worker/channel
   * ownership counters remain accessible until this invocation returns. */
  --w->callbacks;--c->active_callbacks;
 }
 return pthread_mutex_unlock(&c->lock);
}
int ssx3_native_file_set_completion(struct ssx3_native_file_channel *c,
 struct ssx3_native_file_request *q,ssx3_native_file_completion completion,void *context)
{
 if (!c || !q || !completion) return 0;
 pthread_mutex_lock(&c->lock);
 if (!q->state || q->completion) {pthread_mutex_unlock(&c->lock);return 0;}
 q->completion=completion;q->context=context;
 if (q->state==4) {
  /* The source invokes a late callback on this actor under the recursive lock. */
  struct ssx3_native_file_worker *w=q->worker;
  ++w->callbacks;++c->active_callbacks;
  struct ssx3_native_file_request *previous=current_callback;current_callback=q;
  completion(q,context);current_callback=previous;
  /* The callback may have retired and freed its request. Its actual worker
   * and channel remain owned until this invocation itself has returned. */
  --w->callbacks;--c->active_callbacks;
 }
 pthread_mutex_unlock(&c->lock);return 1;
}
int ssx3_native_file_is_designated_actor(struct ssx3_native_file_channel *c)
{return c&&ssx3_process_callbacks_is_actor(c->callbacks);}
int ssx3_native_file_pump_actor_continue(struct ssx3_native_file_channel *c,int *error,struct ssx3_native_file_pump_outcome *out)
{
 if(!error||!out)return 0;*error=0;*out=(struct ssx3_native_file_pump_outcome){0};if(!c||!ssx3_native_file_is_designated_actor(c)){*error=EINVAL;return 0;}
 if(!ssx3_native_actor_service_current(error)){out->cleanup_error=*error?*error:EIO;return 0;}
 int e=atomic_load(&c->callbacks->error);if(!e)e=ssx3_native_timer_service_status(c->callbacks->timers);
 if(e){*error=out->operation_error=e;return 0;}ssx3_process_callbacks_dispatch(c->callbacks,0);
 if(!ssx3_native_actor_delay_one_ms(c->callbacks->actor,error)){out->cleanup_error=*error?*error:EIO;return 0;}
 return 1;
}
int ssx3_native_file_pump_actor(struct ssx3_native_file_channel *c,int *error)
{struct ssx3_native_file_pump_outcome out={0};return ssx3_native_file_pump_actor_continue(c,error,&out);}
int ssx3_native_file_wait_continue(struct ssx3_native_file_channel *c,struct ssx3_native_file_request *q,struct ssx3_native_file_wait_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_file_wait_outcome){0};if(!c||!q)return EINVAL;
 pthread_mutex_lock(&c->lock);
 if(!q->state){out->retired=1;pthread_mutex_unlock(&c->lock);return EINVAL;}
 struct ssx3_native_file_worker *w=q->worker;++w->waiters;
 while(q->state==1||q->state==2){
  if(ssx3_process_callbacks_is_actor(c->callbacks)){
   pthread_mutex_unlock(&c->lock);int delay_error=0;
   if(!ssx3_native_file_pump_actor(c,&delay_error)){
    pthread_mutex_lock(&c->lock);out->cleanup_error=out->legacy_error=delay_error?delay_error:EIO;
    while(q->state==1||q->state==2){int wait=channel_wait(c,w);if(wait&&!out->cleanup_error)out->cleanup_error=wait;}
    out->completed=q->state>=3;out->retired=q->state==0;out->operation_error=w->error;
    --w->waiters;pthread_mutex_unlock(&c->lock);return out->cleanup_error;
   }
   pthread_mutex_lock(&c->lock);continue;
  }
  uint64_t generation=c->completion_generation;
  while(!c->completion_set&&c->completion_generation==generation){int wait=channel_wait(c,w);if(wait&&!out->cleanup_error)out->cleanup_error=wait;}
  c->completion_set=0;
 }
 out->completed=q->state>=3;out->retired=q->state==0;out->operation_error=out->legacy_error=w->error;--w->waiters;pthread_mutex_unlock(&c->lock);return out->cleanup_error;
}
int ssx3_native_file_wait(struct ssx3_native_file_channel *c,struct ssx3_native_file_request *q,int *native_error)
{
 if(!c||!q||!native_error)return 0;struct ssx3_native_file_wait_outcome out={0};
 ssx3_native_file_wait_continue(c,q,&out);*native_error=out.legacy_error;
 return out.completed&&!*native_error;
}
int ssx3_native_file_retire_continue(struct ssx3_native_file_channel *c,struct ssx3_native_file_request *q,struct ssx3_native_file_retire_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_file_retire_outcome){0};if(!c||!q)return EINVAL;
 int lock=pthread_mutex_lock(&c->lock);if(lock){out->cleanup_error=lock;return lock;}
 if(!q->state){int unlock=pthread_mutex_unlock(&c->lock);out->cleanup_error=unlock;return unlock?unlock:EINVAL;}
 int self=current_callback==q;
 if(!self)while(q->state!=4){int error=channel_wait(c,q->worker);if(error&&!out->cleanup_error)out->cleanup_error=error;}
 else if (q->worker->callback_request==q) q->worker->callback_retired=1;
 if (q->job==SSX3_NATIVE_FILE_MOUNT_BIGF && q->result.status==SSX3_NATIVE_FILE_OK) {
  struct ssx3_native_file_provider *p=q->result.provider;
  p->registered=1;*c->provider_tail=p;c->provider_tail=&p->next;
 }
 if (q->job==SSX3_NATIVE_FILE_CLOSE && q->result.status==SSX3_NATIVE_FILE_OK) {
  struct ssx3_native_file *f=q->input.close.file;
  if (f->closed) q->result.status=SSX3_NATIVE_FILE_INVALID;
  else {f->closed=1;--c->handles;--q->worker->handles;}
  q->input.close.file=NULL;
 }
 if (q->job==SSX3_NATIVE_FILE_UNMOUNT && q->result.status==SSX3_NATIVE_FILE_OK) {
  struct ssx3_native_file_provider *p=q->input.unmount.provider;
  /* The backing member holds its parent provider across registration and
   * until this child provider is actually retired. Channel lock is held. */
  if(p->backing&&p->backing->provider)--p->backing->provider->children;
  provider_free(p);q->input.unmount.provider=NULL;
 }
 struct ssx3_native_file *f=q->retained_file;q->retained_file=NULL;
 if (f) {
  --f->request_refs;
  if (f->closed && !f->request_refs) {if (f->provider) --f->provider->children;free(f);}
 }
 out->request_result=q->result;out->worker_error=q->worker->error;
 if(q->worker->error&&!q->result.native_error)q->result.native_error=q->worker->error;
 --c->outstanding;--q->worker->outstanding;q->state=0;q->next=NULL;q->worker=NULL;out->completed=1;int unlock=pthread_mutex_unlock(&c->lock);if(unlock&&!out->cleanup_error)out->cleanup_error=unlock;return out->cleanup_error;
}
int ssx3_native_file_retire(struct ssx3_native_file_channel *c,struct ssx3_native_file_request *q)
{struct ssx3_native_file_retire_outcome out={0};ssx3_native_file_retire_continue(c,q,&out);return out.completed;}
int ssx3_native_file_worker_priority_scope(struct ssx3_native_file_worker *w,int priority,ssx3_native_file_scope_fn callback,void *context)
{
 if(!w||!callback)return 0;struct ssx3_native_file_channel *c=w->channel;
 pthread_mutex_lock(&c->lock);if(c->stopping||!worker_ensure_started(w)){pthread_mutex_unlock(&c->lock);return 0;}pthread_mutex_unlock(&c->lock);
 pthread_mutex_lock(&w->scope_lock);pthread_mutex_lock(&c->lock);int previous=w->limit;
 if(w->stopping||previous<priority){pthread_mutex_unlock(&c->lock);pthread_mutex_unlock(&w->scope_lock);return 0;}
 w->limit=priority;++w->scopes;pthread_mutex_unlock(&c->lock);int result=callback(context,priority);
 pthread_mutex_lock(&c->lock);w->limit=previous;pthread_cond_broadcast(&c->changed);pthread_mutex_unlock(&c->lock);
 pthread_mutex_unlock(&w->scope_lock);pthread_mutex_lock(&c->lock);--w->scopes;pthread_mutex_unlock(&c->lock);return result;
}
int ssx3_native_file_priority_scope(struct ssx3_native_file_channel *c,int priority,ssx3_native_file_scope_fn callback,void *context)
{return c?ssx3_native_file_worker_priority_scope(c->default_worker,priority,callback,context):0;}
int ssx3_native_file_worker_close(struct ssx3_native_file_worker **owner,struct ssx3_native_file_result *result)
{
 if(!owner||!*owner||!result)return 0;struct ssx3_native_file_worker *w=*owner;struct ssx3_native_file_channel *c=w->channel;*result=(struct ssx3_native_file_result){0};
 pthread_mutex_lock(&c->lock);
 if((w==c->default_worker&&!c->stopping)||w->handles||w->pending||w->active||w->callbacks||w->outstanding||w->scopes||w->waiters||w->dependency){result->status=SSX3_NATIVE_FILE_INVALID;pthread_mutex_unlock(&c->lock);return 0;}
 for(struct ssx3_native_file_provider *p=c->providers;p;p=p->next)if(p->worker==w){result->status=SSX3_NATIVE_FILE_INVALID;pthread_mutex_unlock(&c->lock);return 0;}
 if(w->created&&!w->joined&&pthread_equal(w->thread,pthread_self())){result->status=SSX3_NATIVE_FILE_RESOURCE;result->native_error=EDEADLK;pthread_mutex_unlock(&c->lock);return 0;}
 w->stopping=1;pthread_cond_broadcast(&c->changed);pthread_mutex_unlock(&c->lock);
 if(w->created&&!w->joined){int e=pthread_join(w->thread,NULL);if(e){result->status=SSX3_NATIVE_FILE_RESOURCE;result->native_error=e;return 0;}w->joined=1;}
 if(w->mount){result->source=ssx3_image_fs_release_view(w->fs,&w->mount);if(result->source.code){result->status=SSX3_NATIVE_FILE_IO;return 0;}}
 pthread_mutex_lock(&c->lock);struct ssx3_native_file_worker **at=&c->workers;while(*at&&*at!=w)at=&(*at)->next;
 if(!*at){pthread_mutex_unlock(&c->lock);result->status=SSX3_NATIVE_FILE_INVALID;return 0;}
 *at=w->next;if(c->default_worker==w)c->default_worker=NULL;pthread_mutex_unlock(&c->lock);
 int error=w->error;pthread_mutex_destroy(&w->scope_lock);free(w);*owner=NULL;
 if(error){result->status=SSX3_NATIVE_FILE_RESOURCE;result->native_error=error;return 0;}return 1;
}
int ssx3_native_file_channel_close(struct ssx3_native_file_channel **owner,struct ssx3_native_file_result *result)
{
 if(!owner||!*owner||!result)return 0;struct ssx3_native_file_channel *c=*owner;*result=(struct ssx3_native_file_result){0};
 pthread_mutex_lock(&c->lock);if(c->handles||c->active_callbacks||c->providers||c->outstanding||c->failure_notification){result->status=SSX3_NATIVE_FILE_INVALID;pthread_mutex_unlock(&c->lock);return 0;}
 for(struct ssx3_native_file_worker *w=c->workers;w;w=w->next)if(w->pending||w->active||w->callbacks||w->outstanding||w->scopes||w->waiters||w->dependency){result->status=SSX3_NATIVE_FILE_INVALID;pthread_mutex_unlock(&c->lock);return 0;}
 c->stopping=1;pthread_mutex_unlock(&c->lock);struct ssx3_native_file_result first={0};
 while(c->workers){struct ssx3_native_file_worker *w=c->workers;struct ssx3_native_file_result current={0};
  int okay=ssx3_native_file_worker_close(&w,&current);if(!okay&&!first.status)first=current;
  if(w){*result=current;return 0;}}
 pthread_cond_destroy(&c->changed);pthread_mutex_destroy(&c->lock);free(c);*owner=NULL;*result=first;return first.status==SSX3_NATIVE_FILE_OK;
}
