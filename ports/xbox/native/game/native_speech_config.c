#include "native_speech_config.h"
#include "native_audio_config_parser.h"
#include "native_sound_streams.h"
#include "native_speech_banks.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/* 101E60 on the speech configuration uses the same file owner and scanner as
 * music.inf, but the actual input path is distinct. */
static int read_config(struct ssx3_native_music_config_file *input,struct ssx3_native_file_channel *files,const int *live_priority)
{
 const char *path="data/config/speech.inf";uint32_t size=0;
 input->channel=files;(void)ssx3_native_file_path_info(files,NULL,path,&size,&input->result);
 if(!size){
  if(input->result.native_error)return input->result.native_error;
  return input->result.status==SSX3_NATIVE_FILE_OK||input->result.status==SSX3_NATIVE_FILE_NOT_FOUND||
   input->result.status==SSX3_NATIVE_FILE_IO?ENODATA:EIO;
 }
 int priority=*live_priority;input->priority=priority;
 if(priority<=0||priority>255||size>=(uint32_t)INT32_MAX)return EINVAL;
 input->bytes=malloc((size_t)size+1);if(!input->bytes)return ENOMEM;input->length=size;
 if(!ssx3_scene_sync_config_read(files,path,input->bytes,(size_t)size+1,size,priority,&input->file,&input->result))return input->result.native_error?input->result.native_error:EIO;
 input->bytes[size]=0;char *nul=memchr(input->bytes,0,size);if(nul)input->length=(size_t)(nul-input->bytes);
 return 0;
}
static int path_append(char *out,size_t capacity,const char *base,const char *tail)
{
 size_t a=strlen(base),b=strlen(tail);if(a>=capacity||b>=capacity-a)return ENAMETOOLONG;
 memcpy(out,base,a);memcpy(out+a,tail,b+1);return 0;
}
static int record_retirement(struct ssx3_speech_config *owner,unsigned kind,size_t index)
{
 if(owner->retire_count==SIZE_MAX/sizeof *owner->retire)return EOVERFLOW;
 struct ssx3_speech_retirement *grown=realloc(owner->retire,(owner->retire_count+1)*sizeof *grown);
 if(!grown)return ENOMEM;owner->retire=grown;
 grown[owner->retire_count++]=(struct ssx3_speech_retirement){index,kind};return 0;
}
/* 106BF0 checks the concrete .hdr file first, then owns its whole-file
 * allocation until the corresponding 19F240 bank is retired. */
static int add_standalone(struct ssx3_speech_config *owner,const char *name,const int *priority,const uint32_t *selector)
{
 char path[256];int error=path_append(path,sizeof path,owner->base,name);if(error)return error;
 size_t n=strlen(path);if(n+4>=sizeof path)return ENAMETOOLONG;memcpy(path+n,".hdr",5);
 uint32_t size=0;struct ssx3_native_file_result info={0};
 if(!ssx3_native_file_path_info(owner->files,NULL,path,&size,&info)){
  if(info.status==SSX3_NATIVE_FILE_NOT_FOUND)return 0;
  return info.native_error?info.native_error:EIO;
 }
 if(owner->standalone_count==SIZE_MAX/sizeof *owner->standalone)return EOVERFLOW;
 struct ssx3_speech_standalone_bank *grown=realloc(owner->standalone,(owner->standalone_count+1)*sizeof *grown);
 if(!grown)return ENOMEM;owner->standalone=grown;
 struct ssx3_speech_standalone_bank *bank=&grown[owner->standalone_count++];
 memset(bank,0,sizeof *bank);bank->slot=-1;bank->priority=*priority;
 error=record_retirement(owner,2,owner->standalone_count-1);if(error)return error;
 bank->name=malloc(n+1);if(!bank->name)return ENOMEM;memcpy(bank->name,path,n);bank->name[n]=0;
 if(!ssx3_ui_lui_file_load(&bank->file,owner->files,path,bank->priority))return bank->file.result.native_error?bank->file.result.native_error:EIO;
 if(!selector)return EINVAL;return ssx3_speech_banks_add_file_bytes(owner->banks,bank->file.bytes,bank->file.size,*selector,&bank->slot);
}
static int config_load(struct ssx3_speech_config *owner,struct ssx3_native_file_channel *files,const int *priority,struct ssx3_sound_streams *streams,size_t stream,struct ssx3_speech_events *events,struct ssx3_speech_banks *banks,const uint32_t *selector,int32_t token,int language)
{
 if(!owner||!files||!priority||!streams||!events||!banks||!selector||owner->input.channel)return EINVAL;
 owner->files=files;owner->banks=banks;
 int error=read_config(&owner->input,files,priority);if(error)return error;
 struct ssx3_audio_config_parser parser={owner->input.bytes,owner->input.bytes+owner->input.length};
 const char *name,*key;size_t length,keylen;int found;
 while((found=ssx3_audio_config_section(&parser,&name,&length))>0){
  if(length>=100)return ERANGE;char section[100];memcpy(section,name,length);section[length]=0;
  if(!strstr("CHAR",section)&&!strstr(section,"CHAR"))continue;
  while(ssx3_audio_config_token(&parser,&key,&keylen)){
   if(ssx3_audio_config_equal(key,keylen,"BIGFILE")){
    char path[100];error=ssx3_audio_config_quoted(&parser,path,sizeof path);if(error)return error;
    error=ssx3_sound_streams_set_bigfile(streams,stream,path,priority);if(error)return error;
   }else if(ssx3_audio_config_equal(key,keylen,"BASEPATH")){
    error=ssx3_audio_config_quoted(&parser,owner->base,sizeof owner->base);if(error)return error;
    if(owner->header_count>=4)return ERANGE;char path[256];int loaded=0;
    error=path_append(path,sizeof path,owner->base,"headers.big");if(error)return error;
    error=record_retirement(owner,0,owner->header_count);if(error)return error;
    error=ssx3_speech_headers_open(&owner->headers[owner->header_count][0],files,path,owner->base,*priority,events,banks,selector,token,1,&loaded);
    if(error&&error!=ENOENT)return error;
    if(!loaded){error=ssx3_speech_headers_close(&owner->headers[owner->header_count][0]);if(error)return error;goto finished;}
    if(language){
     error=path_append(path,sizeof path,owner->base,"langhead.big");if(error)return error;
     error=record_retirement(owner,1,owner->header_count);if(error)return error;
     error=ssx3_speech_headers_open(&owner->headers[owner->header_count][1],files,path,owner->base,*priority,events,banks,selector,token,0,&loaded);
     if(error&&error!=ENOENT)return error;
     if(error==ENOENT){error=ssx3_speech_headers_close(&owner->headers[owner->header_count][1]);if(error)return error;}
    }
    ++owner->header_count;
   }else if(ssx3_audio_config_equal(key,keylen,"BANK")){
    char name[100];error=ssx3_audio_config_quoted(&parser,name,sizeof name);if(error)return error;
    error=add_standalone(owner,name,priority,selector);if(error)return error;
   }
  }
  break;
 }
 if(found<0)return EINVAL;
finished:
 ssx3_native_music_config_file_release_bytes(&owner->input);
 return 0;
}
int ssx3_speech_config_load(struct ssx3_speech_config *owner,struct ssx3_native_file_channel *files,const int *priority,struct ssx3_sound_streams *streams,size_t stream,struct ssx3_speech_events *events,struct ssx3_speech_banks *banks,const uint32_t *selector,int32_t token,int language)
{
 if(owner&&owner->close_stage)return EBUSY;
 if(owner&&owner->files)return owner->operation_error?owner->operation_error:EBUSY;
 int fresh=owner&&!owner->files;
 int e=config_load(owner,files,priority,streams,stream,events,banks,selector,token,language);
 if(e&&fresh&&owner->files&&!owner->operation_error)owner->operation_error=e;return e;
}
int ssx3_speech_config_retire_banks(struct ssx3_speech_config *owner)
{
 if(!owner)return EINVAL;
 while(owner->retire_cursor<owner->retire_count){
  struct ssx3_speech_retirement *entry=&owner->retire[owner->retire_cursor];int error=0;
  if(entry->kind==2){struct ssx3_speech_standalone_bank *bank=&owner->standalone[entry->index];
   if(bank->slot>=0){error=ssx3_speech_banks_remove(owner->banks,bank->slot);if(!error)bank->slot=-1;}
  }else error=ssx3_speech_headers_retire_banks(&owner->headers[entry->index][entry->kind]);
  if(error)return error;++owner->retire_cursor;
 }
 return 0;
}
int ssx3_speech_config_close_continue(struct ssx3_speech_config *owner,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!owner)return EINVAL;
 if(!owner->close_stage){owner->close_stage=1;owner->close_index=0;owner->close_out.operation_error=owner->operation_error;}
 *out=owner->close_out;int e=0;
 if(owner->close_stage==1){struct ssx3_sound_cancel_outcome child={0};e=ssx3_native_music_config_file_close_continue(&owner->input,&child);
  if(child.operation_error&&!owner->close_out.operation_error)owner->close_out.operation_error=child.operation_error;
  if(child.cleanup_error&&!owner->close_out.cleanup_error)owner->close_out.cleanup_error=child.cleanup_error;
  if(!child.completed)goto pending;owner->close_stage=2;
 }
 if(owner->close_stage==2){while(owner->close_index<owner->standalone_count){
   struct ssx3_speech_standalone_bank *bank=&owner->standalone[owner->close_index];if(bank->slot>=0){e=EBUSY;goto pending;}
   int done=ssx3_ui_file_close(&bank->file,owner->files,bank->priority);
   if(bank->file.cleanup_error&&!owner->close_out.cleanup_error)owner->close_out.cleanup_error=bank->file.cleanup_error;
   if(!done){e=bank->file.result.native_error?bank->file.result.native_error:EIO;goto pending;}
   free(bank->name);bank->name=NULL;++owner->close_index;
  }owner->close_index=0;owner->close_stage=3;
 }
 if(owner->close_stage==3){while(owner->close_index<8){struct ssx3_sound_cancel_outcome child={0};size_t i=owner->close_index;
   e=ssx3_speech_headers_close_continue(&owner->headers[i/2][i%2],&child);
   if(child.operation_error&&!owner->close_out.operation_error)owner->close_out.operation_error=child.operation_error;
   if(child.cleanup_error&&!owner->close_out.cleanup_error)owner->close_out.cleanup_error=child.cleanup_error;
   if(!child.completed)goto pending;++owner->close_index;
  }owner->close_stage=4;
 }
 if(owner->close_stage!=4){e=EINVAL;goto pending;}
 *out=owner->close_out;out->completed=1;free(owner->standalone);free(owner->retire);memset(owner,0,sizeof *owner);return out->cleanup_error;
pending:
 *out=owner->close_out;return e?e:EBUSY;
}
int ssx3_speech_config_close(struct ssx3_speech_config *owner)
{struct ssx3_sound_cancel_outcome out={0};return ssx3_speech_config_close_continue(owner,&out);}
int ssx3_speech_config_find_bank(const struct ssx3_speech_config *owner,int32_t bank_id,const char **name)
{
 if(!owner||!name||bank_id<0)return EINVAL;*name=NULL;if(owner->close_stage)return EBUSY;
 size_t total=0;
 for(size_t i=0;i<owner->retire_count;i++){const struct ssx3_speech_retirement *entry=&owner->retire[i];
  size_t count=entry->kind==2?1:owner->headers[entry->index][entry->kind].binding_count;
  if(count>SIZE_MAX-total)return EOVERFLOW;total+=count;
 }
 if((size_t)bank_id>=total)return ERANGE;
 size_t index=0;const char *last=NULL;
 for(size_t i=0;i<owner->retire_count;i++){
  const struct ssx3_speech_retirement *entry=&owner->retire[i];
  if(entry->kind==2){const struct ssx3_speech_standalone_bank *bank=&owner->standalone[entry->index];
   if(bank->slot==bank_id){if(index==(size_t)bank_id){*name=bank->name;return 0;}last=bank->name;}++index;
  }else {const struct ssx3_speech_headers *headers=&owner->headers[entry->index][entry->kind];
   for(size_t j=0;j<headers->binding_count;j++,index++)if(headers->bindings[j].game_slot==bank_id){
    if(index==(size_t)bank_id){*name=headers->bindings[j].name;return 0;}last=headers->bindings[j].name;
   }
  }
 }
 *name=last;return 0;
}
