#include "rendering/scene/grid_crowd3d.h"
#include "grid/effects/texture_attachment.h"
#include "scene/patches/model_submit.h"
#include "scene/patches/model_asset.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <xmmintrin.h>
/* Exact source MULPS destination/source order for root translation. */
static void scale_translation(float row[4],float scale)
{
 __m128 value=_mm_loadu_ps(row);
 __m128 factor=_mm_set_ps(1.0f,scale,scale,scale);
 __asm__ volatile("mulps %1, %0" : "+x"(value) : "x"(factor));
 _mm_storeu_ps(row,value);
}
int ssx3_renderer_submit_patch_model(struct ssx3_renderer *r,
 struct ssx3_patch_source_world *world,const struct ssx3_patch_model_request *in)
{
 float (*generated)[16]=NULL;
 if(!r||!world||!in||!in->object||!in->transform)return 0;
 if(world->disabled)return 1;
 if(ssx3_native_original_compare_f32(in->blend,0.0f)==SSX3_NUM_EQUAL)return 1;
 const struct ssx3_patch_model *admitted=in->object->model;
 if(admitted&&admitted->asset_owner){
  const struct ssx3_patch_model_asset *owner=admitted->asset_owner;
  if(!ssx3_patch_model_crowd_binding_ready(owner))goto failed;
  if(&owner->model!=admitted||!((in->bindings==owner->bindings&&in->binding_count==owner->binding_count&&!in->binding_owner&&!in->crowd_owner)||
     (!in->crowd_owner&&ssx3_grid_texture_attachment_matches(in->binding_owner,admitted,in->bindings,in->binding_count))||
     (!in->binding_owner&&ssx3_grid_crowd3d_bindings_match(in->crowd_owner,admitted,in->bindings,in->binding_count))))goto failed;
 }

 uint32_t flags=in->flags;
 if(in->object->lighting_subject.flags&0x4000u){
  if(!ssx3_scene_light_pipeline_update(world->light_cache,world->light_regions,
    world->setting_world,world->setting_query,&in->object->lighting_subject,
    in->object->model,in->object->scale,world->frame))goto failed;
  flags|=1u;
 }
 const struct ssx3_patch_model *model=in->object->model;
 if(!model)goto failed;
 const struct ssx3_patch_model_part *parts=model->parts;
 int32_t count=model->part_count;
 if(count<=0)return 1;
 if((size_t)count>model->part_capacity||!parts||!model->groups||!r->owner||!r->owner->world)goto failed;

 const float (*extra)[16]=in->part_transforms;
 int32_t generated_count=0;
 if(extra && in->part_transform_count<(size_t)count)goto failed;
 if(!extra && (count>1 || parts[0].transform!=r->owner->world->identity_matrix)) {
  if((size_t)count>SIZE_MAX/sizeof *generated)goto failed;
  generated=malloc((size_t)count*sizeof *generated);if(!generated)goto failed;
  for(int32_t i=0;i<model->part_count;i++){
   if((size_t)i>=model->part_capacity||!parts[i].transform)goto failed;
   int32_t parent=parts[i].parent;
   memcpy(generated[i],parts[i].transform,sizeof generated[i]);
   scale_translation(generated[i]+12,in->object->scale);
   if(parent!=-1){
    /* Source stack slots beyond the current part were never initialized. */
    if(parent<0||parent>=i)goto failed;
    float result[16];ssx3_matrix_multiply(result,generated[parent],generated[i]);
    memcpy(generated[i],result,sizeof result);
   }
   generated_count=i+1;
  }
  extra=(const float (*)[16])generated;
 }
 const struct ssx3_patch_source_group *const *groups=model->groups;
 for(int32_t i=0;i<model->part_count;i++){
  if((size_t)i>=model->part_capacity ||
     (generated && extra==generated && i>=generated_count) ||
     (in->part_transforms&&(size_t)i>=in->part_transform_count) ||
     (groups[i]&&!in->bindings))goto failed;
  struct ssx3_patch_source_request request={
   .object=in->object,.descriptor=&model->descriptor,.groups=groups,
   .group_index=(size_t)i,.bindings=in->bindings,.binding_count=in->binding_count,.binding_owner=in->binding_owner,.crowd_owner=in->crowd_owner,
   .matrix=in->transform,.extra_matrices=extra,.blend=in->blend,
   .uv_offset=in->uv_offset,.flags=flags};
  if(!ssx3_renderer_produce_patch(r,world,&request)){free(generated);return 0;}
 }
 free(generated);return 1;
failed:free(generated);ssx3_renderer_native_fail(r);return 0;
}
