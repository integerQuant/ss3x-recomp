#include "native_speech_directory.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
struct directory_scope {struct ssx3_speech_directory *owner;const char *path;int error;};
static uint32_t be32(const unsigned char *p)
{return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static int request(struct directory_scope *scope,struct ssx3_native_file_request *q)
{
 if(!ssx3_native_file_submit(scope->owner->channel,q)){scope->owner->result=q->result;return EIO;}
 int error=0;int waited=ssx3_native_file_wait(scope->owner->channel,q,&error);
 int retired=ssx3_native_file_retire(scope->owner->channel,q);
 scope->owner->result=q->result;
 if(!waited||!retired)return error?error:EIO;
 if(q->result.status!=SSX3_NATIVE_FILE_OK||q->result.native_error)return q->result.native_error?q->result.native_error:EIO;
 return 0;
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
 unsigned char *bytes=malloc(0xa90);if(!bytes){error=ENOMEM;goto finish;}
 struct ssx3_native_file_request read={.job=SSX3_NATIVE_FILE_READ,.priority=next,.input.read={owner->file,0,bytes,0xa90}};
 error=request(scope,&read);if(error)goto free_bytes;
 if(read.result.transferred<16){error=EINVAL;goto free_bytes;}
 if(memcmp(bytes,"BIGF",4)&&memcmp(bytes,"BIG4",4)){error=ENOTSUP;goto free_bytes;}
 uint32_t extent=be32(bytes+12);
 if(extent<16||extent>INT32_MAX){error=EINVAL;goto free_bytes;}
 if(extent<=0xa90){if(read.result.transferred<extent){error=EINVAL;goto free_bytes;}}
 else {
  if(read.result.transferred<0xa90){error=EINVAL;goto free_bytes;}
  unsigned char *larger=realloc(bytes,extent);if(!larger){error=ENOMEM;goto free_bytes;}bytes=larger;
  struct ssx3_native_file_request rest={.job=SSX3_NATIVE_FILE_READ,.priority=next,.input.read={owner->file,0xa90,bytes+0xa90,extent-0xa90}};
  error=request(scope,&rest);if(error)goto free_bytes;
  if(rest.result.transferred!=extent-0xa90){error=EINVAL;goto free_bytes;}
 }
 error=decode(owner,bytes,extent);
free_bytes:free(bytes);
finish:{int close_error=close_file(scope,next);if(!error)error=close_error;}
 scope->error=error;return !error;
}
static int close_run(void *context,int priority)
{
 struct directory_scope *scope=context;
 scope->error=close_file(scope,(unsigned char)((uint32_t)priority-1u));
 return !scope->error;
}
int ssx3_speech_directory_open(struct ssx3_speech_directory *owner,struct ssx3_native_file_channel *channel,const char *path,int priority)
{
 if(!owner||!channel||!path||owner->channel)return EINVAL;
 if(priority<=0||priority>255)return EINVAL;
 owner->channel=channel;owner->priority=priority;
 struct directory_scope scope={.owner=owner,.path=path};
 if(!ssx3_native_file_priority_scope(channel,priority,run,&scope))return scope.error?scope.error:EIO;
 return 0;
}
int ssx3_speech_directory_close(struct ssx3_speech_directory *owner)
{
 if(!owner||!owner->channel)return EINVAL;
 if(owner->file){struct directory_scope scope={.owner=owner};
  /* A failed close retains the native file for an explicit retry. */
  if(!ssx3_native_file_priority_scope(owner->channel,owner->priority,close_run,&scope))return scope.error?scope.error:EIO;
 }
 for(size_t i=0;i<owner->count;i++)free(owner->entries[i].name);
 free(owner->entries);memset(owner,0,sizeof *owner);return 0;
}
const struct ssx3_speech_directory_entry *ssx3_speech_directory_find(const struct ssx3_speech_directory *owner,const char *name)
{
 if(!owner||!name)return NULL;
 for(size_t i=0;i<owner->count;i++){
  const unsigned char *a=(const unsigned char *)owner->entries[i].name;
  const unsigned char *b=(const unsigned char *)name;
  for(;;){unsigned x=*a++,y=*b++;if(x>='A'&&x<='Z')x+=32;if(y>='A'&&y<='Z')y+=32;
   if(x!=y)break;if(!x)return &owner->entries[i];}
 }
 return NULL;
}
