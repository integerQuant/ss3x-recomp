#include "player/animation/process.h"
#include "frontend/animation/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>
struct defaults {uint32_t hash,category,update_kind,completion_kind,list,fade,first,tail;};
/* Native game catalog data decoded from the title at the process boundary;
 * no original pointers, addresses or binary layouts survive in the owner. */
static const struct defaults defaults[SSX3_ANIMATION_NAME_COUNT]={
#include "player/animation/catalog_defaults.inc"
};
void ssx3_animation_process_initialize(struct ssx3_animation_process *process,struct ssx3_animation_registry *registry)
{
 process->registry=registry;
 for(size_t i=0;i<SSX3_ANIMATION_NAME_COUNT;i++) {
  const struct defaults *d=&defaults[i];
  process->name_hash[i]=d->hash;process->selector[i]=UINT32_MAX;
  if(i<SSX3_ANIMATION_SELECTION_COUNT&&!process->metadata_initialized) {
   struct ssx3_animation_game_metadata *m=&process->metadata[i];
   m->category=d->category;m->update_kind=d->update_kind;m->completion_kind=d->completion_kind;m->list=d->list;
   memcpy(&m->default_fade,&d->fade,4);memcpy(&m->first_transition,&d->first,4);
   memcpy(&m->fade_out,&d->tail,4);
  }
 }
 process->metadata_initialized=1;
}
static void register_hash(struct ssx3_animation_process *process,uint32_t hash,uint32_t selector)
{
 /* The authenticated process name table has unique hashes. */
 for(size_t i=0;i<SSX3_ANIMATION_NAME_COUNT;i++)if(process->name_hash[i]==hash) {
  process->selector[i]=selector;return;
 }
}
static int ssx3_animation_process_register_bank_body(struct ssx3_animation_process *process,unsigned bank)
{
 if(!process||!process->registry||bank>=255||!process->registry->bank[bank])return 0;
 const struct ssx3_animation_bank *asset=process->registry->bank[bank];
 if(asset->clip_count>0x1000000u)return 0;
 for(size_t i=0;i<asset->clip_count;i++)
  register_hash(process,asset->clips[i].name_id,((uint32_t)i<<8)|bank);
 return 1;
}
static int ssx3_animation_process_unregister_bank_body(struct ssx3_animation_process *process,unsigned bank)
{
 if(!process||!process->registry||bank>=255||!process->registry->bank[bank])return 0;
 const struct ssx3_animation_bank *asset=process->registry->bank[bank];
 for(size_t i=0;i<asset->clip_count;i++)register_hash(process,asset->clips[i].name_id,255u);
 return 1;
}
static int ssx3_animation_process_apply_body(struct ssx3_animation_process *process,
 struct ssx3_menu_animation_owner *owner,uint32_t selection,uint32_t resolved,
 uint8_t restart,float fade,const float identity[8],uint32_t *result)
{
 if(!process||!owner||!identity||!result)return 0;
 if(resolved==0x207u){*result=0x1b6u;return 1;}
 if(selection>=SSX3_ANIMATION_SELECTION_COUNT||resolved>=SSX3_ANIMATION_NAME_COUNT)return 0;
 const struct ssx3_animation_game_metadata *m=&process->metadata[selection];
 if(m->list>=6)return 0;
 if(ssx3_native_original_compare_f32(fade,0.0f)==SSX3_NUM_LESS)fade=m->default_fade;
 struct ssx3_menu_animation_catalog_entry entry={m->update_kind,m->completion_kind,
                                                 m->first_transition,m->fade_out};
 static const int32_t priority[6]={3,2,1,0,0,0};
 if(ssx3_menu_animation_install(owner,m->list,selection,process->selector[resolved],
                                restart,fade,priority[m->list],&entry,
                                process->registry,identity)!=SSX3_MENU_ANIMATION_INSTALL_OK)return 0;
 owner->current[m->list]=selection;*result=selection;return 1;
}

int ssx3_animation_process_register_bank(struct ssx3_animation_process *process,unsigned bank)
{
 if(!process||ssx3_animation_registry_enter(process->registry))return 0;
 int result=ssx3_animation_process_register_bank_body(process,bank);
 return ssx3_animation_registry_leave(process->registry)?0:result;
}
int ssx3_animation_process_unregister_bank(struct ssx3_animation_process *process,unsigned bank)
{
 if(!process||ssx3_animation_registry_enter(process->registry))return 0;
 int result=ssx3_animation_process_unregister_bank_body(process,bank);
 return ssx3_animation_registry_leave(process->registry)?0:result;
}
int ssx3_animation_process_apply(struct ssx3_animation_process *process,
 struct ssx3_menu_animation_owner *owner,uint32_t selection,uint32_t resolved,
 uint8_t restart,float fade,const float identity[8],uint32_t *result)
{
 if(!process)return 0;
 if(!process->registry)return ssx3_animation_process_apply_body(process,owner,selection,resolved,restart,fade,identity,result);
 if(ssx3_animation_registry_enter(process->registry))return 0;
 int okay=ssx3_animation_process_apply_body(process,owner,selection,resolved,restart,fade,identity,result);
 return ssx3_animation_registry_leave(process->registry)?0:okay;
}

int ssx3_animation_process_category(const struct ssx3_animation_process *process,
 const struct ssx3_menu_animation_owner *owner,unsigned list,uint32_t *category)
{
 if(!process||!owner||!category||list>=6)return 0;
 uint32_t selection=owner->current[list];
 if(selection==0x1b6u){*category=0;return 1;}
 if(selection>=SSX3_ANIMATION_SELECTION_COUNT)return 0;
 *category=process->metadata[selection].category;return 1;
}

int ssx3_animation_has_trick_motion(const struct ssx3_animation_process *process,
 const struct ssx3_menu_animation_owner *owner)
{
 if(!process||!owner||!owner->lists)return 0;
 for(const struct ssx3_menu_animation_node *node=owner->lists[2].head;node;node=node->next){
  if(node->identifier>=SSX3_ANIMATION_SELECTION_COUNT)continue;
  uint32_t category=process->metadata[node->identifier].category;
  if(category>=0x12u&&category<=0x14u)return 1;
 }
 return 0;
}
