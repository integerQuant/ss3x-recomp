#include "native_music_config_file.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
int ssx3_native_music_config_file_open(struct ssx3_native_music_config_file *owner,struct ssx3_native_file_channel *channel,const int *live_priority)
{
 if(!owner||!channel||!live_priority||owner->channel)return 0;
 owner->channel=channel;
 uint32_t size=0;
 (void)ssx3_native_file_path_info(channel,NULL,"data/config/music.inf",&size,&owner->result);
 /* 101E60 leaves both parser pointers NULL and skips I/O on zero size. */
 if(!size){
  if(owner->result.native_error)return 0;
  if(owner->result.status==SSX3_NATIVE_FILE_RESOURCE||owner->result.status==SSX3_NATIVE_FILE_UNSUPPORTED||
     owner->result.status==SSX3_NATIVE_FILE_STOPPED||owner->result.status==SSX3_NATIVE_FILE_PRIORITY){
   owner->result.native_error=EIO;return 0;
  }
  return 1;
 }
 int priority=*live_priority;owner->priority=priority;
 if(size>=(uint32_t)INT32_MAX||priority<=0||priority>255){owner->result.native_error=EINVAL;return 0;}
 owner->bytes=malloc((size_t)size+1);
 if(!owner->bytes){owner->result.native_error=ENOMEM;return 0;}
 owner->length=size;
 /* 101E60 requests size+1. The real provider may return ordinary EOF after
  * size; distinguish that result from an actual failed or incomplete read. */
 if(!ssx3_scene_sync_config_read(channel,"data/config/music.inf",owner->bytes,(size_t)size+1,size,priority,&owner->file,&owner->result))return 0;
 owner->bytes[size]=0;
 char *nul=memchr(owner->bytes,0,owner->length);
 if(nul)owner->length=(size_t)(nul-owner->bytes);
 return 1;
}
void ssx3_native_music_config_file_release_bytes(struct ssx3_native_music_config_file *owner)
{
 if(!owner)return;
 free(owner->bytes);owner->bytes=NULL;owner->length=0;
 if(!owner->file)memset(owner,0,sizeof *owner);
}
int ssx3_native_music_config_file_close(struct ssx3_native_music_config_file *owner)
{
 if(!owner)return 0;
 if(owner->file&&!ssx3_scene_sync_close(owner->channel,owner->priority,&owner->file,&owner->result))return 0;
 free(owner->bytes);memset(owner,0,sizeof *owner);return 1;
}
