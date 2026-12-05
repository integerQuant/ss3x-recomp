#include "native_world_audio_crowd.h"
#include "native_audio_config_parser.h"
#include "native_music_voice.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

static int file_error(const struct ssx3_ui_file *file)
{return file->result.native_error?file->result.native_error:EIO;}
/* 18F190 admits MIDx at +4 and MD at +8. 18ED00 consumes
 * delay/status/data and note, controller and bend operations consume one
 * additional byte. Decode those instruction boundaries once at admission. */
static int cue_event_width(unsigned char status)
{
 unsigned kind=status&0xf0;
 return kind==0x80||kind==0x90||kind==0xb0||kind==0xe0?4:3;
}
static int decode_cue(struct ssx3_world_crowd_cue *cue)
{
 const unsigned char *bytes=cue->input.bytes;size_t size=cue->input.size,at=0;
 if(size>=2&&bytes[0]=='M'&&bytes[1]=='D'){if(size<8)return EINVAL;at=8;}
 else if(size>=4&&!memcmp(bytes,"MIDx",4))at=4;
 size_t begin=at,count=0;int ended=0;
 while(size-at>=3){unsigned char status=bytes[at+1],data=bytes[at+2];
  size_t width=(size_t)cue_event_width(status);if(size-at<width)return EINVAL;
  /*193550's reconstructed pan table covers the genuine seven-bit cue
   * domain. Refuse an unsupported index once at decode, never mask it. */
  if((status&0xf0)==0xb0&&data==10&&bytes[at+3]>127)return ENOTSUP;
  at+=width;++count;if((status&0xf0)==0xf0&&data==0x2f){ended=1;break;}}
 if(!ended||count>SIZE_MAX/sizeof *cue->events)return EINVAL;
 cue->events=malloc(count*sizeof *cue->events);if(!cue->events)return ENOMEM;
 cue->event_count=count;at=begin;
 for(size_t i=0;i<count;i++){
  struct ssx3_world_crowd_event *event=&cue->events[i];
  event->delay=bytes[at];event->kind=bytes[at+1]&0xf0;event->channel=bytes[at+1]&0x0f;event->data=bytes[at+2];
  event->has_extra=cue_event_width(bytes[at+1])==4;
  event->extra=event->has_extra?bytes[at+3]:0;at+=event->has_extra?4:3;
 }
 return 0;
}
static int parse_section(struct ssx3_world_crowd_config *owner,const char *name)
{
 struct ssx3_audio_config_parser p={(const char *)owner->input.bytes,(const char *)owner->input.bytes+owner->input.size};
 const char *section,*key;size_t section_length,key_length;int status;
 while((status=ssx3_audio_config_section(&p,&section,&section_length))>0){
  if(!ssx3_audio_config_equal(section,section_length,name))continue;
  while(ssx3_audio_config_token(&p,&key,&key_length)){
   for(unsigned profile=0;profile<3;profile++){
    static const char *cue_names[3]={"TRICK","FALL","ANTICIPATE"};char label[24];int matched=0;
    for(unsigned kind=0;kind<3;kind++){
     snprintf(label,sizeof label,"%s%u",cue_names[kind],profile+1);
     if(!ssx3_audio_config_equal(key,key_length,label))continue;
     char path[1024];int error=ssx3_audio_config_quoted(&p,path,sizeof path);if(error)return error;
     struct ssx3_world_crowd_profile *v=&owner->profiles[profile];
     if(v->cue_count[kind]<5){struct ssx3_world_crowd_cue *entry=&v->cues[kind][v->cue_count[kind]];
      struct ssx3_ui_file *cue=&entry->input;
      if(!ssx3_ui_raw_file_load(cue,owner->files,path,owner->priority)){
       if(cue->result.status!=SSX3_NATIVE_FILE_NOT_FOUND||cue->result.native_error)return file_error(cue);
       if((cue->bytes||cue->file)&&!ssx3_ui_file_close(cue,owner->files,owner->priority))return file_error(cue);
      }else {
       if(!cue->read_completed||cue->read_result.status!=SSX3_NATIVE_FILE_OK||cue->read_result.native_error||cue->read_result.transferred!=cue->size)return file_error(cue);
       int decode=decode_cue(entry);if(decode)return decode;
       if(!ssx3_ui_file_close(cue,owner->files,owner->priority))return file_error(cue);
       ++v->cue_count[kind];
      }
     }
     matched=1;break;
    }
    if(matched)break;
    static const char *number_names[3]={"ATTACK","DECAY","MAXBEND"};
    for(unsigned i=0;i<3;i++){
     snprintf(label,sizeof label,"%s%u",number_names[i],profile+1);
     if(!ssx3_audio_config_equal(key,key_length,label))continue;
     float *value=i==0?&owner->profiles[profile].attack:i==1?&owner->profiles[profile].decay:&owner->profiles[profile].max_bend;
     int error=ssx3_audio_config_float_value(&p,value);if(error)return error;matched=1;break;
    }
    if(matched)break;
   }
  }
  return 0;
 }
 return status<0?EINVAL:0;
}
static int crowd_open(struct ssx3_world_crowd_config *owner,struct ssx3_native_file_channel *files,int priority,const char *track_section,struct ssx3_audio_channel_actor *actor)
{
 if(!owner||!files||!track_section||!actor)return EINVAL;
 int error=ssx3_native_audio_actor_lock(actor);if(error)return error;
 if(owner->initialized||owner->closing||(owner->actor&&owner->actor!=actor)){
  ssx3_native_audio_actor_unlock(actor);return EBUSY;
 }
 owner->actor=actor;owner->files=files;owner->priority=priority;owner->initialized=1;
 error=ssx3_native_audio_actor_unlock(actor);if(error)return error;
 if(!ssx3_ui_raw_file_load(&owner->input,files,"data/config/crowd.inf",priority))return file_error(&owner->input);
 if(!owner->input.read_completed||owner->input.read_result.status!=SSX3_NATIVE_FILE_OK||owner->input.read_result.native_error||owner->input.read_result.transferred!=owner->input.size)return file_error(&owner->input);
 error=parse_section(owner,"GLOBAL");if(error)return error;
 error=parse_section(owner,track_section);if(error)return error;
 error=ssx3_native_audio_actor_lock(actor);if(error)return error;
 if(owner->closing)error=EBUSY;else owner->complete=1;
 int unlock=ssx3_native_audio_actor_unlock(actor);return error?error:unlock;
}
int ssx3_world_crowd_open(struct ssx3_world_crowd_config *owner,struct ssx3_native_file_channel *files,int priority,const char *track_section,struct ssx3_audio_channel_actor *actor)
{
 int initialized=owner?owner->initialized:0;int e=crowd_open(owner,files,priority,track_section,actor);
 if(owner&&!initialized&&owner->initialized&&e&&!owner->operation_error)owner->operation_error=e;return e;
}
int ssx3_world_crowd_retain(struct ssx3_world_crowd_config *owner)
{
 if(!owner||owner->closing||!owner->complete||owner->readers==SIZE_MAX)return 0;
 ++owner->readers;return 1;
}
int ssx3_world_crowd_release(struct ssx3_world_crowd_config *owner)
{if(!owner||!owner->readers)return EINVAL;--owner->readers;return 0;}
int ssx3_world_crowd_close_continue(struct ssx3_world_crowd_config *owner,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!owner)return EINVAL;
 *out=owner->close_out;
 struct ssx3_audio_channel_actor *actor=owner->actor;
 if(!actor){if(owner->initialized)return EINVAL;out->completed=1;return out->cleanup_error;}
 int error=ssx3_native_audio_actor_lock(actor);if(error)return error;
 if(!owner->initialized){out->completed=1;int unlock=ssx3_native_audio_actor_unlock(actor);out->cleanup_error=unlock;return unlock;}
 if(!owner->closing){owner->closing=1;owner->close_out.operation_error=owner->operation_error;}
 int busy=owner->readers!=0;
 int unlock=ssx3_native_audio_actor_unlock(actor);
 if(unlock&&!owner->close_out.cleanup_error)owner->close_out.cleanup_error=unlock;
 if(unlock||busy){*out=owner->close_out;return unlock?unlock:EBUSY;}
 while(owner->close_cursor<45){
  unsigned index=owner->close_cursor;struct ssx3_world_crowd_cue *entry=&owner->profiles[index/15].cues[(index%15)/5][index%5];
  struct ssx3_ui_file *file=&entry->input;int consumed=1;
  if(file->bytes||file->file)consumed=ssx3_ui_file_close(file,owner->files,owner->priority);
  if(file->cleanup_error&&!owner->close_out.cleanup_error)owner->close_out.cleanup_error=file->cleanup_error;
  if(!consumed){*out=owner->close_out;return file_error(file);}
  free(entry->events);entry->events=NULL;entry->event_count=0;++owner->close_cursor;
 }
 if(owner->close_cursor==45){
  int consumed=1;if(owner->input.bytes||owner->input.file)consumed=ssx3_ui_file_close(&owner->input,owner->files,owner->priority);
  if(owner->input.cleanup_error&&!owner->close_out.cleanup_error)owner->close_out.cleanup_error=owner->input.cleanup_error;
  if(!consumed){*out=owner->close_out;return file_error(&owner->input);}owner->close_cursor=46;
 }
 error=ssx3_native_audio_actor_lock(actor);if(error){*out=owner->close_out;return error;}
 *out=owner->close_out;out->completed=1;memset(owner,0,sizeof *owner);owner->actor=actor;
 unlock=ssx3_native_audio_actor_unlock(actor);if(unlock&&!out->cleanup_error)out->cleanup_error=unlock;return out->cleanup_error;
}
int ssx3_world_crowd_close(struct ssx3_world_crowd_config *owner)
{struct ssx3_sound_cancel_outcome out={0};return ssx3_world_crowd_close_continue(owner,&out);}
