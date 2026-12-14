#include "player/animation/initial_pose.h"
#include "player/animation/initial_animation.h"
#include "player/animation/pose_binding.h"
#include "player/physics/transform.h"
#include "player/animation/process.h"
#include "frontend/animation/evaluate.h"
#include "frontend/animation/owner.h"
#include "frontend/animation/select.h"
#include "frontend/scenes/mesh_scene.h"
#include "frontend/scenes/scene_pose.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/owner.h"
#include <errno.h>
#include <string.h>
static void conjugate(float out[4],const float input[4])
{
 for(unsigned i=0;i<3;i++)out[i]=ssx3_native_original_negate_f32(input[i]);
 out[3]=input[3];
}
int ssx3_player_initial_pose_capture(struct ssx3_player_initial_pose *out,
 struct ssx3_player_initial_animation *rider,const struct ssx3_player_pose_binding *binding,
 struct ssx3_menu_mesh_scene *scene,struct ssx3_animation_process *process,
 const struct ssx3_menu_animation_catalog *catalog,struct ssx3_game_random *random,
 uint32_t mask,const float identity[8],const float axis[4],const struct ssx3_render_world *world)
{
 if(!out||!rider||!rider->animation||!rider->player||!binding||!scene||!process||
    !catalog||!random||!identity||!axis||!world||out->started)return EINVAL;
 if(rider->animation->scene!=scene)return EINVAL;
 const int32_t bones[]={binding->board_child,binding->right_foot,binding->left_foot,
  binding->head,binding->middle_spine,binding->hips};
 if(!scene->bone_transforms)return EINVAL;
 for(unsigned i=0;i<6;i++)if(bones[i]<0||(size_t)bones[i]>=scene->pose_count)return ENODATA;
 out->started=1;
 float roots[2][8];memcpy(roots[0],identity,sizeof roots[0]);memcpy(roots[1],identity,sizeof roots[1]);
 if(!ssx3_menu_scene_compose_pose(scene,(const float (*)[8])roots,world)){out->failure=EIO;return out->failure;}
 float inverse[8];ssx3_player_transform_inverse(inverse,scene->bone_transforms[bones[0]],
  world->homogeneous_origin,world->zero_vector);
 ssx3_player_transform_multiply(out->right_foot_relative,inverse,scene->bone_transforms[bones[1]],world->homogeneous_origin);
 ssx3_player_transform_multiply(out->left_foot_relative,inverse,scene->bone_transforms[bones[2]],world->homogeneous_origin);
 conjugate(out->head_inverse,scene->bone_transforms[bones[3]]+4);
 conjugate(out->spine_inverse,scene->bone_transforms[bones[4]]+4);
 conjugate(out->hips_inverse,scene->bone_transforms[bones[5]]+4);
 ssx3_menu_animation_owner_reset(rider->animation,identity);
 /* 200D0 writes origin and the quaternion for the real process axis and -pi. */
 memcpy(rider->animation->transform,world->homogeneous_origin,4*sizeof(float));
 float angle=ssx3_native_original_negate_f32(0x1.921fb6p+1f);
 float half=ssx3_native_original_mul_f32(angle,0.5f),cosine,sine;
 if(!ssx3_native_original_sincos_f32(half,&cosine,&sine)){out->failure=EDOM;return out->failure;}
 for(int i=2;i>=0;i--)rider->animation->transform[4+i]=ssx3_native_original_mul_f32(sine,axis[i]);
 rider->animation->transform[7]=cosine;rider->animation->transform_enabled=1;
 uint32_t selected,result;
 enum ssx3_menu_animation_select_result select=ssx3_menu_animation_select(catalog,5,mask,random,&selected);
 if(select!=SSX3_MENU_ANIMATION_SELECTED){out->failure=select==SSX3_MENU_ANIMATION_DIVIDE_BY_ZERO?EDOM:EINVAL;return out->failure;}
 if(!ssx3_animation_process_apply(process,rider->animation,5,selected,0,-1.0f,identity,&result)){out->failure=EIO;return out->failure;}
 enum ssx3_menu_animation_eval_result evaluated=ssx3_menu_animation_evaluate(rider->animation);
 if(evaluated!=SSX3_MENU_ANIMATION_EVAL_OK){out->failure=ssx3_menu_animation_eval_error(rider->animation,evaluated,EIO,EIO);return out->failure;}
 if(!ssx3_menu_scene_compose_pose(scene,(const float (*)[8])roots,world)){out->failure=EIO;return out->failure;}
 conjugate(out->turned_head_inverse,scene->bone_transforms[bones[3]]+4);
 conjugate(out->turned_spine_inverse,scene->bone_transforms[bones[4]]+4);
 conjugate(out->turned_hips_inverse,scene->bone_transforms[bones[5]]+4);
 return 0;
}
