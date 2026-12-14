#include "services/io/scene_sync_io.h"
#include <errno.h>

struct sync_scope {
 struct ssx3_native_file_channel *channel;
 const char *path;
 void *destination;size_t bytes;
 struct ssx3_native_file **file;
 struct ssx3_native_file_result result;
 int close_only;
 int allow_file_errors,completed,allow_short_read;
 int read_completed,close_completed,submitted,close_submitted;
 struct ssx3_native_file_result read_result,close_result;
};
static int request(struct sync_scope *scope,struct ssx3_native_file_request *q)
{
 scope->completed=0;scope->submitted=0;
 if(!ssx3_native_file_submit(scope->channel,q)) {scope->result=q->result;return 0;}
 scope->submitted=1;
 int error=0;int waited=ssx3_native_file_wait(scope->channel,q,&error);
 /* This request has no callback. Retirement joins the actual worker before
  * its stack storage can leave the priority scope. */
 int retired=ssx3_native_file_retire(scope->channel,q);
 scope->result=q->result;
 if(!waited || !retired) {
  if(!scope->result.native_error)scope->result.native_error=error?error:EIO;
  if(scope->result.status==SSX3_NATIVE_FILE_OK)scope->result.status=SSX3_NATIVE_FILE_RESOURCE;
  return 0;
 }
 scope->completed=scope->result.status!=SSX3_NATIVE_FILE_UNSUPPORTED;
 return scope->result.status==SSX3_NATIVE_FILE_OK && !scope->result.native_error;
}
static int close_file(struct sync_scope *scope,unsigned char priority)
{
 if(!*scope->file){scope->completed=scope->close_completed=1;return 1;}
 struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_CLOSE,.priority=priority,
  .input.close={*scope->file}};
 int ok=request(scope,&q);scope->close_submitted=scope->submitted;scope->close_result=scope->result;
 scope->close_completed=scope->submitted&&!q.input.close.file;
 /* Successful CLOSE retirement consumes the real file even if a later host
  * wait error is reported. A failed close retains it for cleanup/retry. */
 if(!q.input.close.file)*scope->file=NULL;
 return ok;
}
static int run_scope(void *arg,int priority)
{
 struct sync_scope *scope=arg;
 unsigned char next=(unsigned char)(priority-1);
 if(scope->close_only)return close_file(scope,next);
 struct ssx3_native_file_request open={.job=SSX3_NATIVE_FILE_OPEN,
  .priority=(unsigned char)priority,.input.open={scope->path}};
 int opened=request(scope,&open);
 int open_completed=scope->completed;
 if(open.result.file)*scope->file=open.result.file;
 if(!opened) {
  struct ssx3_native_file_result original=scope->result;
  if(*scope->file)close_file(scope,next);
  int cleanup_completed=scope->completed;
  scope->result=original;
  return scope->allow_file_errors && open_completed && cleanup_completed;
 }
 struct ssx3_native_file_request read={.job=SSX3_NATIVE_FILE_READ,.priority=next,
  .input.read={*scope->file,0,scope->destination,scope->bytes}};
 int read_ok=request(scope,&read);
 int read_completed=scope->completed;
 struct ssx3_native_file_result read_result=scope->result;
 scope->read_completed=read_completed;scope->read_result=read_result;
 if(read_ok && read.result.transferred!=scope->bytes && !scope->allow_short_read) {
  read_ok=0;read_result.status=SSX3_NATIVE_FILE_IO;
 }
 int close_ok=close_file(scope,next);
 scope->close_completed=scope->completed;scope->close_result=scope->result;
 if(!read_ok || (scope->allow_short_read && close_ok))scope->result=read_result;
 return scope->allow_file_errors ? read_completed && scope->completed : read_ok && close_ok;
}
static int invoke(struct sync_scope *scope,int priority,struct ssx3_native_file_result *result)
{
 if(!scope->channel || !scope->file || !result || priority<=0 || priority>255) {
  if(result)*result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_PRIORITY};
  return 0;
 }
 int ok=ssx3_native_file_priority_scope(scope->channel,priority,run_scope,scope);
 if(!ok && scope->result.status==SSX3_NATIVE_FILE_OK && !scope->result.native_error)
  scope->result.status=SSX3_NATIVE_FILE_PRIORITY;
 *result=scope->result;return ok;
}
int ssx3_scene_sync_read(struct ssx3_native_file_channel *channel,const char *path,
 void *destination,size_t bytes,int priority,struct ssx3_native_file **file,
 struct ssx3_native_file_result *result)
{
 if(!path || !destination || !bytes || !file || *file || bytes>INT32_MAX) {
  if(result)*result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_INVALID};
  return 0;
 }
 struct sync_scope scope={.channel=channel,.path=path,.destination=destination,.bytes=bytes,.file=file};
 return invoke(&scope,priority,result);
}
int ssx3_scene_sync_close_continue(struct ssx3_native_file_channel *channel,int priority,struct ssx3_native_file **file,
 struct ssx3_native_file_result *result,struct ssx3_scene_sync_close_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_scene_sync_close_outcome){0};
 struct sync_scope scope={.channel=channel,.file=file,.close_only=1};
 int ok=invoke(&scope,priority,result);out->completed=(unsigned)scope.close_completed;out->submitted=(unsigned)scope.close_submitted;
 int e=ok?0:result&&result->native_error?result->native_error:EIO;
 if(!ok&&(scope.close_submitted||scope.close_completed))out->cleanup_error=e;return e;
}
int ssx3_scene_sync_close(struct ssx3_native_file_channel *channel,int priority,
 struct ssx3_native_file **file,struct ssx3_native_file_result *result)
{
 struct sync_scope scope={.channel=channel,.file=file,.close_only=1};
 return invoke(&scope,priority,result);
}
int ssx3_scene_sync_read_eof_attempt(struct ssx3_native_file_channel *channel,const char *path,
 void *destination,size_t bytes,int priority,struct ssx3_native_file **file,
 struct ssx3_native_file_result *result)
{
 if(!path||!destination||!bytes||!file||*file||bytes>INT32_MAX){
  if(result)*result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_INVALID};return 0;
 }
 struct sync_scope scope={.channel=channel,.path=path,.destination=destination,.bytes=bytes,.file=file,.allow_file_errors=1,.allow_short_read=1};
 return invoke(&scope,priority,result);
}
int ssx3_scene_sync_read_attempt(struct ssx3_native_file_channel *channel,const char *path,
 void *destination,size_t bytes,int priority,struct ssx3_native_file **file,
 struct ssx3_native_file_result *result)
{
 if(!path || !destination || !bytes || !file || *file || bytes>INT32_MAX) {
  if(result)*result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_INVALID};
  return 0;
 }
 struct sync_scope scope={.channel=channel,.path=path,.destination=destination,
  .bytes=bytes,.file=file,.allow_file_errors=1};
 return invoke(&scope,priority,result);
}

int ssx3_scene_sync_config_read(struct ssx3_native_file_channel *channel,const char *path,
 void *destination,size_t bytes,size_t required,int priority,struct ssx3_native_file **file,
 struct ssx3_native_file_result *result)
{
 if(!path||!destination||!bytes||required>bytes||!file||*file||!result||bytes>INT32_MAX){
  if(result)*result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_INVALID};return 0;
 }
 struct sync_scope scope={.channel=channel,.path=path,.destination=destination,.bytes=bytes,.file=file,.allow_file_errors=1,.allow_short_read=1};
 if(!invoke(&scope,priority,result))return 0;
 /* Real worker/admission failures remain failures; completed ordinary file
  * errors are ignored only after all parser bytes were actually produced. */
 if(!scope.read_completed||!scope.close_completed||scope.read_result.native_error||scope.close_result.native_error||
    scope.read_result.status==SSX3_NATIVE_FILE_RESOURCE||scope.close_result.status==SSX3_NATIVE_FILE_RESOURCE||
    scope.read_result.status==SSX3_NATIVE_FILE_UNSUPPORTED||scope.close_result.status==SSX3_NATIVE_FILE_UNSUPPORTED||
    scope.read_result.transferred<required){
  if(!result->native_error)result->native_error=scope.read_result.native_error?scope.read_result.native_error:
   scope.close_result.native_error?scope.close_result.native_error:EIO;
  return 0;
 }
 return 1;
}
