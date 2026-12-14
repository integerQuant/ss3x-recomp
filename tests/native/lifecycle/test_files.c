#include "component_checks.h"
#include "services/io/file_channel.h"
#include "services/io/async_file_load.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int ssx3_test_file_job_join(struct ssx3_native_file_channel *files,
 struct ssx3_native_file_request *q,int *error)
{
 if(!ssx3_native_file_submit(files,q))return 0;
 if(!ssx3_native_file_wait(files,q,error)||!ssx3_native_file_retire(files,q))_Exit(1);
 return 1;
}
/* Exercise the real archive provider and the lifetime of an open member. */
int ssx3_test_mapgfx_provider(struct ssx3_native_file_channel *files)
{
 struct ssx3_native_file_provider *provider=NULL;
 struct ssx3_native_file *file=NULL;
 struct ssx3_native_file_request q={0};
 unsigned char signature[4];int error=0,failed=0;
#define FILE_JOB() ssx3_test_file_job_join(files,&q,&error)
 q.job=SSX3_NATIVE_FILE_MOUNT_BIGF;q.priority=100;
 q.input.mount.path="data\\ui\\mapgfx.big";q.input.mount.prefix="";
 if(!FILE_JOB())return error?error:EIO;
 if(q.result.status!=SSX3_NATIVE_FILE_OK||!q.result.provider)return EIO;
 provider=q.result.provider;
 q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_OPEN,.priority=100,
  .input.open={"|map_mtn.xsh"}};
 if(!FILE_JOB()){failed=1;goto cleanup;}
 if(q.result.status!=SSX3_NATIVE_FILE_OK||!q.result.file){failed=1;goto cleanup;}
 file=q.result.file;
 q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_READ,.priority=100,
  .input.read={file,0,signature,sizeof signature}};
 if(!FILE_JOB()||q.result.status!=SSX3_NATIVE_FILE_OK||
    q.result.transferred!=sizeof signature||memcmp(signature,"SHPX",4))failed=1;
 if(!failed){
  q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,
   .input.unmount={provider}};
  if(!FILE_JOB()||q.result.status!=SSX3_NATIVE_FILE_UNSUPPORTED)failed=1;
 }
cleanup:
 if(file){
  q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_CLOSE,.priority=100,
   .input.close={file}};
  if(!FILE_JOB()||q.result.status!=SSX3_NATIVE_FILE_OK)_Exit(1);
 }
 if(provider){
  q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,
   .input.unmount={provider}};
  if(!FILE_JOB()||q.result.status!=SSX3_NATIVE_FILE_OK)_Exit(1);
 }
#undef FILE_JOB
 return failed?(error?error:EIO):0;
}
/* Check actual pathname capture, allocation/read/close and cancellation
 * ownership with the existing real channel; no injected completion results. */
int ssx3_test_async_files(struct ssx3_native_file_channel *files)
{
 struct ssx3_native_async_file_load *load=NULL;
 struct ssx3_native_file_result result={0};unsigned char *bytes=NULL;
 size_t count=0,taken=0;int error=0;int32_t stopped=0;uint32_t info_size=0;
 if(!ssx3_native_file_path_info(files,NULL,"data\\config\\music.inf",&info_size,&result)||!info_size)return EIO;
 char path[]="data\\config\\music.inf";
 if(!ssx3_native_async_file_start_allocated(&load,files,path,&result))goto failed;
 memset(path,'x',sizeof path-1); /* The queued OPEN must own its original name. */
 if(!ssx3_native_async_file_join(load,&count,&result)||!count||
    !ssx3_native_async_file_can_publish(load)||
    !ssx3_native_async_file_take_buffer(load,&bytes,&taken)||taken!=count)goto failed;
 free(bytes);bytes=NULL;
 if(!ssx3_native_async_file_close(&load,&result))goto failed;
 /* Mode-zero sound loading performs a real zero-byte READ and CLOSE. */
 if(!ssx3_native_async_file_start(&load,files,"data/config/music.inf",NULL,0,&result)||
    !ssx3_native_async_file_join(load,&count,&result)||count||
    !ssx3_native_async_file_close(&load,&result))goto failed;
 /* An ordinary absent-file result retires its child without readable data. */
 if(!ssx3_native_async_file_start_allocated(&load,files,"data/config/native-fixture-absent.inf",&result)||
    !ssx3_native_async_file_join_attempt(load,&count,&result)||
    result.status!=SSX3_NATIVE_FILE_NOT_FOUND||result.native_error||
    ssx3_native_async_file_can_publish(load))goto failed;
 (void)ssx3_native_async_file_close(&load,&result);
 if(load)goto failed;
 if(!ssx3_native_async_file_start_allocated(&load,files,"data/config/music.inf",&result)||
    !ssx3_native_async_file_stop_attempt(load,&stopped,&error)||stopped!=1||
    !ssx3_native_async_file_retire_attempt(load,&count,&result)||result.native_error||
    ssx3_native_async_file_can_publish(load))goto failed;
 (void)ssx3_native_async_file_close(&load,&result);
 if(load)goto failed;
 return 0;
failed:
 error=error?error:result.native_error?result.native_error:EIO;
 free(bytes);
 if(load){int stop_error=0;
  (void)ssx3_native_async_file_stop(load,&stop_error);
  if(!ssx3_native_async_file_retire_attempt(load,&count,&result))_Exit(1);
  (void)ssx3_native_async_file_close(&load,&result);if(load)_Exit(1);
 }
 return error;
}
