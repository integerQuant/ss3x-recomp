#include "native_animation_assets.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
int ssx3_animation_assets_open(struct ssx3_animation_assets *owner,
 struct ssx3_animation_registry *registry,size_t count,unsigned first)
{
 if(!owner||owner->constructed||owner->entries||owner->registry||count>255||first>255||count>255-first)return 0;
 struct ssx3_animation_asset_entry *entries=count?calloc(count,sizeof *entries):NULL;
 if(count&&!entries)return 0;
 for(size_t i=0;i<count;i++){entries[i].source_key=-1;entries[i].bank_id=(uint8_t)(first+i);}
 owner->registry=registry;owner->entries=entries;owner->count=count;owner->constructed=1;return 1;
}
int ssx3_animation_assets_bind_registry(struct ssx3_animation_assets *owner,
 struct ssx3_animation_registry *registry,int *error)
{
 if(!error)return 0;*error=0;
 if(!owner||!owner->constructed||!registry){*error=EINVAL;return 0;}
 if(owner->registry&&owner->registry!=registry){*error=EBUSY;return 0;}
 int e=ssx3_animation_registry_enter(registry);if(e){*error=e;return 0;}
 owner->registry=registry;
 *error=ssx3_animation_registry_leave(registry);return !*error;
}
static enum ssx3_animation_decode_result ssx3_animation_assets_install_body(struct ssx3_animation_assets *owner,
 int32_t key,const void *bytes,size_t length,uint8_t *bank_id)
{
 if(!owner||!owner->registry||!bank_id||key<0||!bytes||length<4)return SSX3_ANIMATION_DECODE_INVALID;
 struct ssx3_animation_asset_entry *empty=NULL;
 for(size_t i=0;i<owner->count;i++) {
  struct ssx3_animation_asset_entry *entry=&owner->entries[i];
  if(entry->bank&&entry->source_key==key){*bank_id=entry->bank_id;return SSX3_ANIMATION_DECODE_OK;}
  if(!entry->bank&&!empty)empty=entry;
 }
 if(!empty||owner->registry->bank[empty->bank_id])return SSX3_ANIMATION_DECODE_INVALID;
 struct ssx3_animation_bank *bank=calloc(1,sizeof *bank);
 if(!bank)return SSX3_ANIMATION_DECODE_NOMEM;
 /* F3F98 reads a signed slot count from the bank header, independently of
  * F7760's source key. Nonpositive counts take the empty-loop path. */
 const unsigned char *header=bytes;
 uint16_t bits=(uint16_t)((uint16_t)header[2]|((uint16_t)header[3]<<8));
 size_t slots=(bits&0x8000u)?0u:(size_t)bits;
 enum ssx3_animation_decode_result result=ssx3_animation_bank_open(bank,bytes,length,slots);
 if(result!=SSX3_ANIMATION_DECODE_OK){free(bank);return result;}
 size_t present=0;for(size_t i=0;i<bank->clip_count;i++)if(bank->clips[i].name_id)++present;
 uint32_t *indices=present?malloc(present*sizeof *indices):NULL;
 if(present&&!indices){ssx3_animation_bank_close(bank);free(bank);return SSX3_ANIMATION_DECODE_NOMEM;}
 for(size_t i=0,j=0;i<bank->clip_count;i++)if(bank->clips[i].name_id)indices[j++]=(uint32_t)i;
 empty->source_key=key;empty->bank=bank;empty->present_clips=indices;empty->present_count=present;
 owner->registry->bank[empty->bank_id]=bank;*bank_id=empty->bank_id;
 return SSX3_ANIMATION_DECODE_OK;
}
static int ssx3_animation_assets_remove_body(struct ssx3_animation_assets *owner,int32_t key,unsigned *removed)
{
 if(!owner||!owner->registry)return 0;
 for(size_t i=0;i<owner->count;i++) {
  struct ssx3_animation_asset_entry *entry=&owner->entries[i];
   if(!entry->bank||entry->source_key!=key)continue;
   if(entry->scope_users)return 0;
  if(owner->registry->bank[entry->bank_id]!=entry->bank)return 0;
  owner->registry->bank[entry->bank_id]=NULL;
  ssx3_animation_bank_close(entry->bank);free(entry->bank);free(entry->present_clips);
  entry->bank=NULL;entry->present_clips=NULL;entry->present_count=0;entry->source_key=-1;
  *removed=1;
  return 1;
 }
 return 1;
}

enum ssx3_animation_decode_result ssx3_animation_assets_install(struct ssx3_animation_assets *owner,
 int32_t key,const void *bytes,size_t length,struct ssx3_animation_asset_installation *outcome)
{
 if(!outcome)return SSX3_ANIMATION_DECODE_INVALID;
 *outcome=(struct ssx3_animation_asset_installation){.bank_id=255};
 if(!owner){outcome->native_error=EINVAL;return SSX3_ANIMATION_DECODE_INVALID;}
 int error=ssx3_animation_registry_enter(owner->registry);
 if(error){outcome->native_error=error;return SSX3_ANIMATION_DECODE_INVALID;}
 uint8_t bank_id=255;
 enum ssx3_animation_decode_result result=ssx3_animation_assets_install_body(owner,key,bytes,length,&bank_id);
 if(result==SSX3_ANIMATION_DECODE_OK){outcome->committed=1;outcome->bank_id=bank_id;}
 error=ssx3_animation_registry_leave(owner->registry);
 if(error){outcome->native_error=error;return SSX3_ANIMATION_DECODE_INVALID;}
 return result;
}
int ssx3_animation_assets_remove(struct ssx3_animation_assets *owner,int32_t key,
 struct ssx3_animation_asset_removal *outcome)
{
 if(!outcome)return 0;*outcome=(struct ssx3_animation_asset_removal){0};
 if(!owner){outcome->native_error=EINVAL;return 0;}
 int error=ssx3_animation_registry_enter(owner->registry);
 if(error){outcome->native_error=error;return 0;}
  int result=ssx3_animation_assets_remove_body(owner,key,&outcome->removed);
  if(!result)outcome->native_error=EBUSY;
 outcome->completed=result!=0;
 error=ssx3_animation_registry_leave(owner->registry);
 if(error){outcome->native_error=error;return 0;}
 return result;
}
int ssx3_animation_assets_close(struct ssx3_animation_assets *owner,
 struct ssx3_animation_asset_shutdown *outcome)
{
 if(!outcome)return 0;*outcome=(struct ssx3_animation_asset_shutdown){0};
 if(!owner){outcome->native_error=EINVAL;return 0;}
 if(!owner->registry){
  /* No install can admit an unbound registry. A real empty table can be
   * retired even if the later process-registry allocation never happened. */
  for(size_t i=0;i<owner->count;i++)if(owner->entries[i].bank){outcome->native_error=EBUSY;return 0;}
  free(owner->entries);memset(owner,0,sizeof *owner);outcome->completed=1;return 1;
 }
 struct ssx3_animation_registry *registry=owner->registry;
 int error=ssx3_animation_registry_enter(registry);
 if(error){outcome->native_error=error;return 0;}
 for(size_t i=0;i<owner->count;i++)if(owner->entries[i].bank){
  unsigned removed=0;
  /* One actual operation admission protects this entire teardown. Calling
   * the already-admitted removal body avoids nested gate/error windows. */
  if(!ssx3_animation_assets_remove_body(owner,owner->entries[i].source_key,&removed)){
   error=EBUSY;break;
  }
 }
 if(!error){free(owner->entries);memset(owner,0,sizeof *owner);outcome->completed=1;}
 int leave=ssx3_animation_registry_leave(registry);
 outcome->native_error=error?error:leave;
 return outcome->completed&&!outcome->native_error;
}
