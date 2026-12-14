#include "scripts/sound/script_sound_resources.h"
#include "audio/process/sound_process.h"
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
int ssx3_script_sound_resources_open(struct ssx3_script_sound_resources *owner,struct ssx3_native_sound_process *sound,int32_t first,size_t count,int *error)
{
 if(!owner||owner->sound||owner->entries||!sound||!error)return 0;*error=0;
 if(first<0||count>SIZE_MAX/sizeof *owner->entries||count>(size_t)INT32_MAX||(int64_t)first+(int64_t)count>(int64_t)INT32_MAX+1){*error=EOVERFLOW;return 0;}
 struct ssx3_script_sound_resource *entries=count?calloc(count,sizeof *entries):NULL;
 if(count&&!entries){*error=ENOMEM;return 0;}
 for(size_t i=0;i<count;i++){entries[i].effect_id=(int32_t)((int64_t)first+(int64_t)i);entries[i].source_key=-1;}
 owner->sound=sound;owner->entries=entries;owner->count=count;return 1;
}
int ssx3_script_sound_resources_publish(struct ssx3_script_sound_resources *owner,int32_t key,struct ssx3_native_owned_archive *archive,const struct ssx3_native_archive_node *node,int32_t *effect_id,int *error)
{
 if(!owner||!owner->sound||!archive||!node||!effect_id||!error)return 0;*error=0;
 if(owner->closing||owner->sound->retiring||(owner->sound->published&&owner->sound->published->source_stopped)){*error=EBUSY;return 0;}
 struct ssx3_script_sound_resource *entry=NULL,*free_entry=NULL;
 for(size_t i=0;i<owner->count;i++){
  struct ssx3_script_sound_resource *current=&owner->entries[i];
  if(current->archive&&current->source_key==key){entry=current;break;}
  if(!current->archive&&!free_entry)free_entry=current;
 }
 if(entry){if(entry->ready){*effect_id=entry->effect_id;return 1;}
  if(entry->error){*error=entry->error;return 0;}
  if(entry->archive!=archive||entry->node!=node||entry->reset_done){*error=EBUSY;return 0;}
 }else {if(!free_entry){*error=ENOSPC;return 0;}entry=free_entry;}
 if(owner->operations==SIZE_MAX||owner->sound->script_operations==UINT_MAX){*error=EOVERFLOW;return 0;}
 if(!entry->archive){int e=ssx3_native_owned_archive_retain(archive);if(e){*error=e;return 0;}
  entry->archive=archive;entry->node=node;entry->source_key=key;}
 ++owner->operations;++owner->sound->script_operations;
 /* F6C40 performs FD390 only here, after reserving the entry. */
 struct ssx3_native_sound_context *sound=owner->sound->published;
 if(!sound){*error=EFAULT;--owner->sound->script_operations;--owner->operations;return 0;}
 if(entry->effect_id<0||(size_t)entry->effect_id>=sound->inherited.effects.count){entry->error=EINVAL;*error=EINVAL;--owner->sound->script_operations;--owner->operations;return 0;}
 entry->attach_started=1;
 int attached=ssx3_script_sound_effects_attach(&sound->inherited.effects,(size_t)entry->effect_id,archive,node,error);
 if(attached&&entry->archive==archive&&entry->node==node&&entry->source_key==key)entry->ready=1;
 int32_t id=entry->effect_id;--owner->sound->script_operations;--owner->operations;
 if(!attached){struct ssx3_script_sound_effect *effect=&sound->inherited.effects.states[id];
  if(effect->publish_error)entry->error=effect->publish_error;
  else if(*error!=EBUSY&&*error!=EAGAIN)entry->error=*error?*error:EIO;
  return 0;}*effect_id=id;return 1;
}
int ssx3_script_sound_resources_remove_error(const struct ssx3_script_sound_resources *owner,int32_t key)
{
 if(!owner)return 0;
 for(size_t i=0;i<owner->count;i++)if(owner->entries[i].archive&&owner->entries[i].source_key==key)return owner->entries[i].retire_error;
 return 0;
}
int ssx3_script_sound_resources_remove_continue(struct ssx3_script_sound_resources *owner,int32_t key,int *done)
{
 if(!done)return EINVAL;*done=0;
 if(!owner||!owner->sound)return EINVAL;
 if(owner->sound->retiring||(owner->sound->published&&owner->sound->published->source_stopped))return EBUSY;
 for(size_t i=0;i<owner->count;i++){
  struct ssx3_script_sound_resource *entry=&owner->entries[i];
  if(!entry->archive||entry->source_key!=key)continue;
  if(entry->scope_users)return EBUSY;
  if(owner->operations==SIZE_MAX||owner->sound->script_operations==UINT_MAX)return EOVERFLOW;
  ++owner->operations;++owner->sound->script_operations;int error=0;
  if(entry->attach_started&&!entry->reset_done){
   struct ssx3_native_sound_context *sound=owner->sound->published;
   if(!sound){--owner->sound->script_operations;--owner->operations;return EFAULT;}
   int reset=0;error=ssx3_script_sound_effects_reset_continue(&sound->inherited.effects,(size_t)entry->effect_id,&reset);
   int first=sound->inherited.effects.states[entry->effect_id].reset_error;
   if(first&&!entry->retire_error)entry->retire_error=first;
   if(!reset){--owner->sound->script_operations;--owner->operations;return error?error:EBUSY;}
   if(error&&!entry->retire_error)entry->retire_error=error;entry->reset_done=1;
  }
  error=entry->retire_error;ssx3_native_owned_archive_release(&entry->archive);
  entry->node=NULL;entry->source_key=-1;entry->ready=entry->attach_started=entry->reset_done=0;entry->error=entry->retire_error=0;
  --owner->sound->script_operations;--owner->operations;*done=1;return error;
 }
 *done=1;return 0;
}
int ssx3_script_sound_resources_remove(struct ssx3_script_sound_resources *owner,int32_t key,int *error)
{
 if(!error)return 0;int done=0;*error=ssx3_script_sound_resources_remove_continue(owner,key,&done);return done&&!*error;
}
int ssx3_script_sound_resources_close_continue(struct ssx3_script_sound_resources *owner,int *done)
{
 if(!done)return EINVAL;*done=0;
 if(!owner||!owner->sound)return EINVAL;
 if(owner->operations)return EBUSY;owner->closing=1;
 for(size_t i=0;i<owner->count;i++)if(owner->entries[i].archive){int removed=0;
  int error=ssx3_script_sound_resources_remove_continue(owner,owner->entries[i].source_key,&removed);
  if(owner->entries[i].retire_error&&!owner->close_error)owner->close_error=owner->entries[i].retire_error;
  if(!removed)return error?error:EBUSY;if(error&&!owner->close_error)owner->close_error=error;
 }
 int error=owner->close_error;free(owner->entries);memset(owner,0,sizeof *owner);*done=1;return error;
}
int ssx3_script_sound_resources_close(struct ssx3_script_sound_resources *owner,int *error)
{
 if(!error)return 0;int done=0;*error=ssx3_script_sound_resources_close_continue(owner,&done);return done&&!*error;
}
