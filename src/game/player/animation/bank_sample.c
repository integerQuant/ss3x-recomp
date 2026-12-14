#include "player/animation/bank.h"
#include "services/numeric/renderer_numeric.h"
#include <stdint.h>
#include <string.h>
int ssx3_animation_bank_sample(const struct ssx3_animation_bank *bank,size_t clip_index,
 size_t group,size_t first,size_t requested,float time,float *out,size_t *written)
{
 if(!bank||!out||!written||clip_index>=bank->clip_count||!bank->clips)return 0;
 const struct ssx3_animation_clip *clip=&bank->clips[clip_index];
 if(!clip->name_id||group>=clip->group_count||!clip->frame_count||
    !clip->segments_per_group||clip->frames_per_segment<2)return 0;
 float scaled=ssx3_native_original_mul_f32(time,30.0f);
 int32_t last=(int32_t)clip->frame_count-1;
 float last_float=ssx3_native_original_i32_f32(last);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(scaled,last_float);
 int32_t segment_index;
 if(order==SSX3_NUM_GREATER||order==SSX3_NUM_EQUAL) {
  segment_index=(int32_t)clip->segments_per_group-1;scaled=last_float;
 } else {
  int32_t frame=ssx3_float_to_game_int(scaled);
  segment_index=frame/((int32_t)clip->frames_per_segment-1);
 }
 if(segment_index<0||(unsigned)segment_index>=clip->segments_per_group)return 0;
 size_t index=(size_t)clip->first_segment+group*clip->segments_per_group+(unsigned)segment_index;
 if(index>=bank->segment_count||!bank->segments)return 0;
 const struct ssx3_animation_segment *segment=&bank->segments[index].keys;
 uint32_t base_bits=(uint32_t)segment_index*((uint32_t)clip->frames_per_segment-1u);
 int32_t base;memcpy(&base,&base_bits,sizeof base);
 float base_float=ssx3_native_original_i32_f32(base);
 float local=ssx3_native_original_sub_f32(scaled,base_float);
 if(first>segment->component_count)return 0;
 size_t count=segment->component_count;
 if(count>requested)count=requested;
 /* The source clamps against total component count, not the remaining
  * suffix; refuse a span whose original access would exceed backing. */
 if(count>segment->component_count-first)return 0;
 if(!ssx3_animation_segment_sample(segment,first,count,local,out))return 0;
 *written=count;return 1;
}
