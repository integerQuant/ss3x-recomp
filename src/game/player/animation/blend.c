#include "player/animation/blend.h"
#include "player/animation/assets.h"
#include "frontend/scenes/mesh_scene.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>

/* 20AF40's first phase splits the original 64-bit mask into disjoint
 * partitions. It preserves the weights assigned at each priority layer. */
static int ssx3_animation_partition_body(const struct ssx3_menu_animation_owner *owner,
 const struct ssx3_menu_animation_sample *samples,size_t count,int filtered,
 struct ssx3_animation_blend_partition out[65],size_t *out_count)
{
 if(!owner||!owner->scene||!owner->registry||!samples||!out||!out_count||count>64)
  return 0;
 const struct ssx3_menu_mesh_scene *scene=owner->scene;
 memset(out,0,65*sizeof *out);
 out[0].mask=UINT64_MAX;size_t used=1;
 int32_t priority=count?samples[0].priority:0;
 for(size_t i=0;i<count;i++) {
  const struct ssx3_menu_animation_sample *sample=&samples[i];
  if(ssx3_native_original_compare_f32(sample->weight,0x1.eb851ep-6f)==SSX3_NUM_LESS) {
   for(size_t p=0;p<used;p++)out[p].weight[i]=0.0f;
   continue;
  }
  if(sample->priority<priority) {
   for(size_t p=0;p<used;p++) {
    double v=ssx3_native_pc24_sub_extended(1.0f,out[p].completed_weight);
    v=ssx3_native_pc24_mul_extended(v,out[p].layer_weight);
    v=ssx3_native_pc24_add_memory_extended(v,out[p].completed_weight);
    float result=ssx3_native_pc24_store_extended(v);
    if(ssx3_native_original_compare_f32(result,1.0f)==SSX3_NUM_GREATER)result=1.0f;
    out[p].completed_weight=result;out[p].layer_weight=0.0f;
   }
   priority=sample->priority;
  }
  unsigned bank_id=sample->clip_selector&255u;
  size_t clip_id=sample->clip_selector>>8;
  if(bank_id>=255||!owner->registry->bank[bank_id])return 0;
  const struct ssx3_animation_bank *bank=owner->registry->bank[bank_id];
  if(clip_id>=bank->clip_count)return 0;
  const struct ssx3_animation_clip *clip=&bank->clips[clip_id];
  if(!clip->name_id||!clip->segments_per_group)return 0;
  uint64_t present=0;
  for(size_t g=0;g<clip->group_count;g++) {
   size_t index=(size_t)clip->first_segment+g*clip->segments_per_group;
   if(index>=bank->segment_count)return 0;
   unsigned key=bank->segments[index].group;
   for(size_t j=0;j<scene->group_count;j++)
    if(scene->groups[j].sort_key==(int32_t)key) {
     present|=scene->groups[j].matrix_mask;break;
    }
  }
  uint64_t selected=(uint64_t)sample->mask[0]|((uint64_t)sample->mask[1]<<32);
  selected&=scene->matrix_mask&present;
  if(filtered)selected&=scene->animation_update_mask;
  size_t prior_used=used;
  for(size_t p=0;p<prior_used;p++) {
   uint64_t hit=out[p].mask&selected,rest=out[p].mask&~selected;
   if(!hit){out[p].mask=rest;out[p].weight[i]=0.0f;continue;}
   if(rest) {
    if(used==65)return 0;
    out[used]=out[p];out[used].mask=rest;out[used].weight[i]=0.0f;++used;
   }
   out[p].mask=hit;
   out[p].layer_weight=ssx3_native_original_add_f32(sample->weight,out[p].layer_weight);
   float w=ssx3_native_original_sub_mul_div_f32(1.0f,out[p].completed_weight,
                                               sample->weight,out[p].layer_weight);
   if(ssx3_native_original_compare_f32(w,0x1.eb851ep-6f)==SSX3_NUM_LESS)w=0.0f;
   else {
    enum ssx3_numeric_order upper=ssx3_native_original_compare_f32(w,0x1.f0a3d8p-1f);
    if(upper==SSX3_NUM_GREATER||upper==SSX3_NUM_EQUAL)w=1.0f;
   }
   out[p].weight[i]=w;
  }
 }
 *out_count=used;return 1;
}

int ssx3_animation_partition(const struct ssx3_menu_animation_owner *owner,
 const struct ssx3_menu_animation_sample *samples,size_t count,
 struct ssx3_animation_blend_partition out[65],size_t *out_count)
{return ssx3_animation_partition_filtered(owner,samples,count,0,out,out_count);}

int ssx3_animation_partition_filtered(const struct ssx3_menu_animation_owner *owner,
 const struct ssx3_menu_animation_sample *samples,size_t count,int filtered,
 struct ssx3_animation_blend_partition out[65],size_t *out_count)
{
 if(!owner||ssx3_animation_registry_enter(owner->registry))return 0;
 int result=ssx3_animation_partition_body(owner,samples,count,filtered,out,out_count);
 return ssx3_animation_registry_leave(owner->registry)?0:result;
}
