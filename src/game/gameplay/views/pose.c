#include "gameplay/views/pose.h"
#include "gameplay/views/position.h"
#include "player/state/owner.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/mesh_scene.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include "services/game/game_camera.h"
#include "frontend/scenes/direction.h"
#include "scripts/actions/math.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
void ssx3_game_view_matrix_orientation(float q[4],const float m[16])
{
 double trace=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(m[5]),m[0]);
 trace=ssx3_native_pc24_add_memory_extended(trace,m[10]);
 float stored=ssx3_native_pc24_store_extended(trace);
 if(ssx3_native_original_compare_f32(stored,0.0f)==SSX3_NUM_GREATER){
  float root=ssx3_native_original_sqrt_f32(ssx3_native_original_add_f32(stored,1.0f));
  q[3]=ssx3_native_original_mul_f32(root,0.5f);
  float scale=ssx3_native_original_div_f32(0.5f,root);
  q[0]=ssx3_native_original_sub_mul_f32(m[6],m[9],scale);
  q[1]=ssx3_native_original_sub_mul_f32(m[8],m[2],scale);
  q[2]=ssx3_native_original_sub_mul_f32(m[1],m[4],scale);
  return;
 }
 unsigned i=ssx3_native_original_compare_f32(m[5],m[0])==SSX3_NUM_GREATER?1u:0u;
 if(ssx3_native_original_compare_f32(m[10],m[i*5])==SSX3_NUM_GREATER)i=2;
 unsigned j=(i+1)%3,k=(j+1)%3;
 double difference=ssx3_native_pc24_sub_extended(m[i*5],m[j*5]);
 difference=ssx3_native_pc24_sub_memory_extended(difference,m[k*5]);
 float root=ssx3_native_original_sqrt_f32(ssx3_native_pc24_add_store(difference,1.0f));
 q[i]=ssx3_native_original_mul_f32(root,0.5f);
 float scale=root;
 if(ssx3_native_original_compare_f32(root,0.0f)!=SSX3_NUM_EQUAL)scale=ssx3_native_original_div_f32(0.5f,root);
 q[3]=ssx3_native_original_sub_mul_f32(m[k+j*4],m[j+k*4],scale);
 q[j]=ssx3_native_original_add_mul_f32(m[i+j*4],m[j+i*4],scale);
 q[k]=ssx3_native_original_add_mul_f32(m[i+k*4],m[k+i*4],scale);
}

static __m128 reduction(__m128 x){__m128 y=_mm_shuffle_ps(x,x,0xb1);x=_mm_add_ps(x,y);return _mm_add_ps(x,_mm_shuffle_ps(x,x,0x4e));}
static float project_length(__m128 a,__m128 b){__m128 m=_mm_mul_ps(a,b);return _mm_cvtss_f32(reduction(m));}
static float store(double x){return ssx3_native_pc24_store_extended(x);}
static float mul(float a,float b){return store(ssx3_native_pc24_mul_pair_extended(a,b));}
static float lerp(float old,float next,float w){double a=ssx3_native_pc24_mul_pair_extended(old,w);double b=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(1.0f,w),next);return store(ssx3_native_pc24_add_registers(a,b));}
static int gt(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_GREATER;}
static int lt(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_LESS;}
static int rotation_matrix(float m[16],const struct ssx3_render_world *world,float yaw,float pitch)
{
 memcpy(m,world->identity_matrix,16*sizeof(float));
 return ssx3_native_matrix_rotate_axis(m,world->unit_axes[1],ssx3_native_original_negate_f32(pitch),world->homogeneous_origin)&&
  ssx3_native_matrix_rotate_axis(m,world->unit_axes[2],ssx3_native_original_negate_f32(yaw),world->homogeneous_origin);
}
static void angles(struct ssx3_game_view_pose *p,struct ssx3_game_view_calculation *c,const struct ssx3_render_world *world)
{
 __m128 difference=_mm_sub_ps(_mm_loadu_ps(c->target_position),_mm_loadu_ps(c->camera_position));
 float components[4];_mm_storeu_ps(components,difference);float z=components[2];components[2]=0.0f;
 __m128 horizontal=_mm_loadu_ps(components);float length=_mm_cvtss_f32(_mm_sqrt_ps(reduction(_mm_mul_ps(horizontal,horizontal))));
 p->pitch=ssx3_native_original_negate_f32(ssx3_action_atan(ssx3_native_original_div_f32(z,length)));
 p->yaw=0.0f;
 if(gt(length,0.0f)){
  float angle=ssx3_menu_direction_angle_between(components,world->unit_axes[0]);
  float side=project_length(horizontal,_mm_loadu_ps(world->unit_axes[1]));
  p->yaw=gt(side,0.0f)?angle:ssx3_native_original_sub_f32(0x1.921fb6p+2f,angle);
 }
}
static int emit_pose(struct ssx3_game_view_pose *p,struct ssx3_game_view_calculation *c,
 struct ssx3_native_game_camera *camera,const struct ssx3_render_world *world)
{
 float matrix[16];c->camera_position[3]=1.0f;
 memcpy(matrix,world->identity_matrix,sizeof matrix);ssx3_native_matrix_append_translation(matrix,c->camera_position);
 if(!ssx3_native_matrix_rotate_axis(matrix,world->unit_axes[1],ssx3_native_original_negate_f32(p->pitch),world->homogeneous_origin)||
    !ssx3_native_matrix_rotate_axis(matrix,world->unit_axes[2],ssx3_native_original_negate_f32(p->yaw),world->homogeneous_origin))return EDOM;
 float q[4];ssx3_game_view_matrix_orientation(q,matrix);memcpy(camera->position,matrix+12,sizeof camera->position);
 for(unsigned i=0;i<3;i++)camera->orientation[i]=ssx3_native_original_negate_f32(q[i]);camera->orientation[3]=q[3];return 0;
}
int ssx3_game_view_commit_raw_pose(struct ssx3_game_view_pose *p,struct ssx3_game_view_calculation *c,
 struct ssx3_native_game_camera *camera,const struct ssx3_render_world *world)
{
 if(!p||!c||!camera||!world)return EINVAL;
 angles(p,c,world);return emit_pose(p,c,camera,world);
}
int ssx3_game_view_commit_unaligned_pose(struct ssx3_game_view_pose *p,struct ssx3_game_view_position *owner,
 struct ssx3_native_game_camera *camera,const struct ssx3_render_world *world)
{
 if(!p||!owner||!owner->calculation||!camera||!world)return EINVAL;
 struct ssx3_game_view_calculation *c=owner->calculation;angles(p,c,world);
 int e=ssx3_game_view_position_guard(owner,world->unit_axes[2]);if(e)return e;
 return emit_pose(p,c,camera,world);
}
int ssx3_game_view_commit_pose(struct ssx3_game_view_pose *p,struct ssx3_game_view_position *owner,
 struct ssx3_native_game_camera *camera,const struct ssx3_render_world *world,
 float first_angle,float second_angle,float rising_weight,float falling_weight)
{
 if(!p||!owner||!owner->calculation||!owner->calculation->target.player||!camera||!world)return EINVAL;
 struct ssx3_game_view_calculation *c=owner->calculation;angles(p,c,world);
 float pitch=p->pitch;
 __m128 difference=_mm_sub_ps(_mm_loadu_ps(c->target_position),_mm_loadu_ps(c->camera_position));
 /* 66C30 passes the four actual 60AD0 settings to 66AC0. */
 float limit=lt(p->previous_pitch,pitch)?second_angle:first_angle;
 float weight=lt(p->previous_pitch,pitch)?falling_weight:rising_weight;
 p->pitch=lerp(p->previous_pitch,pitch,weight);
 float matrix[16];if(!rotation_matrix(matrix,world,p->yaw,p->pitch))return EDOM;
 float delta[4];_mm_storeu_ps(delta,difference);float angle=ssx3_menu_direction_angle_between(delta,matrix);
 limit=mul(limit,0x1.1df46ap-6f);
 if(gt(angle,limit)){
  double ratio=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(angle),limit);
  weight=store(ssx3_native_pc24_divide_registers(ssx3_native_pc24_load_extended(weight),ratio));
 }
 p->pitch=lerp(p->previous_pitch,pitch,weight);p->previous_pitch=p->pitch;
 if(!rotation_matrix(matrix,world,p->yaw,p->pitch))return EDOM;
 struct ssx3_player *player=c->target.player;
 struct ssx3_menu_mesh_scene *scene=player->scene_lifetime?ssx3_menu_scene_lifetime_scene(player->scene_lifetime):player->scene_load.scene;
 int32_t head=player->load_prefix.binding.head;
 if(!scene||!scene->bone_transforms||head<0||(size_t)head>=scene->pose_count)return ENODATA;
 __m128 axis=_mm_loadu_ps(matrix),to_head=_mm_sub_ps(_mm_loadu_ps(scene->bone_transforms[head]),_mm_loadu_ps(c->camera_position));
 float numerator=project_length(to_head,axis),denominator=project_length(axis,axis);
 __m128 target=_mm_add_ps(_mm_loadu_ps(c->camera_position),_mm_mul_ps(axis,_mm_set1_ps(ssx3_native_original_div_f32(numerator,denominator))));
 _mm_storeu_ps(c->target_position,target);
 int error=ssx3_game_view_position_guard(owner,world->unit_axes[2]);if(error)return error;
 /* 66C30 calls 66C20 (the same 642A0 guard) once more after 66AC0. */
 error=ssx3_game_view_position_guard(owner,world->unit_axes[2]);if(error)return error;
 /* 641D0 forces eye W to one, rotates the real basis and publishes the
  * native position/quaternion. It does not claim a rendered frame. */
 return emit_pose(p,c,camera,world);
}
