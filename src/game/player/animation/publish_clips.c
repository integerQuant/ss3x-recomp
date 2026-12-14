#include "player/animation/blend.h"
#include "player/animation/assets.h"
#include "player/animation/pose_math.h"
#include "frontend/scenes/mesh_scene.h"
#include "scene/mesh/hierarchy_asset.h"
#include "services/numeric/renderer_numeric.h"
#include <xmmintrin.h>
#include <stdlib.h>
#include <string.h>

static __m128 mul4(__m128 a,__m128 b)
{__asm__ volatile("mulps %1,%0":"+x"(a):"x"(b));return a;}
static __m128 add4(__m128 a,__m128 b)
{__asm__ volatile("addps %1,%0":"+x"(a):"x"(b));return a;}
static __m128 sub4(__m128 a,__m128 b)
{__asm__ volatile("subps %1,%0":"+x"(a):"x"(b));return a;}
static void blend_position(float out[4],const float in[4],float weight)
{
 __m128 old=_mm_loadu_ps(out),value=_mm_loadu_ps(in);
 _mm_storeu_ps(out,add4(old,mul4(sub4(value,old),_mm_set1_ps(ssx3_native_original_load_store_f32(weight)))));
}
/* 20AF40's non-remapped path. A remapped/secondary-mask request is not yet
 * admitted; the original path's per-bone mapping must own its live inputs. */
static int ssx3_animation_publish_plain_body(const struct ssx3_menu_animation_owner *owner,
 const struct ssx3_menu_animation_sample *samples,size_t count,
 const struct ssx3_animation_blend_partition *partitions,size_t partition_count)
{
 struct ssx3_menu_mesh_scene *scene=owner->scene;
 if(scene->pose_count>64||scene->group_count>64||
    (scene->group_count&&!scene->groups)||(scene->weight_count&&!scene->weights)||
    (scene->pose_count&&(!scene->bone_positions||!scene->bone_rotations||!scene->bone_channel_offsets)))return 0;
 for(size_t i=0;i<count;i++)if(samples[i].transform_enabled)
  for(size_t g=0;g<scene->group_count;g++)
   if(scene->groups[g].morph_weight_count>0&&
      (!scene->groups[g].animation_scalar_map||scene->groups[g].animation_scalar_count!=
       (size_t)scene->groups[g].morph_weight_count))return 0;
 unsigned char wrote_position[64]={0},wrote_rotation[64]={0},wrote_weight[64]={0};
 for(size_t p=0;p<partition_count;p++)for(size_t i=0;i<count;i++) {
  float weight=partitions[p].weight[i];uint32_t weight_bits;
  memcpy(&weight_bits,&weight,sizeof weight_bits);
  if((weight_bits&0x7fffffffu)==0)continue;
  const struct ssx3_menu_animation_sample *sample=&samples[i];
  const struct ssx3_animation_bank *bank=owner->registry->bank[sample->clip_selector&255u];
  const struct ssx3_animation_clip *clip=&bank->clips[sample->clip_selector>>8];
  for(size_t k=0;k<clip->group_count;k++) {
   size_t seg=(size_t)clip->first_segment+k*clip->segments_per_group;
   if(seg>=bank->segment_count)return 0;
   unsigned group_key=bank->segments[seg].group;
   const struct ssx3_menu_mesh_scene_group *group=NULL;
   for(size_t g=0;g<scene->group_count;g++)
    if(scene->groups[g].sort_key==(int32_t)group_key){group=&scene->groups[g];break;}
   if(!group||!(group->matrix_mask&partitions[p].mask))continue;
   if(!group->hierarchy||group->first_matrix>scene->pose_count||
      group->hierarchy->count>scene->pose_count-group->first_matrix)return 0;
   float values[128];size_t written=0;
   if(group->weight_group>=0) {
    size_t id=(size_t)group->weight_group,bit=scene->pose_count+id;
    if(id>=64||bit>=64||group->morph_weight_count<0||
       group->first_weight>scene->weight_count||
       (size_t)group->morph_weight_count>scene->weight_count-group->first_weight)return 0;
    if(partitions[p].mask&(UINT64_C(1)<<bit)) {
     if((size_t)group->morph_weight_count>128||
        !ssx3_animation_bank_sample(bank,sample->clip_selector>>8,k,0,
          (size_t)group->morph_weight_count,sample->time,values,&written)||
        (size_t)group->morph_weight_count>written)return 0;
     if(sample->transform_enabled) {
      float mapped[128];
      if(group->animation_scalar_max>=written)return 0;
      for(int32_t j=0;j<group->morph_weight_count;j++) {
       uint32_t index=group->animation_scalar_map[j];
       mapped[j]=values[index];
      }
      memcpy(values,mapped,(size_t)group->morph_weight_count*sizeof(float));
     }
     float inverse=weight_bits==0x3f800000u?0.0f:
      ssx3_native_original_sub_f32(1.0f,weight);
     for(int32_t j=0;j<group->morph_weight_count;j++) {
      float *dest=&scene->weights[group->first_weight+(size_t)j];
      if(weight_bits==0x3f800000u)*dest=values[j];
      else {
       double a=ssx3_native_pc24_mul_pair_extended(weight,values[j]);
       double b=ssx3_native_pc24_mul_pair_extended(inverse,*dest);
       *dest=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(a,b));
      }
     }
     if(weight_bits==0x3f800000u)wrote_weight[id]=1;
    }
   }
   if(!group->hierarchy->count)continue;
   if(!ssx3_animation_bank_sample(bank,sample->clip_selector>>8,k,0,128,
                                  sample->time,values,&written))return 0;
   uint32_t first=scene->bone_channel_offsets[group->first_matrix];
   /* Admit this actual clip/group span once before its ordinary pose stores. */
   for(size_t j=0;j<group->hierarchy->count;j++) {
    size_t index=group->first_matrix+j;
    if(!(partitions[p].mask&(UINT64_C(1)<<index)))continue;
    const struct ssx3_mesh_hierarchy_node *node=&group->hierarchy->nodes[j];
    int64_t mapped=sample->transform_enabled ?
     (int64_t)group->first_matrix+node->animation_relative_node:(int64_t)index;
    if(mapped<0||(uint64_t)mapped>=scene->pose_count)return 0;
    uint32_t base=scene->bone_channel_offsets[(size_t)mapped];
    size_t need=((node->flags&1u)?3u:0u)+((node->flags&2u)?3u:0u);
    if(base<first||(size_t)(base-first)>written||need>written-(size_t)(base-first))return 0;
    if(sample->transform_enabled&&(node->flags&2u))
     for(unsigned axis=0;axis<4;axis++)if(node->rotation_mapping[axis]>=8)return 0;
   }
   for(size_t j=0;j<group->hierarchy->count;j++) {
    size_t index=group->first_matrix+j;
    if(!(partitions[p].mask&(UINT64_C(1)<<index)))continue;
    const struct ssx3_mesh_hierarchy_node *node=&group->hierarchy->nodes[j];
    size_t channel_node=index;
    if(sample->transform_enabled) {
     int64_t mapped=(int64_t)group->first_matrix+node->animation_relative_node;
     channel_node=(size_t)mapped;
    }
    uint32_t offset=scene->bone_channel_offsets[channel_node]-first;
    if(node->flags&1u) {
     float pos[4]={values[offset],values[offset+1],values[offset+2],1.0f};offset+=3;
     if(sample->transform_enabled)
      _mm_storeu_ps(pos,mul4(_mm_loadu_ps(pos),_mm_loadu_ps(node->animation_scale)));
     if(node->source_group==-1) {
      float relative[4],rotated[4];
      if(ssx3_native_float_equal(pos[3],0.0f)) {
       ssx3_animation_rotate_vector(rotated,sample->transform+4,pos);
       memcpy(pos,rotated,sizeof pos);
      } else {
       _mm_storeu_ps(relative,sub4(_mm_loadu_ps(pos),_mm_set_ps(1.0f,0.0f,0.0f,0.0f)));
       ssx3_animation_rotate_vector(rotated,sample->transform+4,relative);
       _mm_storeu_ps(pos,add4(_mm_loadu_ps(rotated),_mm_loadu_ps(sample->transform)));
      }
     }
     if(weight_bits==0x3f800000u){memcpy(scene->bone_positions[index],pos,sizeof pos);wrote_position[index]=1;}
     else blend_position(scene->bone_positions[index],pos,weight);
    }
    if(node->flags&2u) {
     float rotation[4];ssx3_animation_sample_rotation(rotation,values+offset);
     if(sample->transform_enabled) {
      float mapped_rotation[4];const unsigned order[4]={2,1,0,3};
      for(unsigned m=0;m<4;m++) {
       unsigned channel=order[m],selector=node->rotation_mapping[channel];
       mapped_rotation[channel]=selector<4?rotation[selector]:
        ssx3_native_original_negate_f32(rotation[selector-4]);
      }
      memcpy(rotation,mapped_rotation,sizeof rotation);
     }
     if(node->source_group==-1) {
      float product[4];ssx3_animation_quaternion_product(product,sample->transform+4,rotation);
      memcpy(rotation,product,sizeof product);
     }
     if(weight_bits==0x3f800000u){memcpy(scene->bone_rotations[index],rotation,sizeof rotation);wrote_rotation[index]=1;}
     else ssx3_animation_blend_quaternion(scene->bone_rotations[index],rotation,weight);
    }
   }
  }
 }
 for(size_t g=0;g<scene->group_count;g++) {
  const struct ssx3_menu_mesh_scene_group *group=&scene->groups[g];
  if(!group->hierarchy)return 0;
  for(size_t j=0;j<group->hierarchy->count;j++) {
   size_t index=group->first_matrix+j;
   if(index>=scene->pose_count)return 0;
   if(!wrote_position[index])memcpy(scene->bone_positions[index],group->hierarchy->nodes[j].transform_inputs[0],16);
   if(!wrote_rotation[index])memcpy(scene->bone_rotations[index],group->hierarchy->nodes[j].transform_inputs[1],16);
  }
  if(group->weight_group>=64||group->morph_weight_count<0||
     group->first_weight>scene->weight_count||
     (size_t)group->morph_weight_count>scene->weight_count-group->first_weight)return 0;
  if(group->weight_group>=0&&!wrote_weight[group->weight_group])
   memset(scene->weights+group->first_weight,0,(size_t)group->morph_weight_count*sizeof(float));
 }
 return 1;
}

int ssx3_animation_publish_plain(const struct ssx3_menu_animation_owner *owner,
 const struct ssx3_menu_animation_sample *samples,size_t count,
 const struct ssx3_animation_blend_partition *partitions,size_t partition_count)
{
 if(!owner||ssx3_animation_registry_enter(owner->registry))return 0;
 int result=ssx3_animation_publish_plain_body(owner,samples,count,partitions,partition_count);
 return ssx3_animation_registry_leave(owner->registry)?0:result;
}
