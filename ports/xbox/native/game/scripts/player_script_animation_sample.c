#include "frontend/menu_animation_owner.h"
#include "player/player_animation_ops.h"
#include "player/animation_assets.h"
#include "player/animation_process.h"
#include "frontend/menu_animation_install.h"
#include "player/animation_bank.h"
#include "player/animation_pose_math.h"
#include "frontend/menu_mesh_scene.h"
#include "scene/mesh_hierarchy_asset.h"
#include "player/player_transform.h"
#include "services/renderer_numeric.h"
#include <errno.h>
#include <string.h>

/* 20E370/20AC90: sample the authored clip's group zero root transform at
 * the supplied real event time. Bank and scene are retained by their existing
 * owners; the registry lock spans the complete sample. */
int ssx3_player_animation_sample_root(const struct ssx3_menu_animation_owner *owner,
 struct ssx3_animation_process *process,uint32_t kind,uint32_t selector,float time,const float identity[8],const float origin[4],float out[8])
{
 if(kind>=SSX3_ANIMATION_SELECTION_COUNT)return EINVAL;
 if(!owner||!owner->scene||!owner->registry||!process||process->registry!=owner->registry||!identity||!origin||!out)return EINVAL;
 int error=ssx3_animation_registry_enter(owner->registry);if(error)return error;
 /* 20E370 constructs a real temporary list and node, snapshots it, then
  * retires that node before 20AC90 samples the retained bank. */
 struct ssx3_menu_animation_list lists[6]={{0}};
 struct ssx3_menu_animation_owner temporary=*owner;temporary.lists=lists;
 const struct ssx3_animation_game_metadata *m=&process->metadata[kind];
 struct ssx3_menu_animation_catalog_entry entry={m->update_kind,m->completion_kind,m->first_transition,m->fade_out};
 enum ssx3_menu_animation_install_result installed=ssx3_menu_animation_install(
  &temporary,0,kind,selector,1,0.0f,0,&entry,owner->registry,identity);
 if(installed!=SSX3_MENU_ANIMATION_INSTALL_OK){
  ssx3_menu_animation_owner_reset(&temporary,identity);
  error=installed==SSX3_MENU_ANIMATION_INSTALL_NO_MEMORY?ENOMEM:EINVAL;
  {int leave=ssx3_animation_registry_leave(owner->registry);return error?error:leave;}
 }
 struct ssx3_menu_animation_node *node_snapshot_source=lists[0].head;
 if(!node_snapshot_source){ssx3_menu_animation_owner_reset(&temporary,identity);ssx3_animation_registry_leave(owner->registry);return EINVAL;}
 node_snapshot_source->channel[0].time=time;node_snapshot_source->changed=1;
 float captured_transform[8];memcpy(captured_transform,node_snapshot_source->transform,sizeof captured_transform);
 uint8_t captured_transform_enabled=node_snapshot_source->transform_enabled;
 ssx3_menu_animation_owner_reset(&temporary,identity);
 const struct ssx3_menu_mesh_scene *scene=owner->scene;
 unsigned bank_index=selector&255u;size_t clip_index=selector>>8;
 const struct ssx3_animation_bank *bank=bank_index<255?owner->registry->bank[bank_index]:NULL;
 if(!bank||clip_index>=bank->clip_count){error=ENODATA;goto done;}
 const struct ssx3_animation_clip *clip=&bank->clips[clip_index];size_t group_index=0;
 for(;group_index<clip->group_count;group_index++){
  size_t seg=(size_t)clip->first_segment+group_index*clip->segments_per_group;
  if(seg>=bank->segment_count){error=EINVAL;goto done;}
  if(bank->segments[seg].group==0)break;
 }
 if(group_index==clip->group_count){memcpy(out,identity,8*sizeof(float));goto done;}
 const struct ssx3_menu_mesh_scene_group *group=NULL;
 for(size_t i=0;i<scene->group_count;i++)if(scene->groups[i].sort_key==0){group=&scene->groups[i];break;}
 if(!group||!group->hierarchy||!group->hierarchy->count||!scene->bone_channel_offsets||
    group->first_matrix>=scene->pose_count){error=ENODATA;goto done;}
 const struct ssx3_mesh_hierarchy_node *node=&group->hierarchy->nodes[0];
 int64_t mapped=(int64_t)group->first_matrix+(captured_transform_enabled?node->animation_relative_node:0);
 if(mapped<0||(uint64_t)mapped>=scene->pose_count){error=ERANGE;goto done;}
 uint32_t base=scene->bone_channel_offsets[group->first_matrix],offset=scene->bone_channel_offsets[(size_t)mapped];
 if(offset<base){error=ERANGE;goto done;}
 float values[6];size_t written=0;
 if(!ssx3_animation_bank_sample(bank,clip_index,group_index,offset-base,3,time,values,&written)||written<3){error=EINVAL;goto done;}
 written=0;
 if(!ssx3_animation_bank_sample(bank,clip_index,group_index,offset-base+3,3,time,values+3,&written)||written<3){error=EINVAL;goto done;}
 float sampled[8]={values[0],values[1],values[2],1.0f,0,0,0,0};
 ssx3_animation_sample_rotation(sampled+4,values+3);
 if(captured_transform_enabled){
  for(unsigned i=0;i<4;i++)sampled[i]=ssx3_native_original_mul_f32(sampled[i],node->animation_scale[i]);
  float mapped_rotation[4];for(unsigned i=0;i<4;i++){
   unsigned index=node->rotation_mapping[i];if(index>=8){error=ERANGE;goto done;}
   mapped_rotation[i]=index<4?sampled[4+index]:ssx3_native_original_negate_f32(sampled[index]);
  }
  memcpy(sampled+4,mapped_rotation,sizeof mapped_rotation);
 }
 if(node->source_group==-1){
  float position[4],relative[4];
  if(ssx3_native_float_equal(sampled[3],0.0f))
   ssx3_animation_rotate_vector(position,captured_transform+4,sampled);
  else {
   ssx3_native_sse_sub4(relative,sampled,origin);
   ssx3_animation_rotate_vector(position,captured_transform+4,relative);
   ssx3_native_sse_add4(position,position,captured_transform);
  }
  memcpy(out,position,sizeof position);
  ssx3_animation_quaternion_product(out+4,captured_transform+4,sampled+4);
 }else memcpy(out,sampled,sizeof sampled);
 done:{int leave=ssx3_animation_registry_leave(owner->registry);if(!error)error=leave;}
 return error;
}
