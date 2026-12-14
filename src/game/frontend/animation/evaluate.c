#include "frontend/animation/evaluate.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>
/* 20EAF0: each division and candidate weight has the original F32 store. */
static float channel_weight(const struct ssx3_menu_animation_node *node,unsigned i)
{
 float weight=ssx3_native_original_mul_f32(node->channel[i].weight,node->gain);
 float t=node->channel[i].time;
 enum ssx3_numeric_order cmp=ssx3_native_original_compare_f32(t,node->fade_in);
 if(cmp==SSX3_NUM_LESS) {
  float ratio=ssx3_native_original_div_f32(t,node->fade_in);
  cmp=ssx3_native_original_compare_f32(weight,ratio);
  if(cmp!=SSX3_NUM_LESS)weight=ratio;
 }
 float remaining=ssx3_native_original_sub_f32(node->channel[i].end_time,t);
 cmp=ssx3_native_original_compare_f32(remaining,node->fade_out);
 if(cmp==SSX3_NUM_LESS) {
  float ratio=ssx3_native_original_div_f32(remaining,node->fade_out);
  cmp=ssx3_native_original_compare_f32(weight,ratio);
  if(cmp!=SSX3_NUM_LESS)weight=ratio;
 }
 return ssx3_native_original_load_store_f32(weight);
}
int ssx3_menu_animation_collect(const struct ssx3_menu_animation_owner *owner,
 struct ssx3_menu_animation_sample out[64],size_t *count)
{
 if(!owner||!owner->lists||!out||!count)return 0;
 size_t used=0;
 for(unsigned list=0;list<6;list++)
  for(const struct ssx3_menu_animation_node *node=owner->lists[list].head;node;node=node->next)
   for(unsigned i=0;i<3;i++) {
    if(!node->channel[i].enabled)continue;
    if(used==64)return 0;
    struct ssx3_menu_animation_sample *sample=&out[used++];
    sample->clip_selector=node->channel[i].clip_selector;sample->time=node->channel[i].time;
    memcpy(sample->transform,node->transform,sizeof sample->transform);
    sample->transform_enabled=node->transform_enabled;sample->priority=node->priority;
    sample->weight=channel_weight(node,i);
    sample->mask[0]=node->mask[0];sample->mask[1]=node->mask[1];
   }
 *count=used;return 1;
}
