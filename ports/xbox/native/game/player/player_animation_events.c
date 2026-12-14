#include "player/player_animation_events.h"
#include "player/player_animation_sound.h"
#include "player/player_owner.h"
#include "frontend/menu_animation_owner.h"
#include "player/animation_assets.h"
#include <errno.h>
#include <stdint.h>
static int latch(struct ssx3_player_animation_sound_operation *op,int error)
{if(error&&!op->fault)op->fault=error;return error;}

int ssx3_player_rider_sound_admit(const struct ssx3_player *player)
{
 if(!player)return EINVAL;
 struct ssx3_player_animation_sound_operation *op=ssx3_player_rider_sound_operation(player);
 if(!op)return ENODATA;
 if(op->fault)return op->fault;
 return op->active?(op->error?op->error:EBUSY):0;
}
/* 28A30: the source captures the real clip's count, tests both bitsets,
 * resolves each authored token, clears that active bit, then calls 276B0.
 * CL truncation in 212D40 is intentional for event ordinals above 255. */
int ssx3_player_rider_sound_events(const struct ssx3_menu_animation_owner *owner,
 struct ssx3_menu_animation_node *node,const struct ssx3_player *player)
{
 if(!owner||!node||!player)return EINVAL;
 if(!player->view_icon_class||!player->animation_events_enabled)return 0;
 struct ssx3_player_animation_sound_operation *operation=ssx3_player_rider_sound_operation(player);
 if(!operation)return ENODATA;
 if(!owner->registry)return latch(operation,EINVAL);
 int error=ssx3_animation_registry_enter(owner->registry);if(error)return latch(operation,error);
 unsigned bank=node->channel[0].clip_selector&255u;size_t clip=node->channel[0].clip_selector>>8;
 const struct ssx3_animation_bank *asset=bank<255?owner->registry->bank[bank]:NULL;
 unsigned count=0;
 if(!asset||clip>=asset->clip_count)error=ENODATA;
 else if(asset->clips[clip].first_event>asset->event_count||
         asset->clips[clip].event_count>asset->event_count-asset->clips[clip].first_event)error=EINVAL;
 else count=asset->clips[clip].event_count;
 int leave=ssx3_animation_registry_leave(owner->registry);if(error||leave)return latch(operation,error?error:leave);
 for(unsigned i=0;i<count;i++){
  unsigned shift=(uint8_t)i;if(shift>=64)continue;
  uint64_t bit=UINT64_C(1)<<shift;
  if(!(node->event_active&node->event_new&bit))continue;
  error=ssx3_animation_registry_enter(owner->registry);if(error)return latch(operation,error);
  bank=node->channel[0].clip_selector&255u;clip=node->channel[0].clip_selector>>8;
  asset=bank<255?owner->registry->bank[bank]:NULL;
  uint16_t token=0;
  if(!asset||clip>=asset->clip_count||asset->clips[clip].first_event>asset->event_count||
     i>=asset->event_count-asset->clips[clip].first_event)error=EINVAL;
  else token=asset->events[asset->clips[clip].first_event+i].token;
  leave=ssx3_animation_registry_leave(owner->registry);if(error||leave)return latch(operation,error?error:leave);
  if(!(token&0x8000u))continue;
  node->event_new|=node->event_active&bit;node->event_active&=~bit;
  uint16_t action=(uint16_t)(token&0x7fffu);
  if(action!=0x50&&action!=0x51&&action!=0x52)continue;
  struct ssx3_native_sound_context *sound=NULL;struct ssx3_native_speech_entity *entity=NULL;
  struct ssx3_player_animation_sound_operation *op=NULL;
  const struct ssx3_player_script *existing_scope_loan=NULL;
  error=ssx3_player_rider_sound_binding(player,&sound,&entity,&op,&existing_scope_loan);
  if(!error&&op!=operation)error=EINVAL;
  if(!error)error=ssx3_player_animation_sound(sound,player,entity,action,existing_scope_loan,op);
  if(error){operation->fault=error;return error;}
 }
 return 0;
}
