#include "scripts/actions/text.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdio.h>

struct ssx3_action_text_file {
 struct ssx3_action_text_file *next;
 struct ssx3_native_file *file;
 unsigned char *bytes;
 size_t size;
 int priority;
};
struct file_scope {struct ssx3_action_text *owner;struct ssx3_action_text_file *file;
 struct ssx3_native_file_channel *channel;const char *path;int close_only;};

static int request(struct file_scope *s,struct ssx3_native_file_request *request)
{
 if(!ssx3_native_file_submit(s->channel,request)){s->owner->result=request->result;return 0;}
 int error=0,waited=ssx3_native_file_wait(s->channel,request,&error);
 int retired=ssx3_native_file_retire(s->channel,request);
 s->owner->result=request->result;
 if(!waited||!retired){
  if(!s->owner->result.native_error)s->owner->result.native_error=error?error:EIO;
  if(s->owner->result.status==SSX3_NATIVE_FILE_OK)s->owner->result.status=SSX3_NATIVE_FILE_RESOURCE;
  return 0;
 }
 return request->result.status==SSX3_NATIVE_FILE_OK&&!request->result.native_error;
}
static int close_file(struct file_scope *s,unsigned char priority)
{
 if(!s->file->file)return 1;
 struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_CLOSE,.priority=priority,.input.close={s->file->file}};
 int ok=request(s,&q);if(!q.input.close.file)s->file->file=NULL;return ok;
}
static int file_operation(void *context,int priority)
{
 struct file_scope *s=context;struct ssx3_action_text_file *f=s->file;
 unsigned char next=(unsigned char)((uint32_t)priority-1u);
 if(s->close_only)return close_file(s,next);
 struct ssx3_native_file_request open={.job=SSX3_NATIVE_FILE_OPEN,.priority=(unsigned char)priority,.input.open={s->path}};
 int ok=request(s,&open);if(open.result.file)f->file=open.result.file;
 if(!ok)goto finish;
 struct ssx3_native_file_request size={.job=SSX3_NATIVE_FILE_SIZE,.priority=next,.input.size={f->file}};
 if(!(ok=request(s,&size)))goto finish;
 if(size.result.size>INT32_MAX){s->owner->result.status=SSX3_NATIVE_FILE_INVALID;ok=0;goto finish;}
 f->size=(size_t)size.result.size;
 f->bytes=malloc(f->size?f->size:1);
 if(!f->bytes){s->owner->result.status=SSX3_NATIVE_FILE_RESOURCE;s->owner->result.native_error=ENOMEM;ok=0;goto finish;}
 struct ssx3_native_file_request read={.job=SSX3_NATIVE_FILE_READ,.priority=next,.input.read={f->file,0,f->bytes,f->size}};
 ok=request(s,&read);
 if(ok&&read.result.transferred!=f->size){s->owner->result.status=SSX3_NATIVE_FILE_IO;ok=0;}
finish:
 {struct ssx3_native_file_result prior=s->owner->result;int closed=close_file(s,next);
  if(!ok)s->owner->result=prior;return ok&&closed;}
}
static int append(struct ssx3_action_text *text,unsigned char byte)
{
 if(text->size==text->capacity){
  size_t grow=text->capacity/2;
  if(grow<1024)grow=1024;
  if(text->capacity>SIZE_MAX-grow){text->result.status=SSX3_NATIVE_FILE_RESOURCE;text->result.native_error=ENOMEM;return 0;}
  size_t capacity=text->capacity+grow;unsigned char *p=realloc(text->bytes,capacity);
  if(!p){text->result.status=SSX3_NATIVE_FILE_RESOURCE;text->result.native_error=ENOMEM;return 0;}
  text->bytes=p;text->capacity=capacity;
 }
 text->bytes[text->size++]=byte;return 1;
}
static int load_file(struct ssx3_action_text *,struct ssx3_native_file_channel *,const char *,const int32_t *,const char *,size_t);
static void skip_line(const unsigned char *bytes,size_t size,size_t *position,uint32_t *line)
{while(*position<size&&bytes[*position]!='\n')++*position;if(*position<size){++*position;++*line;}}
static int marker(struct ssx3_action_text *text,uint32_t line,const char *path)
{
 char number[32];int n=snprintf(number,sizeof number,"# %d \"",(int32_t)line);
 if(n<0||(size_t)n>=sizeof number)return 0;
 for(int i=0;i<n;i++)if(!append(text,(unsigned char)number[i]))return 0;
 while(*path)if(!append(text,(unsigned char)*path++))return 0;
 return append(text,'"')&&append(text,'\n');
}

static int include_line(struct ssx3_action_text *text,struct ssx3_native_file_channel *channel,
 const char *path,const char *directory,size_t prefix,const int32_t *priority,const unsigned char *bytes,size_t size,size_t *position,uint32_t *line)
{
 size_t p=*position;char name[16];size_t n=0;
 while(p<size&&(bytes[p]==' '||bytes[p]=='\t'||bytes[p]=='\r'))p++;
 while(p<size&&n<15&&((bytes[p]>='a'&&bytes[p]<='z')||(bytes[p]>='A'&&bytes[p]<='Z')))name[n++]=(char)bytes[p++];
 name[n]=0;
 if(strcmp(name,"include")){skip_line(bytes,size,&p,line);*position=p;return 1;}
 while(p<size&&(bytes[p]==' '||bytes[p]=='\t'||bytes[p]=='\r'))p++;
 if(p==size||bytes[p]!='"'){skip_line(bytes,size,&p,line);*position=p;return 1;}p++;
 size_t begin=p;while(p<size&&bytes[p]!='"'&&bytes[p]!='\n')p++;
 if(p==size||bytes[p]!='"'){skip_line(bytes,size,&p,line);*position=p;return 1;}
 size_t length=p-begin;p++;
 while(p<size&&(bytes[p]==' '||bytes[p]=='\t'||bytes[p]=='\r'))p++;
 if(p<size&&bytes[p]!='\n'){skip_line(bytes,size,&p,line);*position=p;return 1;}
 if(p<size){p++;++*line;}
 if(prefix>SIZE_MAX-length-1)return 0;
 char *child=malloc(prefix+length+1);if(!child){text->result.status=SSX3_NATIVE_FILE_RESOURCE;text->result.native_error=ENOMEM;return 0;}
 memcpy(child,directory,prefix);memcpy(child+prefix,bytes+begin,length);child[prefix+length]=0;
 int ok=load_file(text,channel,child,priority,directory,prefix);free(child);*position=p;
 return ok&&marker(text,*line,path);
}

static int preprocess(struct ssx3_action_text *text,struct ssx3_native_file_channel *channel,
 const char *path,const char *directory,size_t prefix,const int32_t *priority,const unsigned char *bytes,size_t size)
{
 size_t p=0;uint32_t line=1;
 while(p<size){
  while(p<size&&(bytes[p]==' '||bytes[p]=='\t'||bytes[p]=='\r'))if(!append(text,bytes[p++]))return 0;
  if(p==size)break;
  if(bytes[p]=='#'){p++;if(!include_line(text,channel,path,directory,prefix,priority,bytes,size,&p,&line))return 0;continue;}
  if(bytes[p]=='/'&&p+1<size&&bytes[p+1]=='/'){
   p+=2;while(p<size&&bytes[p]!='\n')p++;
   if(p<size){if(!append(text,bytes[p++]))return 0;++line;}
   continue;
  }
  if(bytes[p]=='/'&&p+1<size&&bytes[p+1]=='*'){
   p+=2;int newline=0,closed=0;
   while(p<size){
    if(bytes[p]=='*'&&p+1<size&&bytes[p+1]=='/'){p+=2;closed=1;break;}
    if(bytes[p]=='\n'){newline=1;++line;if(!append(text,bytes[p]))return 0;}
    p++;
   }
   if(!closed)break;
   if(!newline&&!append(text,' '))return 0;
   continue;
  }
  do{unsigned char c=bytes[p++];if(!append(text,c))return 0;if(c=='\n'){++line;break;}}while(p<size);
 }
 return 1;
}

static int load_file(struct ssx3_action_text *text,struct ssx3_native_file_channel *channel,
                     const char *path,const int32_t *priority,const char *directory,size_t prefix)
{
 struct ssx3_action_text_file *file=calloc(1,sizeof *file);
 if(!file){text->result.status=SSX3_NATIVE_FILE_RESOURCE;text->result.native_error=ENOMEM;return 0;}
 file->priority=*priority;file->next=text->files;text->files=file;
 struct file_scope scope={text,file,channel,path,0};
 text->result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_PRIORITY};
 if(!ssx3_native_file_priority_scope(channel,file->priority,file_operation,&scope))return 0;
 int ok=marker(text,1,path)&&preprocess(text,channel,path,directory,prefix,priority,file->bytes,file->size);
 if(!ok&&text->result.status==SSX3_NATIVE_FILE_OK&&!text->result.native_error)
  text->result.status=SSX3_NATIVE_FILE_INVALID;
 /* The opened file has closed before preprocessing; keep its bytes alive
  * through recursive includes, then release the actual backing. */
 struct ssx3_action_text_file **link=&text->files;
 while(*link!=file)link=&(*link)->next;
 *link=file->next;free(file->bytes);free(file);return ok;
}
int ssx3_action_text_load(struct ssx3_action_text *text,struct ssx3_native_file_channel *channel,
                          const char *path,const int32_t *priority)
{
 if(!text||!channel||!path||!priority||text->bytes||text->files)return 0;
 text->bytes=malloc(2048);if(!text->bytes){text->result.status=SSX3_NATIVE_FILE_RESOURCE;text->result.native_error=ENOMEM;return 0;}
 text->capacity=2048;text->size=0;
 const char *slash=strrchr(path,'/');size_t prefix=slash?(size_t)(slash-path)+1:0;
 return load_file(text,channel,path,priority,path,prefix);
}
int ssx3_action_text_close(struct ssx3_action_text *text,struct ssx3_native_file_channel *channel)
{
 if(!text||!channel)return 0;
 while(text->files){
  struct ssx3_action_text_file *file=text->files;struct file_scope scope={text,file,channel,NULL,1};
  if(file->file&&!ssx3_native_file_priority_scope(channel,file->priority,file_operation,&scope))return 0;
  text->files=file->next;free(file->bytes);free(file);
 }
 free(text->bytes);text->bytes=NULL;text->size=text->capacity=0;return 1;
}
