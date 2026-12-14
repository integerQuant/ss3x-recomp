#include "frontend/riders/character_camera.h"
#include "services/game/game_camera.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include "frontend/scenes/direction.h"
#include "scripts/actions/math.h"
#include <xmmintrin.h>
#include <string.h>

static __m128 product(__m128 a,__m128 b)
{__asm__ volatile("mulps %1,%0":"+x"(a):"x"(b));return a;}
static __m128 sum(__m128 a,__m128 b)
{__asm__ volatile("addps %1,%0":"+x"(a):"x"(b));return a;}
static __m128 reduce(__m128 a)
{a=sum(a,_mm_shuffle_ps(a,a,0xb1));return sum(a,_mm_shuffle_ps(a,a,0x4e));}

/* 202240: ordinary native quaternion result, preserving both trace branches
 * and the stored F32 boundaries of the original PC24 arithmetic. */
static void quaternion(float q[4],const float m[16])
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

/* 5B0D0 ->63C40/641D0/62600. Matrix, quaternion and view are real native
 * values; original numeric addresses are evidence only. No FP mode window. */
int ssx3_fe_camera_look_at(struct ssx3_native_game_camera *camera,
 const struct ssx3_render_world *world,const float eye[4],const float target[4])
{
 if(!camera||!world||!eye||!target)return 0;
 float source_eye[4],source_target[4],plane[4];
 memcpy(source_eye,eye,sizeof source_eye);memcpy(source_target,target,sizeof source_target);
 source_eye[3]=source_target[3]=1.0f;
 ssx3_native_sse_sub4(plane,source_target,source_eye);
 float z=plane[2];plane[2]=0.0f;
 __m128 p=_mm_loadu_ps(plane),square=reduce(product(p,p)),root;
 __asm__ volatile("sqrtps %1,%0":"=x"(root):"x"(square));
 float horizontal=_mm_cvtss_f32(root);
 float pitch=ssx3_native_original_negate_f32(ssx3_action_atan(ssx3_native_original_div_f32(z,horizontal)));
 float yaw=0.0f;
 static const float x_axis[4]={1,0,0,0},y_axis[4]={0,1,0,0},z_axis[3]={0,0,1};
 if(ssx3_native_original_compare_f32(horizontal,0.0f)==SSX3_NUM_GREATER){
  float side=_mm_cvtss_f32(reduce(product(p,_mm_loadu_ps(y_axis))));
  int positive=ssx3_native_original_compare_f32(side,0.0f)==SSX3_NUM_GREATER;
  float angle=ssx3_menu_direction_angle_between(plane,x_axis);
  yaw=positive?angle:ssx3_native_original_sub_f32(0x1.921fb6p+2f,angle);
 }
 float matrix[16];memcpy(matrix,world->identity_matrix,sizeof matrix);
 ssx3_native_matrix_append_translation(matrix,source_eye);
 if(!ssx3_native_matrix_rotate_axis(matrix,y_axis,ssx3_native_original_negate_f32(pitch),world->homogeneous_origin)||
    !ssx3_native_matrix_rotate_axis(matrix,z_axis,ssx3_native_original_negate_f32(yaw),world->homogeneous_origin))return 0;
 float q[4];quaternion(q,matrix);
 memcpy(camera->position,matrix+12,sizeof camera->position);
 for(unsigned i=0;i<3;i++)camera->orientation[i]=ssx3_native_original_negate_f32(q[i]);
 camera->orientation[3]=q[3];
 ssx3_native_game_camera_update_view(camera,world->game_camera_basis);
 for(unsigned i=0;i<3;i++)camera->reference_vector[i]=camera->view[2+i*4];
 camera->reference_vector[3]=0.0f;
 return 1;
}
