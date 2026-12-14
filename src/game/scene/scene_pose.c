#include "scene/scene_light_pipeline.h"
#include "scene/patch_model_submit.h"
#include "rendering/renderer_internal.h"
#include <string.h>
#include <xmmintrin.h>

/* 1D6A50: cached poses already contain world matrices. The fallback walks
 * the actual model parents, scaling only each local translation, then
 * composes the pose actor's live root transform. */
int ssx3_scene_pose_world_transform(const struct ssx3_scene_light_subject *subject,
 const struct ssx3_patch_model *model,float scale,unsigned index,float out[16])
{
 if(!subject||!subject->pose||!out)return 0;
 const struct ssx3_scene_pose *pose=subject->pose;
 if(pose->world_matrices_ready){
  if(!pose->world_matrices||index>=pose->world_matrix_count)return 0;
  memcpy(out,pose->world_matrices[index],16*sizeof(float));return 1;
 }
 if(!pose->root_transform||!model||model->part_count<=0||
    (size_t)model->part_count>model->part_capacity||!model->parts||
    index>=(unsigned)model->part_count)return 0;
 __m128 factors=_mm_set_ps(1.0f,scale,scale,scale);
 size_t current=index,steps=0;
 for(;;){
  if(current>=(size_t)model->part_count||++steps>(size_t)model->part_count)return 0;
  const struct ssx3_patch_model_part *part=&model->parts[current];
  if(!part->transform)return 0;
  float local[16],result[16];memcpy(local,part->transform,sizeof local);
  __m128 translation=_mm_loadu_ps(local+12);
  __asm__ volatile("mulps %1,%0":"+x"(translation):"x"(factors));
  _mm_storeu_ps(local+12,translation);
  if(steps==1)memcpy(out,local,sizeof local);
  else {ssx3_matrix_multiply(result,local,out);memcpy(out,result,sizeof result);}
  if(part->parent==-1)break;
  if(part->parent<0)return 0;
  current=(size_t)part->parent;
 }
 float result[16];ssx3_matrix_multiply(result,pose->root_transform,out);
 memcpy(out,result,sizeof result);return 1;
}
