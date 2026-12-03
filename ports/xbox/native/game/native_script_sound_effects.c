#include "native_script_sound_effects.h"
#include "native_audio_voice_pool.h"
#include "native_audio_bank_notify.h"
#include "native_ui_file.h"
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
int ssx3_script_sound_effects_open(struct ssx3_script_sound_effects *owner,struct ssx3_script_sound_registry *banks,struct ssx3_audio_voice_pool *voices,struct ssx3_audio_bank_notifications *notifications,size_t count,int *error)
{
 if(!owner||owner->banks||owner->states||!banks||!banks->actor||!voices||!notifications||voices->actor!=banks->actor||notifications->actor!=banks->actor||!error)return 0;*error=0;
 if(count>SIZE_MAX/sizeof *owner->states){*error=EOVERFLOW;return 0;}
 struct ssx3_script_sound_effect *states=count?calloc(count,sizeof *states):NULL;
 if(count&&!states){*error=ENOMEM;return 0;}
 for(size_t i=0;i<count;i++){states[i].bank_slot=-1;states[i].owner_token=-1;}
 owner->banks=banks;owner->voices=voices;owner->notifications=notifications;owner->states=states;owner->count=count;return 1;
}
int ssx3_script_sound_effects_reset(struct ssx3_script_sound_effects *owner,size_t id,int *error)
{
 if(!owner||!owner->banks||!error)return 0;*error=0;if(id>=owner->count){*error=EINVAL;return 0;}
 if(owner->operations==SIZE_MAX){*error=EOVERFLOW;return 0;}++owner->operations;
 struct ssx3_script_sound_effect *effect=&owner->states[id];if(effect->file_operation){*error=EBUSY;--owner->operations;return 0;}effect->file_operation=1;effect->state=0;
 if(effect->bank_slot!=-1){
  struct ssx3_audio_bank_remove_result result=ssx3_audio_bank_remove(owner->banks,owner->voices,owner->notifications,effect->bank_slot);
  if(result.committed||result.absent)effect->bank_slot=-1;
  if(result.native_error){*error=result.native_error;effect->file_operation=0;--owner->operations;return 0;}
  if(!result.committed&&!result.absent){*error=EBUSY;effect->file_operation=0;--owner->operations;return 0;}
 }
 effect->source=NULL;effect->source_size=0;ssx3_native_owned_archive_release(&effect->source_archive);
 if(effect->file){if(!ssx3_ui_file_close(effect->file,effect->file_channel,effect->file_priority)){*error=effect->file->result.native_error?effect->file->result.native_error:EIO;effect->file_operation=0;--owner->operations;return 0;}
  free(effect->file);effect->file=NULL;effect->file_channel=NULL;}
 free(effect->file_name);effect->file_name=NULL;effect->file_operation=0;--owner->operations;return 1;
}
int ssx3_script_sound_effects_attach_file(struct ssx3_script_sound_effects *owner,size_t id,const char *path,struct ssx3_native_file_channel *channel,int priority,int *loaded,int *error)
{
 if(!owner||!owner->banks||id>=owner->count||!path||!channel||!loaded||!error)return 0;*error=0;*loaded=0;
 struct ssx3_script_sound_effect *effect=&owner->states[id];
 if(effect->file_operation){*error=EBUSY;return 0;}
 if(effect->state==1&&effect->file_name&&!strcmp(effect->file_name,path)){*loaded=1;return 1;}
 if(!ssx3_script_sound_effects_reset(owner,id,error))return 0;
 /* FD7D0 resets the circular list after the addressed entry. */
 for(struct ssx3_script_sound_effect *p=effect->next;p&&p!=effect;p=p->next){
  uintptr_t a=(uintptr_t)p,b=(uintptr_t)owner->states;
  if(a<b||a-b>=owner->count*sizeof *p||(a-b)%sizeof *p){*error=EFAULT;return 0;}
  if(!ssx3_script_sound_effects_reset(owner,(size_t)((a-b)/sizeof *p),error))return 0;
 }
 size_t n=strlen(path);if(n==SIZE_MAX){*error=EOVERFLOW;return 0;}
 effect->file_channel=channel;effect->file_priority=priority;
 effect->file_name=malloc(n+1);effect->file=calloc(1,sizeof *effect->file);
 if(!effect->file_name||!effect->file){*error=ENOMEM;return 0;}
 memcpy(effect->file_name,path,n+1);effect->file_operation=1;
 /* Refuse an incomplete native read before admitting its bytes as a bank. */
 if(!ssx3_ui_lui_file_load(effect->file,channel,path,priority)){
  int absent=effect->file->result.status==SSX3_NATIVE_FILE_NOT_FOUND&&!effect->file->result.native_error;
  *error=effect->file->result.native_error?effect->file->result.native_error:EIO;effect->file_operation=0;
  if(absent){if(!ssx3_script_sound_effects_reset(owner,id,error))return 0;*error=0;return 1;}return 0;
 }
 if(!effect->file->bytes){*error=EIO;effect->file_operation=0;return 0;}
 int lock=ssx3_native_audio_actor_lock(owner->banks->actor);if(lock){*error=lock;effect->file_operation=0;return 0;}
 int32_t slot=-1;int failure=0;
 owner->shutdown_removal_installed=1; /* 18DFF0 installs before slot search. */
 int committed=ssx3_script_sound_registry_register_file(owner->banks,&effect->file->bytes,effect->file->size,&slot,&failure);
 if(committed){effect->file->size=0;effect->bank_slot=slot;effect->state=1;}
 int unlock=ssx3_native_audio_actor_unlock(owner->banks->actor);effect->file_operation=0;
 if(!committed){*error=failure?failure:EIO;return 0;}*loaded=1;if(unlock){*error=unlock;return 0;}return 1;
}
int ssx3_script_sound_effects_attach(struct ssx3_script_sound_effects *owner,size_t id,struct ssx3_native_owned_archive *archive,const struct ssx3_native_archive_node *node,int *error)
{
 if(!owner||!owner->banks||!archive||!node||!error)return 0;*error=0;
 if(id>=owner->count||node->size>UINT32_MAX){*error=EINVAL;return 0;}
 if(owner->operations==SIZE_MAX){*error=EOVERFLOW;return 0;}
 int e=ssx3_native_owned_archive_retain(archive);if(e){*error=e;return 0;}++owner->operations;
 struct ssx3_script_sound_effect *effect=&owner->states[id];
 if(!ssx3_script_sound_effects_reset(owner,id,error)){--owner->operations;ssx3_native_owned_archive_release(&archive);return 0;}
 effect->source=node;effect->source_size=(uint32_t)node->size;effect->source_archive=archive;
 int lock=ssx3_native_audio_actor_lock(owner->banks->actor);
 if(lock){*error=lock;--owner->operations;return 0;}
 /* 18DFF0 publishes shutdown before scanning slots under the audio actor. */
 owner->shutdown_removal_installed=1;
 int registered=ssx3_script_sound_registry_register(owner->banks,archive,node,&effect->bank_slot,error);
 if(registered)effect->state=1;
 int unlock=ssx3_native_audio_actor_unlock(owner->banks->actor);
 --owner->operations;if(!registered)return 0;if(unlock){*error=unlock;return 0;}return 1;
}
int ssx3_script_sound_effects_audio_shutdown(struct ssx3_script_sound_effects *owner,int *error)
{
 if(!owner||!owner->banks||!error)return 0;*error=0;if(!owner->shutdown_removal_installed)return 1;
 if(owner->operations==SIZE_MAX){*error=EOVERFLOW;return 0;}++owner->operations;
 struct ssx3_audio_bank_remove_result result=ssx3_audio_bank_remove(owner->banks,owner->voices,owner->notifications,-1);
 --owner->operations;if(result.native_error){*error=result.native_error;return 0;}return 1;
}
/* FD940 with a zero provider size: preserve the source-owned fixed buffer. */
int ssx3_script_sound_effects_prepare_mode1(struct ssx3_script_sound_effects *o,size_t id,size_t size)
{
 if(!o||!o->states||id>=o->count||!size||size>SIZE_MAX-sizeof(struct ssx3_sound_effect_buffer))return EINVAL;
 struct ssx3_script_sound_effect *e=&o->states[id];
 if(e->mode||e->mode1_buffer||e->state||e->bank_slot!=-1||e->next||e->previous||e->file_operation||e->file||e->source_archive)return EBUSY;
 e->mode=1;
 struct ssx3_sound_effect_buffer *b=malloc(sizeof *b+size);if(!b)return ENOMEM;
 atomic_init(&b->references,1);b->size=size;e->mode1_buffer=b;return 0;
}
/* FD9C0: reset and release the fixed allocation without unlinking the entry. */
int ssx3_script_sound_effects_release_mode1(struct ssx3_script_sound_effects *o,size_t id,int *error)
{
 if(!o||!error||id>=o->count)return 0;
 if(!ssx3_script_sound_effects_reset(o,id,error))return 0;
 struct ssx3_script_sound_effect *e=&o->states[id];
 if(e->mode==1){ssx3_sound_effect_buffer_release(&e->mode1_buffer);e->mode=0;}
 else if(e->mode){*error=ENOTSUP;return 0;}
 return 1;
}
int ssx3_script_sound_effects_destroy_entry(struct ssx3_script_sound_effects *owner,size_t id,int *error)
{
 if(!owner||id>=owner->count||!error)return 0;
 if(!ssx3_script_sound_effects_reset(owner,id,error))return 0;
 struct ssx3_script_sound_effect *effect=&owner->states[id];
 /* FD580 unlinks the actual circular list after the bank callback. */
 if(effect->next){
  if(!effect->previous){*error=EINVAL;return 0;}
  struct ssx3_script_sound_effect *next=effect->next,*previous=effect->previous;
  if(next==previous){next->previous=NULL;next->next=NULL;}
  else {next->previous=previous;previous->next=next;}
  effect->next=effect->previous=NULL;effect->owner_token=-1;
  /* FD580 clears a linked child's copied allocation fields without freeing
   * its shared owner. The native child drops only its own reference. */
  ssx3_sound_effect_buffer_release(&effect->mode1_buffer);effect->mode=0;
 }
 /* FD9C0 resets the bank before releasing the real mode-1 allocation. */
 if(effect->mode==1){ssx3_sound_effect_buffer_release(&effect->mode1_buffer);effect->mode=0;}
 else if(effect->mode){*error=ENOTSUP;return 0;}
 *error=0;return 1;
}
int ssx3_script_sound_effects_close(struct ssx3_script_sound_effects *owner,int *error)
{
 if(!owner||!owner->banks||!error)return 0;*error=0;
 if(owner->operations){*error=EBUSY;return 0;}
 for(size_t i=0;i<owner->count;i++)if(owner->states[i].bank_slot!=-1||owner->states[i].source||owner->states[i].source_archive||owner->states[i].file||owner->states[i].file_name||owner->states[i].file_operation||owner->states[i].mode1_buffer||owner->states[i].mode||owner->states[i].next||owner->states[i].previous){*error=EBUSY;return 0;}
 free(owner->states);memset(owner,0,sizeof *owner);return 1;
}
