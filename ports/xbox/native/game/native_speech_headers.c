#include "native_speech_headers.h"
#include "native_speech_events.h"
#include "native_speech_banks.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
int ssx3_speech_headers_open(struct ssx3_speech_headers *owner,struct ssx3_native_file_channel *files,const char *path,const char *base,int priority,struct ssx3_speech_events *events,struct ssx3_speech_banks *banks,const uint32_t *selector,int32_t token,int primary,int *loaded)
{
 if(!owner||!files||!path||!base||!events||!banks||!loaded||owner->archive.channel)return EINVAL;
 *loaded=0;owner->events=events;owner->banks=banks;owner->owner_token=token;
 int error=ssx3_speech_archive_open(&owner->archive,files,path,priority);if(error)return error;
 /* 107440 names the event entry as base + eventdat\\events.evt and
  * 1772B0 receives the component after an optional archive separator. */
 const struct ssx3_speech_archive_entry *event=NULL;
 if(primary){static const char suffix[]="eventdat\\events.evt";size_t n=strlen(base);
 if(n>SIZE_MAX-sizeof suffix)return EOVERFLOW;
 char *event_name=malloc(n+sizeof suffix);if(!event_name)return ENOMEM;
 memcpy(event_name,base,n);memcpy(event_name+n,suffix,sizeof suffix);
 const char *lookup=strchr(event_name,'|');lookup=lookup?lookup+1:event_name;
 int lookup_error=0;event=ssx3_speech_archive_find(&owner->archive,lookup,&lookup_error);
 if(lookup_error||!event){free(event_name);return lookup_error;}
 int added=0;error=ssx3_speech_events_register(events,&owner->archive,lookup,token,&added);
 free(event_name);if(error)return error;owner->event_added=added;}
 if(owner->archive.count>SIZE_MAX/sizeof *owner->bindings)return EOVERFLOW;
 owner->bindings=calloc(owner->archive.count?owner->archive.count:1,sizeof *owner->bindings);
 if(!owner->bindings)return ENOMEM;owner->binding_capacity=owner->archive.count;
 for(size_t i=0;i<owner->archive.count;i++){
  const struct ssx3_speech_archive_entry *entry=&owner->archive.entries[i];if(entry==event)continue;
  size_t length=strlen(entry->name);if(length<4)return EINVAL;
  /*1075AA uses "|" for language headers. Primary headers keep the
   * selector through the first bar of base (or no prefix without a bar).
   *107613..106C9E stores that prefix plus the WHOLE entry path, without
   * its extension. The separate basename pointer is not the playback name. */
  const char *bar=strchr(base,'|');
  size_t prefix_length=primary?(bar?(size_t)(bar-base)+1:0):1;
  size_t end=length-4;
  if(end>SIZE_MAX-prefix_length-1)return EOVERFLOW;
  size_t name_length=prefix_length+end;
  struct ssx3_speech_header_binding *binding=&owner->bindings[owner->binding_count];
  binding->name=malloc(name_length+1);if(!binding->name)return ENOMEM;
  if(primary)memcpy(binding->name,base,prefix_length);
  else binding->name[0]='|';
  memcpy(binding->name+prefix_length,entry->name,end);binding->name[name_length]=0;
  binding->game_slot=-1;++owner->binding_count;
  if(!selector)return EINVAL;error=ssx3_speech_banks_add_archive(banks,&owner->archive,entry,*selector,&binding->game_slot);if(error)return error;
 }
 owner->loaded=1;*loaded=1;return 0;
}
int ssx3_speech_headers_retire_banks(struct ssx3_speech_headers *owner)
{
 if(!owner)return EINVAL;
 while(owner->retire_cursor<owner->binding_count){
  struct ssx3_speech_header_binding *binding=&owner->bindings[owner->retire_cursor];
  if(binding->game_slot>=0){int error=ssx3_speech_banks_remove(owner->banks,binding->game_slot);if(error)return error;binding->game_slot=-1;}
  free(binding->name);binding->name=NULL;++owner->retire_cursor;
 }
 return 0;
}
int ssx3_speech_headers_close_continue(struct ssx3_speech_headers *owner,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!owner)return EINVAL;
 *out=owner->close_out;if(owner->retire_cursor!=owner->binding_count)return EBUSY;
 if(owner->archive.channel){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_speech_archive_close_continue(&owner->archive,&child);
  if(child.operation_error&&!owner->close_out.operation_error)owner->close_out.operation_error=child.operation_error;
  if(child.cleanup_error&&!owner->close_out.cleanup_error)owner->close_out.cleanup_error=child.cleanup_error;
  if(!child.completed){*out=owner->close_out;return e?e:EBUSY;}
 }
 *out=owner->close_out;out->completed=1;free(owner->bindings);memset(owner,0,sizeof *owner);return out->cleanup_error;
}
int ssx3_speech_headers_close(struct ssx3_speech_headers *owner)
{struct ssx3_sound_cancel_outcome out={0};return ssx3_speech_headers_close_continue(owner,&out);}
