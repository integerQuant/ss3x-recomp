#include "player/animation/pose_binding.h"
#include "frontend/scenes/mesh_scene.h"
#include "scene/mesh/hierarchy_asset.h"
#include <errno.h>
#include <limits.h>
#include <string.h>
static const struct ssx3_menu_mesh_scene_group *group(const struct ssx3_menu_mesh_scene *scene,int32_t key)
{for(size_t i=0;i<scene->group_count;i++)if(scene->groups[i].sort_key==key)return &scene->groups[i];return NULL;}
static uint8_t any_enabled_group(const struct ssx3_menu_mesh_scene *scene,const int32_t *keys,size_t count)
{
 for(size_t i=0;i<count;i++){
  const struct ssx3_menu_mesh_scene_group *g=group(scene,keys[i]);
  if(g&&g->draw_enabled[0])return 1;
 }
 return 0;
}
int ssx3_player_pose_binding_finish_availability(struct ssx3_player_pose_binding *out,
 const struct ssx3_menu_mesh_scene *scene)
{
 if(!out||!scene||!scene->ready)return EINVAL;
 static const int32_t first[]={15,16,17,19,20,21,22,23,24,25,26,27,28,29};
 static const int32_t second[]={30,31,32,34};
 static const int32_t third[]={36,38,39,42};
 out->availability_900=any_enabled_group(scene,first,sizeof first/sizeof first[0]);
 out->availability_930=any_enabled_group(scene,second,sizeof second/sizeof second[0]);
 out->availability_960=any_enabled_group(scene,third,sizeof third/sizeof third[0]);
 return 0;
}
int ssx3_player_scene_initialize_animation_masks(struct ssx3_menu_mesh_scene *scene)
{
 if(!scene||!scene->ready)return EINVAL;
 const struct ssx3_menu_mesh_scene_group *rider=group(scene,0),*board=group(scene,1);
 if(!rider||!board)return ENODATA;
 static const int32_t disabled[]={5,6,8,9,11};
 for(size_t k=0;k<sizeof disabled/sizeof disabled[0];k++)
  for(size_t i=0;i<scene->group_count;i++)if(scene->groups[i].sort_key==disabled[k]){
   struct ssx3_menu_mesh_scene_group *g=&scene->groups[i];
   scene->matrix_mask&=~g->matrix_mask;
   memset(g->draw_enabled,0,sizeof g->draw_enabled);break;
  }
 scene->animation_update_mask|=rider->matrix_mask;
 scene->animation_update_mask|=board->matrix_mask;
 return 0;
}
static int lookup(const struct ssx3_menu_mesh_scene_group *g,const char *name,int32_t *out)
{
 int32_t local=ssx3_mesh_hierarchy_find_name(g->hierarchy,name);
 if(local<0){*out=-1;return 0;}
 if(g->first_matrix>(size_t)INT32_MAX-(size_t)local)return EOVERFLOW;
 *out=(int32_t)(g->first_matrix+(size_t)local);return 0;
}
static uint64_t mask(const struct ssx3_menu_mesh_scene_group *g,const char *const *names,size_t n)
{
 uint64_t result=0;if(!g||!g->hierarchy)return 0;
 for(size_t i=0;i<n;i++){
  int32_t local=ssx3_mesh_hierarchy_find_name(g->hierarchy,names[i]);
  if(local>=0){size_t bit=g->first_matrix+(size_t)local;if(bit<64)result|=UINT64_C(1)<<bit;}
 }
 return result;
}
int ssx3_player_pose_binding_resolve(struct ssx3_player_pose_binding *out,const struct ssx3_menu_mesh_scene *scene)
{
 if(!out||!scene||!scene->ready)return EINVAL;
 const struct ssx3_menu_mesh_scene_group *rider=group(scene,0),*board=group(scene,1),*morph=group(scene,7);
 if(!rider||!board||!rider->hierarchy||!board->hierarchy)return ENODATA;
 static const char *const names[]={"board_rootg","board_childg","hips","head","middlespine","handleft","forearmleft","handright","forearmright","thighright","shinright","footright","thighleft","shinleft","footleft"};
 int32_t indices[15];
 for(size_t i=0;i<15;i++){int e=lookup(i<2?board:rider,names[i],&indices[i]);if(e)return e;}
 static const char *const full[]={"lowerspine","middlespine","upperspine","neck","head","clavicleleft","bicepleft","biceptwistleft","forearmleft","handleft","clavicleright","bicepright","biceptwistright","forearmright","handright"};
 static const char *const upper[]={"upperspine","neck","head","clavicleleft","bicepleft","biceptwistleft","forearmleft","handleft","clavicleright","bicepright","biceptwistright","forearmright","handright"};
 static const char *const neck[]={"neck","head","clavicleleft","clavicleright"};
 struct ssx3_player_pose_binding result={
  .board_root=indices[0],.board_child=indices[1],.hips=indices[2],.head=indices[3],.middle_spine=indices[4],
  .left_hand=indices[5],.left_forearm=indices[6],.right_hand=indices[7],.right_forearm=indices[8],
  .right_thigh=indices[9],.right_shin=indices[10],.right_foot=indices[11],.left_thigh=indices[12],.left_shin=indices[13],.left_foot=indices[14]};
 /* 209D30 treats the literal "morph" specially: group +0C is the
  * morph-weight group index, based after all pose matrices. It is not a
  * hierarchy node named "morph". A group without weights yields no bit. */
 if(morph&&morph->weight_group>=0){
  size_t bit=scene->pose_count+(size_t)morph->weight_group;
  if(bit>=64)return EOVERFLOW;
  result.morph=UINT64_C(1)<<bit;
 }
 result.full_upper=mask(rider,full,sizeof full/sizeof full[0])|result.morph;
 result.upper=mask(rider,upper,sizeof upper/sizeof upper[0])|result.morph;
 result.neck=mask(rider,neck,sizeof neck/sizeof neck[0]);*out=result;return 0;
}
