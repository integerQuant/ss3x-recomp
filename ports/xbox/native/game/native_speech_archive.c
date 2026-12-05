#include "native_speech_archive.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static uint32_t be32(const unsigned char *p)
{return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static unsigned fold(unsigned char c)
{return c>='A'&&c<='Z'?c+('a'-'A'):c;}
static int same_name(const char *left,const char *right)
{
 while(*left&&*right){if(fold((unsigned char)*left)!=fold((unsigned char)*right))return 0;++left;++right;}
 return !*left&&!*right;
}
int ssx3_speech_archive_open(struct ssx3_speech_archive *owner,struct ssx3_native_file_channel *files,const char *path,int priority)
{
 if(!owner||!files||!path||owner->channel)return EINVAL;
 owner->channel=files;owner->priority=priority;
 if(!ssx3_ui_lui_file_load(&owner->file,files,path,priority))
  return owner->file.result.native_error?owner->file.result.native_error:
   owner->file.result.status==SSX3_NATIVE_FILE_NOT_FOUND?ENOENT:EIO;
 if(!owner->file.bytes||owner->file.size<16)return EINVAL;
 const unsigned char *bytes=owner->file.bytes;
 /* The authenticated BIGF and BIG4 directories use four-byte BE spans.
  * Other original BIG variants remain unadmitted until their actual input. */
 if(memcmp(bytes,"BIGF",4)&&memcmp(bytes,"BIG4",4))return ENOTSUP;
 uint32_t count=be32(bytes+8),extent=be32(bytes+12);
 if(extent<16||extent>owner->file.size||count>(extent-16)/9)return EINVAL;
 struct ssx3_speech_archive_entry *entries=calloc(count?count:1,sizeof *entries);
 if(!entries)return ENOMEM;owner->entries=entries;
 size_t cursor=16;
 for(uint32_t i=0;i<count;i++){
  if(cursor>extent||extent-cursor<9)return EINVAL;
  uint32_t offset=be32(bytes+cursor),size=be32(bytes+cursor+4);cursor+=8;
  const unsigned char *end=memchr(bytes+cursor,0,extent-cursor);if(!end)return EINVAL;
  size_t n=(size_t)(end-(bytes+cursor));if(!n)return EINVAL;
  for(size_t j=0;j<n;j++)if(bytes[cursor+j]&0x80)return ENOTSUP;
  if(offset>owner->file.size||size>owner->file.size-offset)return EINVAL;
  entries[i].name=malloc(n+1);if(!entries[i].name)return ENOMEM;
  memcpy(entries[i].name,bytes+cursor,n+1);entries[i].offset=offset;entries[i].size=size;
  owner->count=i+1;cursor+=n+1;
 }
 return 0;
}
const struct ssx3_speech_archive_entry *ssx3_speech_archive_find(const struct ssx3_speech_archive *owner,const char *name,int *error)
{
 if(error)*error=0;if(!owner||!name||!error||!owner->entries){if(error)*error=EINVAL;return NULL;}
 for(const unsigned char *p=(const unsigned char *)name;*p;p++)if(*p&0x80){*error=ENOTSUP;return NULL;}
 for(size_t i=0;i<owner->count;i++)if(same_name(owner->entries[i].name,name))return &owner->entries[i];
 return NULL;
}
int ssx3_speech_archive_close_continue(struct ssx3_speech_archive *owner,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!owner)return EINVAL;
 if(!owner->channel){out->completed=1;return 0;}
 if(owner->file.read_result.native_error&&!owner->close_out.operation_error)owner->close_out.operation_error=owner->file.read_result.native_error;
 if(owner->file.cleanup_error&&!owner->close_out.cleanup_error)owner->close_out.cleanup_error=owner->file.cleanup_error;
 *out=owner->close_out;if(owner->event_uses||owner->bank_uses)return EBUSY;
 int done=ssx3_ui_file_close(&owner->file,owner->channel,owner->priority);
 if(owner->file.cleanup_error&&!owner->close_out.cleanup_error)owner->close_out.cleanup_error=owner->file.cleanup_error;
 if(!done){*out=owner->close_out;return owner->file.result.native_error?owner->file.result.native_error:EIO;}
 *out=owner->close_out;out->completed=1;
 for(size_t i=0;i<owner->count;i++)free(owner->entries[i].name);
 free(owner->entries);memset(owner,0,sizeof *owner);return out->cleanup_error;
}
int ssx3_speech_archive_close(struct ssx3_speech_archive *owner)
{
 if(!owner||!owner->channel)return EINVAL;struct ssx3_sound_cancel_outcome out={0};return ssx3_speech_archive_close_continue(owner,&out);
}
