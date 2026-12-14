#include "frontend/animation/owner.h"
#include "player/animation/assets.h"
#include "services/numeric/renderer_numeric.h"
#include <stdlib.h>
#include <string.h>
/* 20F400: insertion is at the list head, before subsequent clip setup. */
struct ssx3_menu_animation_node *ssx3_menu_animation_node_create(
 struct ssx3_menu_animation_owner *owner,unsigned list,uint32_t identifier,const float identity[8])
{
 if(!owner||!owner->lists||list>=6||!identity)return NULL;
 struct ssx3_menu_animation_node *node=calloc(1,sizeof *node);
 if(!node)return NULL;
 node->identifier=identifier;memcpy(node->transform,identity,sizeof node->transform);
 node->mask[0]=node->mask[1]=UINT32_MAX;
 node->gain=1.0f;node->target_gain=1.0f;
 node->transform_parameter=0x3f800000u;node->priority=0;
 node->next=owner->lists[list].head;owner->lists[list].head=node;
 ++owner->lists[list].count;
 return node;
}
static int ssx3_menu_animation_channel_set_clip_body(struct ssx3_menu_animation_node *node,unsigned channel,
 uint32_t selector,const struct ssx3_animation_registry *registry)
{
 if(!node||channel>=3||!registry)return 0;
 node->channel[channel].clip_selector=selector;
 unsigned bank_id=selector&255u;size_t clip_index=selector>>8;
 if(bank_id>=255||!registry->bank[bank_id]||clip_index>=registry->bank[bank_id]->clip_count)return 0;
 const struct ssx3_animation_clip *clip=&registry->bank[bank_id]->clips[clip_index];
 if(!clip->name_id)return 0;
 float frame=ssx3_native_original_i32_f32((int32_t)clip->frame_count-1);
 node->channel[channel].end_time=ssx3_native_original_mul_f32(frame,0x1.111112p-5f);
 if(!node->channel[channel].enabled) {
  node->channel[channel].speed=1.0f;node->channel[channel].weight=1.0f;
  node->channel[channel].time=0.0f;node->channel[channel].enabled=1;
  node->channel[channel].mode=0;node->changed=1;
 }
 return 1;
}

int ssx3_menu_animation_channel_set_clip(struct ssx3_menu_animation_node *node,unsigned channel,
 uint32_t selector,const struct ssx3_animation_registry *registry)
{
 if(ssx3_animation_registry_enter(registry))return 0;
 int result=ssx3_menu_animation_channel_set_clip_body(node,channel,selector,registry);
 return ssx3_animation_registry_leave(registry)?0:result;
}
