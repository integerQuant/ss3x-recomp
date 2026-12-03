#include "native_ui_file.h"
#include "native_scene_refpack.h"
#include <errno.h>
#include <stdlib.h>
#include <stdint.h>
struct file_scope { struct ssx3_ui_file *owner; struct ssx3_native_file_channel *channel; const char *path; int close_only,allow_file_errors,completed; };
static int request(struct file_scope *s,struct ssx3_native_file_request *q)
{
 s->completed=0;
 if(!ssx3_native_file_submit(s->channel,q)){s->owner->result=q->result;return 0;}
 int error=0,waited=ssx3_native_file_wait(s->channel,q,&error);
 int retired=ssx3_native_file_retire(s->channel,q);
 s->owner->result=q->result;
 if(!waited||!retired){if(!s->owner->result.native_error)s->owner->result.native_error=error?error:EIO;
  if(s->owner->result.status==SSX3_NATIVE_FILE_OK)s->owner->result.status=SSX3_NATIVE_FILE_RESOURCE;return 0;}
 s->completed=q->result.status!=SSX3_NATIVE_FILE_UNSUPPORTED;
 return q->result.status==SSX3_NATIVE_FILE_OK && !q->result.native_error;
}
static int close_file(struct file_scope *s,unsigned char priority)
{
 if(!s->owner->file){s->completed=1;return 1;}
 struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_CLOSE,.priority=priority,.input.close={s->owner->file}};
 int ok=request(s,&q);if(!q.input.close.file)s->owner->file=NULL;return ok;
}
static int scope_run(void *context,int priority)
{
 struct file_scope *s=context;struct ssx3_ui_file *o=s->owner;
 unsigned char next=(unsigned char)((uint32_t)priority-1u);
 if(s->close_only)return close_file(s,next);
 struct ssx3_native_file_request open={.job=SSX3_NATIVE_FILE_OPEN,.priority=(unsigned char)priority,.input.open={s->path}};
 int ok=request(s,&open);if(open.result.file)o->file=open.result.file;
 if(!ok)goto finish;
 struct ssx3_native_file_request size={.job=SSX3_NATIVE_FILE_SIZE,.priority=next,.input.size={o->file}};
 if(!(ok=request(s,&size)))goto finish;
 if(!size.result.size||size.result.size>INT32_MAX){o->result.status=SSX3_NATIVE_FILE_INVALID;ok=0;goto finish;}
 o->size=(size_t)size.result.size;o->bytes=malloc(o->size);
 if(!o->bytes){o->result.status=SSX3_NATIVE_FILE_RESOURCE;o->result.native_error=ENOMEM;ok=0;goto finish;}
 struct ssx3_native_file_request read={.job=SSX3_NATIVE_FILE_READ,.priority=next,.input.read={o->file,0,o->bytes,o->size}};
 ok=request(s,&read);
 int read_completed=s->completed;
 o->read_completed=(unsigned)read_completed;o->read_result=read.result;
 if(ok&&read.result.transferred!=o->size){o->result.status=SSX3_NATIVE_FILE_IO;ok=0;}
 {struct ssx3_native_file_result prior=o->result;int closed=close_file(s,next);
  if(!ok)o->result=prior;
  return s->allow_file_errors ? read_completed&&s->completed : ok&&closed;}
finish:
 {struct ssx3_native_file_result prior=o->result;int closed=close_file(s,next);if(!ok)o->result=prior;return ok&&closed;}
}
static int load(struct ssx3_ui_file *o,struct ssx3_native_file_channel *c,const char *path,int priority,int expand,int allow_file_errors)
{
 if(!o||!c||!path||o->bytes||o->file)return 0;
 o->scope_priority=priority;o->read_completed=0;
 o->read_result=(struct ssx3_native_file_result){0};
 struct file_scope scope={.owner=o,.channel=c,.path=path,.allow_file_errors=allow_file_errors};
 o->result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_PRIORITY};
 if(!ssx3_native_file_priority_scope(c,priority,scope_run,&scope))return 0;
 if(!expand)return 1;
 size_t expanded_size=0;enum ssx3_scene_expand_status status=ssx3_scene_refpack_allocation(o->bytes,o->size,&expanded_size);
 if(status==SSX3_SCENE_EXPAND_RAW)return 1;
 if(status!=SSX3_SCENE_EXPAND_OK||!expanded_size){o->result.status=SSX3_NATIVE_FILE_INVALID;return 0;}
 unsigned char *expanded=malloc(expanded_size);if(!expanded){o->result.status=SSX3_NATIVE_FILE_RESOURCE;o->result.native_error=ENOMEM;return 0;}
 size_t written=0;status=ssx3_scene_refpack_decode(o->bytes,o->size,expanded,expanded_size,&written);
 if(status!=SSX3_SCENE_EXPAND_OK||written!=expanded_size){free(expanded);o->result.status=SSX3_NATIVE_FILE_INVALID;return 0;}
 free(o->bytes);o->bytes=expanded;o->size=expanded_size;return 1;
}
int ssx3_ui_lui_file_load(struct ssx3_ui_file *o,struct ssx3_native_file_channel *c,const char *path,int priority)
{return load(o,c,path,priority,0,0);}
int ssx3_ui_raw_file_load(struct ssx3_ui_file *o,struct ssx3_native_file_channel *c,const char *path,int priority)
{return load(o,c,path,priority,0,1);}
int ssx3_ui_xsh_file_load(struct ssx3_ui_file *o,struct ssx3_native_file_channel *c,const char *path,int priority)
{return load(o,c,path,priority,1,0);}
int ssx3_ui_file_close(struct ssx3_ui_file *o,struct ssx3_native_file_channel *c,int priority)
{
 if(!o||!c)return 0;
 (void)priority;struct file_scope scope={.owner=o,.channel=c,.close_only=1};
 if(o->file&&!ssx3_native_file_priority_scope(c,o->scope_priority,scope_run,&scope))return 0;
 free(o->bytes);o->bytes=NULL;o->size=0;return 1;
}
