#include "frontend/menu_animation_evaluate.h"
#include "player/animation_assets.h"
#include "player/animation_blend.h"
#include "frontend/menu_mesh_scene.h"
#include "frontend/menu_scene_pose.h"
#include "scene/mesh_hierarchy_asset.h"
#include <string.h>
#include <stdlib.h>
#include <errno.h>
/* 20E480 → 20AF40. The source no-active-channel path fills all live scene
 * bones from the actual decoded hierarchy, then clears genuine unanimated
 * weight groups. Active clips need the remaining blend/mask implementation. */
static enum ssx3_menu_animation_eval_result ssx3_menu_animation_evaluate_body(
 const struct ssx3_menu_animation_owner *owner,int filtered)
{
 if(!owner||!owner->scene)return SSX3_MENU_ANIMATION_EVAL_INVALID;
 struct ssx3_menu_animation_sample samples[64];size_t count=0;
 if(!ssx3_menu_animation_collect(owner,samples,&count))return SSX3_MENU_ANIMATION_EVAL_INVALID;
 if(count) {
  struct ssx3_animation_blend_partition partitions[65];size_t partition_count;
  if(!ssx3_animation_partition_filtered(owner,samples,count,filtered,partitions,&partition_count))
   return SSX3_MENU_ANIMATION_EVAL_INVALID;
  /* The initial scene caller uses the ordinary, non-remapped path. */
  for(size_t i=0;i<count;i++)if(samples[i].transform_enabled)
   for(size_t g=0;g<owner->scene->group_count;g++)
    if(owner->scene->groups[g].morph_weight_count>0&&
       !owner->scene->groups[g].animation_scalar_map)
     return SSX3_MENU_ANIMATION_EVAL_CLIPS_UNJOINED;
  if(!ssx3_animation_publish_plain(owner,
                                   samples,count,partitions,partition_count))
   return SSX3_MENU_ANIMATION_EVAL_INVALID;
  return SSX3_MENU_ANIMATION_EVAL_OK;
 }
 struct ssx3_menu_mesh_scene *scene=owner->scene;
 if((scene->group_count&&!scene->groups)||
    (scene->pose_count&&(!scene->bone_positions||!scene->bone_rotations)))
  return SSX3_MENU_ANIMATION_EVAL_INVALID;
 /* Native admission of each actual owner span precedes ordinary stores. */
 for(size_t g=0;g<scene->group_count;g++) {
  const struct ssx3_menu_mesh_scene_group *group=&scene->groups[g];
  if(!group->hierarchy||group->first_matrix>scene->pose_count||
     group->hierarchy->count>scene->pose_count-group->first_matrix)return SSX3_MENU_ANIMATION_EVAL_INVALID;
  if(group->weight_group>=0&&(group->morph_weight_count<0||
     (group->morph_weight_count&&!scene->weights)||
     group->first_weight>scene->weight_count||
     (size_t)group->morph_weight_count>scene->weight_count-group->first_weight))
   return SSX3_MENU_ANIMATION_EVAL_INVALID;
 }
 for(size_t g=0;g<scene->group_count;g++) {
  const struct ssx3_menu_mesh_scene_group *group=&scene->groups[g];
  for(size_t i=0;i<group->hierarchy->count;i++) {
   size_t index=group->first_matrix+i;
   memcpy(scene->bone_positions[index],group->hierarchy->nodes[i].transform_inputs[0],4*sizeof(float));
   memcpy(scene->bone_rotations[index],group->hierarchy->nodes[i].transform_inputs[1],4*sizeof(float));
  }
  if(group->weight_group>=0&&group->morph_weight_count)
   memset(scene->weights+group->first_weight,0,(size_t)group->morph_weight_count*sizeof(float));
 }
 return SSX3_MENU_ANIMATION_EVAL_OK;
}

int ssx3_menu_animation_eval_error(const struct ssx3_menu_animation_owner *owner,enum ssx3_menu_animation_eval_result result,int fallback,int unjoined)
{
 if(result==SSX3_MENU_ANIMATION_EVAL_OK)return 0;
 if(result==SSX3_MENU_ANIMATION_EVAL_CLIPS_UNJOINED)return unjoined;
 if(owner&&owner->scene&&(owner->scene->pose_error==ENOMEM||owner->scene->pose_error==EOVERFLOW))return owner->scene->pose_error;
 return fallback;
}

enum ssx3_menu_animation_eval_result ssx3_menu_animation_evaluate(
 const struct ssx3_menu_animation_owner *owner)
{return ssx3_menu_animation_evaluate_filtered(owner,0);}

enum ssx3_menu_animation_eval_result ssx3_menu_animation_evaluate_filtered(
 const struct ssx3_menu_animation_owner *owner,int filtered)
{
 if(!owner||!owner->scene)return SSX3_MENU_ANIMATION_EVAL_INVALID;
 struct ssx3_menu_mesh_scene *scene=owner->scene;
 if(scene->pose_pending)return SSX3_MENU_ANIMATION_EVAL_INVALID;
 scene->pose_error=0;
 if(owner->registry&&ssx3_animation_registry_enter(owner->registry))return SSX3_MENU_ANIMATION_EVAL_INVALID;
 unsigned char *saved=NULL;size_t positions=0,weights=0;
 if(scene->weight_count){
  if(!scene->weights||!scene->weight_initialized||
     (scene->pose_count&&(!scene->bone_positions||!scene->bone_rotations))){scene->pose_error=EINVAL;goto admission_failure;}
  if(scene->pose_count>SIZE_MAX/(8*sizeof(float))||scene->weight_count>SIZE_MAX/sizeof(float)){scene->pose_error=EOVERFLOW;goto admission_failure;}
  positions=scene->pose_count*4*sizeof(float);weights=scene->weight_count*sizeof(float);
  if(scene->weight_count>SIZE_MAX-weights||positions>(SIZE_MAX-weights-scene->weight_count)/2){scene->pose_error=EOVERFLOW;goto admission_failure;}
  saved=malloc(2*positions+weights+scene->weight_count);if(!saved){scene->pose_error=ENOMEM;goto admission_failure;}
  if(positions){memcpy(saved,scene->bone_positions,positions);memcpy(saved+positions,scene->bone_rotations,positions);}
  memcpy(saved+2*positions,scene->weights,weights);
  memcpy(saved+2*positions+weights,scene->weight_initialized,scene->weight_count);scene->pose_pending=1;
 }
 enum ssx3_menu_animation_eval_result result=ssx3_menu_animation_evaluate_body(owner,filtered);
 if(owner->registry&&ssx3_animation_registry_leave(owner->registry)){free(saved);return SSX3_MENU_ANIMATION_EVAL_INVALID;}
 if(saved&&result==SSX3_MENU_ANIMATION_EVAL_OK){
  for(size_t g=0;g<scene->group_count;g++){
   const struct ssx3_menu_mesh_scene_group *group=&scene->groups[g];
   if(group->weight_group>=0&&group->morph_weight_count>0)
    memset(scene->weight_initialized+group->first_weight,1,(size_t)group->morph_weight_count);
  }
  if(!ssx3_menu_scene_publish_weights(scene))result=SSX3_MENU_ANIMATION_EVAL_INVALID;
 }
 if(saved&&result!=SSX3_MENU_ANIMATION_EVAL_OK){
  if(positions){memcpy(scene->bone_positions,saved,positions);memcpy(scene->bone_rotations,saved+positions,positions);}
  memcpy(scene->weights,saved+2*positions,weights);
  memcpy(scene->weight_initialized,saved+2*positions+weights,scene->weight_count);scene->pose_pending=0;
 }
 free(saved);return result;
admission_failure:
 if(!scene->pose_error)scene->pose_error=EINVAL;
 if(owner->registry&&ssx3_animation_registry_leave(owner->registry))scene->pose_pending=1;
 return SSX3_MENU_ANIMATION_EVAL_INVALID;
}
