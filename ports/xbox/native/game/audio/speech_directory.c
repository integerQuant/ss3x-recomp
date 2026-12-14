#include "audio/speech_directory.h"
#include "services/strm_owner.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
struct directory_scope {struct ssx3_speech_directory *owner;const char *path;int error;};
struct ssx3_speech_directory_request {struct ssx3_native_file_request request;unsigned cleanup;};
static uint32_t be32(const unsigned char *p)
{return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static void remember(struct ssx3_speech_directory *owner,int error,int cleanup)
{if(error){int *first=cleanup?&owner->cleanup_error:&owner->operation_error;if(!*first)*first=error;}}
static int result_error(const struct ssx3_native_file_result *result)
{return result->native_error?result->native_error:result->status==SSX3_NATIVE_FILE_OK?0:EIO;}
static int finish_request(struct ssx3_speech_directory *owner,struct ssx3_native_file_request *copy,int *done)
{
 *done=0;struct ssx3_speech_directory_request *held=owner->request;if(!held){*done=1;return 0;}
 struct ssx3_native_file_request *q=&held->request;enum ssx3_native_file_job job=q->job;
 struct ssx3_native_file_wait_outcome waited={0};int error=ssx3_native_file_wait_continue(owner->channel,q,&waited);
 remember(owner,waited.operation_error,0);remember(owner,waited.cleanup_error,owner->closing);
 if(!waited.completed)return error?error:EBUSY;
 struct ssx3_native_file_retire_outcome retired={0};int retirement=ssx3_native_file_retire_continue(owner->channel,q,&retired);
 remember(owner,retired.worker_error,0);remember(owner,retired.cleanup_error,owner->closing);
 if(!retired.completed)return retirement?retirement:EBUSY;
 remember(owner,result_error(&retired.request_result),held->cleanup);
 owner->result=q->result;if(job==SSX3_NATIVE_FILE_OPEN)owner->file=retired.request_result.file;
 if(job==SSX3_NATIVE_FILE_CLOSE&&!q->input.close.file)owner->file=NULL;
 if(copy)*copy=*q;int current=waited.legacy_error?waited.legacy_error:result_error(&retired.request_result);
 if(!current)current=waited.cleanup_error?waited.cleanup_error:retired.cleanup_error;
 free(held);owner->request=NULL;*done=1;return current;
}
static int request(struct directory_scope *scope,struct ssx3_native_file_request *q)
{
 struct ssx3_speech_directory *owner=scope->owner;if(owner->request)return EBUSY;
 struct ssx3_speech_directory_request *held=calloc(1,sizeof *held);if(!held){remember(owner,ENOMEM,owner->closing);return ENOMEM;}
 held->request=*q;held->cleanup=owner->closing;owner->request=held;
 if(!ssx3_native_file_submit(owner->channel,&held->request)){
  owner->result=held->request.result;*q=held->request;int error=result_error(&q->result);if(!error)error=EIO;
  remember(owner,error,held->cleanup);free(held);owner->request=NULL;return error;}
 int done=0;return finish_request(owner,q,&done);
}
static int close_file(struct directory_scope *scope,unsigned char priority)
{
 if(!scope->owner->file)return 0;
 struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_CLOSE,.priority=priority,.input.close={scope->owner->file}};
 int error=request(scope,&q);if(!q.input.close.file)scope->owner->file=NULL;return error;
}
static int decode(struct ssx3_speech_directory *owner,const unsigned char *bytes,size_t extent)
{
 if(extent<16||(memcmp(bytes,"BIGF",4)&&memcmp(bytes,"BIG4",4)))return ENOTSUP;
 uint32_t count=be32(bytes+8);if(count>(extent-16)/9)return EINVAL;
 owner->entries=calloc(count?count:1,sizeof *owner->entries);if(!owner->entries)return ENOMEM;
 size_t at=16;
 for(uint32_t i=0;i<count;i++){
  if(at>extent||extent-at<9)return EINVAL;
  uint32_t offset=be32(bytes+at),size=be32(bytes+at+4);at+=8;
  const unsigned char *end=memchr(bytes+at,0,extent-at);if(!end)return EINVAL;
  size_t n=(size_t)(end-(bytes+at));if(!n)return EINVAL;
  for(size_t j=0;j<n;j++)if(bytes[at+j]&0x80)return ENOTSUP;
  char *name=malloc(n+1);if(!name)return ENOMEM;memcpy(name,bytes+at,n+1);
  owner->entries[i]=(struct ssx3_speech_directory_entry){name,offset,size};owner->count=i+1;at+=n+1;
 }
 return 0;
}
static int run(void *context,int priority)
{
 struct directory_scope *scope=context;struct ssx3_speech_directory *owner=scope->owner;
 unsigned char next=(unsigned char)((uint32_t)priority-1u);
 struct ssx3_native_file_request open={.job=SSX3_NATIVE_FILE_OPEN,.priority=(unsigned char)priority,.input.open={scope->path}};
 int error=request(scope,&open);if(open.result.file)owner->file=open.result.file;
 if(error)goto finish;
 unsigned char *bytes=malloc(0xa90);owner->buffer=bytes;if(!bytes){error=ENOMEM;goto finish;}
 struct ssx3_native_file_request read={.job=SSX3_NATIVE_FILE_READ,.priority=next,.input.read={owner->file,0,bytes,0xa90}};
 error=request(scope,&read);if(error)goto free_bytes;
 if(read.result.transferred<16){error=EINVAL;goto free_bytes;}
 if(memcmp(bytes,"BIGF",4)&&memcmp(bytes,"BIG4",4)){error=ENOTSUP;goto free_bytes;}
 uint32_t extent=be32(bytes+12);
 if(extent<16||extent>INT32_MAX){error=EINVAL;goto free_bytes;}
 if(extent<=0xa90){if(read.result.transferred<extent){error=EINVAL;goto free_bytes;}}
 else {
  if(read.result.transferred<0xa90){error=EINVAL;goto free_bytes;}
  unsigned char *larger=realloc(bytes,extent);if(!larger){error=ENOMEM;goto free_bytes;}bytes=larger;owner->buffer=bytes;
  struct ssx3_native_file_request rest={.job=SSX3_NATIVE_FILE_READ,.priority=next,.input.read={owner->file,0xa90,bytes+0xa90,extent-0xa90}};
  error=request(scope,&rest);if(error)goto free_bytes;
  if(rest.result.transferred!=extent-0xa90){error=EINVAL;goto free_bytes;}
 }
 error=decode(owner,bytes,extent);
free_bytes:if(!owner->request){free(owner->buffer);owner->buffer=NULL;}
finish:{int close_error=close_file(scope,next);if(!error)error=close_error;}
 remember(owner,error,0);scope->error=error;return !error;
}
static int close_run(void *context,int priority)
{
 struct directory_scope *scope=context;struct ssx3_speech_directory *owner=scope->owner;
 int done=0;scope->error=finish_request(owner,NULL,&done);if(!done)return 0;
 if(owner->file){scope->error=close_file(scope,(unsigned char)((uint32_t)priority-1u));if(owner->file)return 0;}
 scope->error=0;return 1;
}
int ssx3_speech_directory_open(struct ssx3_speech_directory *owner,struct ssx3_native_file_channel *channel,const char *path,int priority)
{
 if(!owner||!channel||!path||owner->channel)return EINVAL;if(priority<=0||priority>255)return EINVAL;
 owner->channel=channel;owner->priority=priority;size_t length=strlen(path);owner->path=malloc(length+1);
 if(!owner->path){owner->operation_error=ENOMEM;return ENOMEM;}memcpy(owner->path,path,length+1);owner->running=1;
 struct directory_scope scope={.owner=owner,.path=owner->path};int ok=ssx3_native_file_priority_scope(channel,priority,run,&scope);owner->running=0;
 int error=ok?0:scope.error?scope.error:EIO;remember(owner,error,0);if(!error)owner->ready=1;return error;
}
int ssx3_speech_directory_close_continue(struct ssx3_speech_directory *owner,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};if(!owner||!owner->channel)return EINVAL;
 out->operation_error=owner->operation_error;out->cleanup_error=owner->cleanup_error;if(owner->running)return EBUSY;
 owner->running=owner->closing=1;struct directory_scope scope={.owner=owner};
 int ok=1;if(owner->request||owner->file)ok=ssx3_native_file_priority_scope(owner->channel,owner->priority,close_run,&scope);owner->running=0;
 out->operation_error=owner->operation_error;out->cleanup_error=owner->cleanup_error;
 if(!ok||owner->request||owner->file)return scope.error?scope.error:EIO;
 for(size_t i=0;i<owner->count;i++)free(owner->entries[i].name);free(owner->entries);free(owner->buffer);free(owner->path);
 memset(owner,0,sizeof *owner);out->completed=1;return out->cleanup_error;
}
int ssx3_speech_directory_close(struct ssx3_speech_directory *owner)
{struct ssx3_native_strm_retirement out={0};return ssx3_speech_directory_close_continue(owner,&out);}
const struct ssx3_speech_directory_entry *ssx3_speech_directory_find(const struct ssx3_speech_directory *owner,const char *name)
{
 if(!owner||!name||!owner->ready||owner->closing)return NULL;
 for(size_t i=0;i<owner->count;i++){
  const unsigned char *a=(const unsigned char *)owner->entries[i].name;
  const unsigned char *b=(const unsigned char *)name;
  for(;;){unsigned x=*a++,y=*b++;if(x>='A'&&x<='Z')x+=32;if(y>='A'&&y<='Z')y+=32;
   if(x!=y)break;if(!x)return &owner->entries[i];}
 }
 return NULL;
}
