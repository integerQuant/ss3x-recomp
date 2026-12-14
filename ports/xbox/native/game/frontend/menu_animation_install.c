#include "frontend/menu_animation_install.h"
#include "frontend/menu_animation_owner.h"
#include "player/animation_assets.h"
#include "services/renderer_numeric.h"
#include <stdlib.h>
#include <string.h>

static int insert_modifier(struct ssx3_menu_animation_node *node,uint8_t filter,
                           uint32_t key,float value)
{
 struct ssx3_menu_animation_modifier *m=malloc(sizeof *m);
 if(!m)return 0;
 m->is_filter=filter;
 m->key=key;m->value=value;m->next=node->modifiers;node->modifiers=m;
 return 1;
}

static enum ssx3_menu_animation_install_result ssx3_menu_animation_install_body(
 struct ssx3_menu_animation_owner *owner,unsigned list,uint32_t identifier,
 uint32_t selector,uint8_t restart,float fade,int32_t priority,
 const struct ssx3_menu_animation_catalog_entry *catalog,
 const struct ssx3_animation_registry *registry,const float identity[8])
{
 if(!owner||!owner->lists||list>=6||!catalog||!registry||!identity)
  return SSX3_MENU_ANIMATION_INSTALL_INVALID;
 unsigned bank_id=selector&255u;size_t clip_id=selector>>8;
 if(bank_id>=255||!registry->bank[bank_id]||
    clip_id>=registry->bank[bank_id]->clip_count)
  return SSX3_MENU_ANIMATION_INSTALL_INVALID;
 const struct ssx3_animation_bank *bank=registry->bank[bank_id];
 const struct ssx3_animation_clip *clip=&bank->clips[clip_id];
 if(!clip->name_id||clip->first_event>bank->event_count||
    clip->event_count>bank->event_count-clip->first_event)
  return SSX3_MENU_ANIMATION_INSTALL_INVALID;
 owner->registry=registry;
 struct ssx3_menu_animation_list *target=&owner->lists[list];
 /* 20F5C0 clears the list only for ordered zero fade. */
 if(ssx3_native_float_equal(fade,0.0f)) {
  while(target->head) {
   struct ssx3_menu_animation_node *old=target->head;
   target->head=old->next;
   while(old->modifiers) {
    struct ssx3_menu_animation_modifier *m=old->modifiers;
    old->modifiers=m->next;free(m);
   }
   free(old);
  }
  target->count=0;
 }
 struct ssx3_menu_animation_node *node=
  ssx3_menu_animation_node_create(owner,list,identifier,identity);
 if(!node)return SSX3_MENU_ANIMATION_INSTALL_NO_MEMORY;
 if(!ssx3_menu_animation_channel_set_clip(node,0,selector,registry))
  return SSX3_MENU_ANIMATION_INSTALL_INVALID;
 node->channel[0].mode=catalog->update_kind==2;
 if(catalog->update_kind!=2&&(!catalog->update_kind||catalog->completion_kind))
  if(!insert_modifier(node,1,63,0.0f))
   return SSX3_MENU_ANIMATION_INSTALL_NO_MEMORY;
 node->transform_enabled=owner->transform_enabled;
 memcpy(node->transform,owner->transform,sizeof node->transform);
 node->mask[0]=owner->mask[0];node->mask[1]=owner->mask[1];
 node->transform_parameter=owner->transform_parameter;
 node->gain=1.0f;node->target_gain=1.0f;
 node->fade_out=catalog->fade_out;node->priority=priority;
 for(unsigned i=0;i<clip->event_count;i++) {
  float t=ssx3_native_original_i32_f32(bank->events[clip->first_event+i].time);
  t=ssx3_native_original_mul_f32(t,0x1.111112p-5f);
  if(!insert_modifier(node,0,i,t))return SSX3_MENU_ANIMATION_INSTALL_NO_MEMORY;
 }
 /* Source transition matching runs on each previous live node. */
 if(target->count==1) {
  if(!ssx3_native_float_equal(catalog->first_transition,0.0f)) {
   node->gain=0.0f;node->target_gain=1.0f;
   node->transition_remaining=fade;node->transition_removes=0;
  }
  return SSX3_MENU_ANIMATION_INSTALL_OK;
 }
 if(ssx3_native_float_equal(fade,0.0f))return SSX3_MENU_ANIMATION_INSTALL_OK;
 struct ssx3_menu_animation_node *match=NULL;
 for(struct ssx3_menu_animation_node *old=node->next;old;old=old->next) {
  struct ssx3_menu_animation_modifier **m=&old->modifiers;
  while(*m) {
   if((*m)->is_filter&&(*m)->key==63) {
    struct ssx3_menu_animation_modifier *discard=*m;
    *m=discard->next;free(discard);break;
   }
   m=&(*m)->next;
  }
  /* 20E8A0 retains a shorter pending fade-to-zero. */
  if(!ssx3_native_float_equal(old->target_gain,0.0f)||
     ssx3_native_float_equal(old->transition_remaining,0.0f)||
     ssx3_native_original_compare_f32(old->transition_remaining,fade)==SSX3_NUM_GREATER)
   old->transition_remaining=fade;
  old->target_gain=0.0f;old->transition_removes=1;
  if(old->channel[0].clip_selector!=node->channel[0].clip_selector&&
     (catalog->update_kind==0||catalog->update_kind==1||catalog->update_kind==2))continue;
  if(old->identifier!=node->identifier||old->mask[0]!=node->mask[0]||
     old->mask[1]!=node->mask[1]||old->transform_enabled!=node->transform_enabled)
   continue;
  int equal=1;
  for(unsigned i=4;i<8&&equal;i++)equal=ssx3_native_float_equal(old->transform[i],node->transform[i]);
  for(unsigned i=0;i<4&&equal;i++)equal=ssx3_native_float_equal(old->transform[i],node->transform[i]);
  if(equal)match=old;
 }
 if(match&&!restart) {
  for(unsigned i=0;i<3;i++)if(match->channel[i].enabled) {
   if(!ssx3_menu_animation_channel_set_clip(node,i,match->channel[i].clip_selector,registry))
    return SSX3_MENU_ANIMATION_INSTALL_INVALID;
   node->channel[i].time=match->channel[i].time;node->changed=1;
   node->channel[i].weight=match->channel[i].weight;
  }
  node->gain=match->gain;node->target_gain=match->gain;
  if(ssx3_native_original_compare_f32(match->gain,1.0f)==SSX3_NUM_LESS) {
   node->transition_remaining=ssx3_native_original_sub_mul_f32(1.0f,match->gain,fade);
   node->target_gain=1.0f;node->transition_removes=0;
  }
  struct ssx3_menu_animation_node **link=&target->head;
  while(*link&&*link!=match)link=&(*link)->next;
  if(!*link)return SSX3_MENU_ANIMATION_INSTALL_CORRUPT_LIST;
  *link=match->next;
  while(match->modifiers) {
   struct ssx3_menu_animation_modifier *m=match->modifiers;
   match->modifiers=m->next;free(m);
  }
  free(match);--target->count;
  return SSX3_MENU_ANIMATION_INSTALL_OK;
 }
 node->gain=0.0f;node->target_gain=1.0f;
 node->transition_remaining=fade;node->transition_removes=0;
 return SSX3_MENU_ANIMATION_INSTALL_OK;
}

enum ssx3_menu_animation_install_result ssx3_menu_animation_install(
 struct ssx3_menu_animation_owner *owner,unsigned list,uint32_t identifier,
 uint32_t selector,uint8_t restart,float fade,int32_t priority,
 const struct ssx3_menu_animation_catalog_entry *catalog,
 const struct ssx3_animation_registry *registry,const float identity[8])
{
 if(ssx3_animation_registry_enter(registry))return SSX3_MENU_ANIMATION_INSTALL_INVALID;
 enum ssx3_menu_animation_install_result result=ssx3_menu_animation_install_body(
  owner,list,identifier,selector,restart,fade,priority,catalog,registry,identity);
 if(ssx3_animation_registry_leave(registry))return SSX3_MENU_ANIMATION_INSTALL_INVALID;
 return result;
}
