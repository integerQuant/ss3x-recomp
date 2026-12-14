#include "player/state/owner.h"
#include "player/physics/transform.h"
#include "player/animation/pose_math.h"
#include "frontend/scenes/mesh_scene.h"
#include "frontend/scenes/scene_pose.h"
#include "scene/mesh/palette_asset.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "scripts/actions/math.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <xmmintrin.h>

static float store(double x){return ssx3_native_pc24_store_extended(x);}
static double product(float a,float b){return ssx3_native_pc24_mul_pair_extended(a,b);}
static double plus(double a,double b){return ssx3_native_pc24_add_registers(a,b);}
static double minus(double a,double b){return ssx3_native_pc24_sub_registers(a,b);}
static int zero(float x)
{uint32_t bits;memcpy(&bits,&x,4);return (bits&UINT32_C(0x7fffffff))==0;}
static float absolute(float x)
{uint32_t bits;memcpy(&bits,&x,4);bits&=UINT32_C(0x7fffffff);memcpy(&x,&bits,4);return x;}
static __m128 sum4(__m128 v)
{v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));return _mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));}
static __m128 cross4(__m128 a,__m128 b)
{
 __m128 shuffled=_mm_shuffle_ps(b,b,0xc9),p=_mm_mul_ps(a,shuffled);
 return _mm_sub_ps(_mm_shuffle_ps(p,p,0xc9),_mm_mul_ps(shuffled,_mm_shuffle_ps(a,a,0xd2)));
}
static __m128 normalize(__m128 v,const struct ssx3_render_world *w)
{
 __m128 sq=sum4(_mm_mul_ps(v,v)),r=_mm_rsqrt_ps(sq);
 __m128 scale=_mm_sub_ps(_mm_loadu_ps(w->normalization_refinement),_mm_mul_ps(_mm_mul_ps(sq,r),r));
 scale=_mm_mul_ps(_mm_mul_ps(scale,r),_mm_loadu_ps(w->normalization_half));
 return _mm_mul_ps(scale,v);
}
static __m128 divide_length(__m128 v,float length)
{
 __m128 l=_mm_set1_ps(length),r=_mm_rcp_ps(l);
 return _mm_mul_ps(v,_mm_sub_ps(_mm_add_ps(r,r),_mm_mul_ps(_mm_mul_ps(l,r),r)));
}
static int axis_quaternion(float q[4],const float axis[4],float angle)
{
 float sine,cosine;
 if(!ssx3_native_original_sincos_f32(ssx3_native_original_mul_f32(angle,0.5f),&cosine,&sine))return EDOM;
 for(int i=2;i>=0;i--)q[i]=ssx3_native_original_mul_f32(sine,axis[i]);
 q[3]=cosine;return 0;
}
/* The original calls use both FPATAN stack orders. Keep the PC24 square,
 * subtraction and square root before the actual transcendental instruction. */
static float inverse_trig(float x,int cosine)
{
 double square=product(x,x),root=ssx3_native_pc24_sqrt_extended(minus(1.0,square));
 float result;
 if(cosine)__asm__ volatile("fldl %1; flds %2; fpatan; fstps %0":"=m"(result):"m"(root),"m"(x):"st","st(1)");
 else __asm__ volatile("flds %2; fldl %1; fpatan; fstps %0":"=m"(result):"m"(root),"m"(x):"st","st(1)");
 return result;
}
static int rotate_root(float root[8],const float axis[4],float angle)
{
 float q[4],result[4];int error=axis_quaternion(q,axis,angle);if(error)return error;
 /*1E380 and214A0 multiply the existing quaternion by the authored axis. */
 ssx3_animation_quaternion_product(result,root+4,q);memcpy(root+4,result,sizeof result);return 0;
}
/*214A0: unordered residuals survive the clamp; only ordered negatives become
 * +0. Source FUCOM equality also keeps NaN on the nonzero branch. */
static float residual(float value,float combined)
{
 double twice=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(absolute(combined)),2.0f);
 float out=store(ssx3_native_pc24_subtract_reverse_memory(twice,absolute(value)));
 if(ssx3_native_original_compare_f32(out,0.0f)==SSX3_NUM_LESS)out=0.0f;
 else if(ssx3_native_original_compare_f32(value,0.0f)==SSX3_NUM_LESS)out=ssx3_native_original_negate_f32(out);
 return out;
}
static int bend_root(const struct ssx3_player *p,const struct ssx3_menu_mesh_scene *scene,
 const struct ssx3_render_world *w,float root[8])
{
 float side=residual(p->channels[SSX3_PLAYER_BEND_278].current,p->channels[SSX3_PLAYER_BEND_284].current);
 float front=residual(p->channels[SSX3_PLAYER_BEND_260].current,p->channels[SSX3_PLAYER_BEND_284].current);
 if(!zero(front)||!zero(side)){
  float pivot[4],rotated[4];
  _mm_storeu_ps(pivot,_mm_sub_ps(_mm_mul_ps(_mm_loadu_ps(scene->bone_positions[p->load_prefix.binding.board_root]),
   _mm_loadu_ps(scene->scale)),_mm_loadu_ps(w->homogeneous_origin)));
  ssx3_animation_rotate_vector(rotated,root+4,pivot);
  _mm_storeu_ps(root,_mm_add_ps(_mm_loadu_ps(root),_mm_loadu_ps(rotated)));
  int error=rotate_root(root,w->unit_axes[0],ssx3_native_original_mul_f32(side,0x1.0c1524p-1f));if(error)return error;
  error=rotate_root(root,w->unit_axes[1],ssx3_native_original_mul_f32(front,0x1.921fb6p-1f));if(error)return error;
  _mm_storeu_ps(pivot,_mm_sub_ps(_mm_loadu_ps(w->zero_vector),_mm_loadu_ps(pivot)));
  ssx3_animation_rotate_vector(rotated,root+4,pivot);
  _mm_storeu_ps(root,_mm_add_ps(_mm_loadu_ps(root),_mm_loadu_ps(rotated)));
 }
 float roll=p->channels[SSX3_PLAYER_ROLL_2C0].current;
 if(!zero(roll)){int error=rotate_root(root,w->unit_axes[0],ssx3_native_original_mul_f32(roll,0x1.921fb6p-1f));if(error)return error;}
 double offset=product(scene->scale[0],p->channels[SSX3_PLAYER_BEND_260].current);
 float scalar=store(ssx3_native_pc24_mul_extended(offset,45.0f));
 _mm_storeu_ps(root,_mm_add_ps(_mm_loadu_ps(root),_mm_mul_ps(_mm_loadu_ps(p->surface_lateral),_mm_set1_ps(scalar))));
 return 0;
}
int ssx3_player_bent_root(const struct ssx3_player *p,const struct ssx3_menu_mesh_scene *scene,
 const struct ssx3_render_world *w,float out[8])
{
 if(!p||!scene||!w||!out||!scene->ready||!scene->bone_positions)return EINVAL;
 int32_t root=p->load_prefix.binding.board_root;if(root<0||(size_t)root>=scene->pose_count)return ENODATA;
 memcpy(out,p->motion.position,4*sizeof(float));memcpy(out+4,p->orientation,4*sizeof(float));
 return bend_root(p,scene,w,out);
}
/*202670 is the game's authored quaternion interpolation used by foot IK;
 * this adds no high-refresh presentation or animation interpolation. */
static void foot_quaternion(float out[4],const float a[4],const float b[4],float weight)
{
 double d=plus(product(b[2],a[2]),product(b[1],a[1]));
 d=plus(d,product(b[0],a[0]));float dot=store(plus(d,product(a[3],b[3])));
 float target[4];
 if(ssx3_native_original_compare_f32(dot,0.0f)==SSX3_NUM_LESS){
  for(unsigned i=0;i<4;i++)target[i]=ssx3_native_original_negate_f32(b[i]);
  dot=ssx3_native_original_negate_f32(dot);
 }else memcpy(target,b,sizeof target);
 float left,right;
 double difference=ssx3_native_pc24_sub_extended(1.0f,dot);
 /*0x3A83126F is the actual stored 0.001 threshold. Comparison of the
  * retained difference must precede an F32 spill. */
 if(difference>(double)0x1.0624dep-10f){
  float angle=inverse_trig(dot,1),sine=ssx3_native_original_sin_f32(angle);
  float first=store(ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(1.0f,weight),angle));
  left=ssx3_native_original_div_f32(ssx3_native_original_sin_f32(first),sine);
  float second=ssx3_native_original_mul_f32(angle,weight);
  right=ssx3_native_original_div_f32(ssx3_native_original_sin_f32(second),sine);
 }else{left=store(ssx3_native_pc24_sub_extended(1.0f,weight));right=weight;}
 for(unsigned i=0;i<4;i++)out[i]=store(plus(product(left,a[i]),product(right,target[i])));
}
static void transform_point(float out[4],const float transform[8],const float point[4],const struct ssx3_render_world *w)
{
 if(zero(point[3])){ssx3_animation_rotate_vector(out,transform+4,point);return;}
 float delta[4],rotated[4];_mm_storeu_ps(delta,_mm_sub_ps(_mm_loadu_ps(point),_mm_loadu_ps(w->homogeneous_origin)));
 ssx3_animation_rotate_vector(rotated,transform+4,delta);
 _mm_storeu_ps(out,_mm_add_ps(_mm_loadu_ps(rotated),_mm_loadu_ps(transform)));
}
/*210B0 consumes the actual thigh/shin/foot indices and source foot target. */
static int place_foot(struct ssx3_menu_mesh_scene *scene,const int32_t bones[3],
 const float target[8],float weight,const struct ssx3_render_world *w)
{
 float *thigh=scene->bone_transforms[bones[0]],*shin=scene->bone_transforms[bones[1]],*foot=scene->bone_transforms[bones[2]];
 uint32_t weight_bits;memcpy(&weight_bits,&weight,4);
 if(weight_bits==UINT32_C(0x3f800000))memcpy(foot,target,8*sizeof(float));
 else{
  _mm_storeu_ps(foot,_mm_add_ps(_mm_loadu_ps(foot),_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(target),_mm_loadu_ps(foot)),_mm_set1_ps(weight))));
  float q[4];foot_quaternion(q,foot+4,target+4,weight);memcpy(foot+4,q,sizeof q);
 }
 float local[8],end[4];
 _mm_storeu_ps(local,_mm_mul_ps(_mm_loadu_ps(scene->bone_positions[bones[1]]),_mm_loadu_ps(scene->scale)));
 _mm_storeu_ps(end,_mm_mul_ps(_mm_loadu_ps(scene->bone_positions[bones[2]]),_mm_loadu_ps(scene->scale)));
 __m128 desired=_mm_sub_ps(_mm_loadu_ps(foot),_mm_loadu_ps(thigh));
 float squared=_mm_cvtss_f32(sum4(_mm_mul_ps(desired,desired)));
 double n=ssx3_native_pc24_subtract_reverse_memory(product(local[0],local[0]),squared);
 n=minus(n,product(end[0],end[0]));n=ssx3_native_pc24_mul_extended(n,0.5f);
 float cosine=store(ssx3_native_pc24_divide_registers(n,product(end[0],local[0])));
 if(ssx3_native_original_compare_f32(cosine,-1.0f)==SSX3_NUM_LESS)cosine=-1.0f;
 else if(ssx3_native_original_compare_f32(cosine,1.0f)==SSX3_NUM_GREATER)cosine=1.0f;
 float angle=ssx3_native_original_negate_f32(inverse_trig(cosine,1));
 local[1]=local[2]=0.0f;local[3]=1.0f;
 int error=axis_quaternion(local+4,w->unit_axes[2],angle);if(error)return error;
 float intermediate[8],computed[4];
 ssx3_player_transform_multiply(intermediate,thigh,local,w->homogeneous_origin);
 end[1]=end[2]=0.0f;end[3]=1.0f;
 transform_point(computed,intermediate,end,w);
 __m128 actual=normalize(_mm_sub_ps(_mm_loadu_ps(computed),_mm_loadu_ps(thigh)),w);
 __m128 expected=normalize(desired,w),cross=cross4(actual,expected);
 float length=_mm_cvtss_f32(_mm_sqrt_ps(sum4(_mm_mul_ps(cross,cross))));
 if(ssx3_native_original_compare_f32(length,1e-5f)==SSX3_NUM_GREATER){
  float axis[4],q[4],combined[4];_mm_storeu_ps(axis,divide_length(cross,length));
  error=axis_quaternion(q,axis,inverse_trig(length,0));if(error)return error;
  ssx3_animation_quaternion_product(combined,q,thigh+4);memcpy(thigh+4,combined,sizeof combined);
 }
 ssx3_player_transform_multiply(intermediate,thigh,local,w->homogeneous_origin);memcpy(shin,intermediate,sizeof intermediate);
 return 0;
}
static void first_axis(float out[4],const float q[4])
{
 double z=minus(product(q[0],q[2]),product(q[1],q[3]));
 out[2]=store(plus(z,z));
 double y=plus(product(q[3],q[2]),product(q[1],q[0]));out[1]=store(plus(y,y));
 double x=plus(product(q[1],q[1]),product(q[2],q[2]));
 out[0]=store(ssx3_native_pc24_subtract_reverse_memory(plus(x,x),1.0f));out[3]=0.0f;
}
/*3C700 returns a retained product, spilled by3CAB0. The vbtable-adjusted
 * source fields are actual Player+348/+34C and the hips binding+864. */
float ssx3_player_rotation_blend_target(const struct ssx3_player *p,const struct ssx3_render_world *w)
{
 float square=store(plus(product(p->rotation_348,p->rotation_348),product(p->rotation_34c,p->rotation_34c)));
 float length=store(ssx3_native_pc24_sqrt_extended(ssx3_native_pc24_load_extended(square)));
 float speed=ssx3_native_original_div_f32(length,w->player_rotation_speed_scale);
 float angle=ssx3_action_atan2(absolute(p->rotation_34c),absolute(p->rotation_348));
 float mix=ssx3_native_original_sub_f32(speed,0.3f);
 if(ssx3_native_original_compare_f32(mix,0.0f)==SSX3_NUM_LESS)mix=0.0f;
 else if(ssx3_native_original_compare_f32(mix,0.7f)==SSX3_NUM_GREATER)mix=0.7f;
 mix=ssx3_native_original_mul_f32(mix,0x1.6db6dcp+0f);
 float difference=absolute(ssx3_native_original_sub_f32(angle,0x1.921fb6p-1f));
 double ratio=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(difference),0x1.921fb6p-1f);
 float factor=store(ssx3_native_pc24_subtract_reverse_memory(ratio,1.0f));
 return store(product(factor,mix));
}
static int rotation_root(struct ssx3_player *p,const struct ssx3_menu_mesh_scene *scene,
 const struct ssx3_render_world *w,float root[8])
{
 int32_t hips=p->load_prefix.binding.hips;
 if(hips<0||(size_t)hips>=scene->pose_count)return ENODATA;
 float angle0=ssx3_native_original_add_f32(p->physics.rotation_pose.angle_offset[0],p->physics.rotation_pose.angle_current[0]);
 float angle1=ssx3_native_original_add_f32(p->physics.rotation_pose.angle_offset[1],p->physics.rotation_pose.angle_current[1]);
 float pivot[4],rotated[4];
 _mm_storeu_ps(pivot,_mm_sub_ps(_mm_mul_ps(_mm_loadu_ps(scene->bone_positions[hips]),_mm_loadu_ps(scene->scale)),
  _mm_loadu_ps(w->homogeneous_origin)));
 ssx3_animation_rotate_vector(rotated,root+4,pivot);
 _mm_storeu_ps(root,_mm_add_ps(_mm_loadu_ps(root),_mm_loadu_ps(rotated)));
 int error=rotate_root(root,w->unit_axes[2],ssx3_native_original_negate_f32(angle0));if(error)return error;
 float target=ssx3_player_rotation_blend_target(p,w);
 float step=ssx3_native_original_mul_f32(absolute(ssx3_native_original_sub_f32(p->physics.rotation_pose.axis_blend,target)),0x1.111112p-5f);
 float blend=ssx3_player_channel_approach(p->physics.rotation_pose.axis_blend,target,step);
 p->physics.rotation_pose.axis_blend=blend;
 float rest=ssx3_native_original_sub_f32(1.0f,blend),axis[4];
 _mm_storeu_ps(axis,normalize(_mm_sub_ps(_mm_mul_ps(_mm_loadu_ps(w->unit_axes[1]),_mm_set1_ps(blend)),
  _mm_mul_ps(_mm_loadu_ps(w->unit_axes[0]),_mm_set1_ps(rest))),w));
 error=rotate_root(root,axis,angle1);if(error)return error;
 _mm_storeu_ps(pivot,_mm_sub_ps(_mm_loadu_ps(w->zero_vector),_mm_loadu_ps(pivot)));
 ssx3_animation_rotate_vector(rotated,root+4,pivot);
 _mm_storeu_ps(root,_mm_add_ps(_mm_loadu_ps(root),_mm_loadu_ps(rotated)));return 0;
}
int ssx3_player_rotation_publish_root(struct ssx3_player *p,const struct ssx3_menu_mesh_scene *scene,const struct ssx3_render_world *w)
{
 if(!p||!scene||!w||!scene->bone_positions)return EINVAL;
 float root[8];memcpy(root,p->motion.position,16);memcpy(root+4,p->orientation,16);
 int e=rotation_root(p,scene,w,root);if(e)return e;
 memcpy(p->motion.position,root,16);memcpy(p->orientation,root+4,16);
 return ssx3_player_update_transform(p,w->normalization_refinement,w->normalization_half);
}
int ssx3_player_compose_pose(struct ssx3_player *p,struct ssx3_menu_mesh_scene *scene,const struct ssx3_render_world *w)
{
 if(!p||!scene||!w||!p->motion.rider||!scene->bone_positions||!scene->bone_rotations||!scene->bone_transforms)return EINVAL;
 const struct ssx3_player_pose_binding *binding=&p->load_prefix.binding;
 const int32_t bones[]={binding->board_root,binding->board_child,binding->right_thigh,binding->right_shin,binding->right_foot,
  binding->left_thigh,binding->left_shin,binding->left_foot};
 unsigned count=p->physics.submode!=13&&!zero(p->pose_feet_weight_384)?8u:2u;
 for(unsigned i=0;i<count;i++)if(bones[i]<0||(size_t)bones[i]>=scene->pose_count)return ENODATA;
 float root[8],roots[2][8];memcpy(root,p->motion.position,16);memcpy(root+4,p->orientation,16);
 int error=0;
 if(p->physics.submode==5){error=rotation_root(p,scene,w,root);if(error)return error;}
 error=bend_root(p,scene,w,root);if(error)return error;
 memcpy(roots[0],root,sizeof root);memcpy(roots[1],root,sizeof root);
 float offset=p->channels[SSX3_PLAYER_CHANNEL_18].current;
 if(p->physics.submode!=13&&!zero(offset)){
  float delta[4],rotated[4];_mm_storeu_ps(delta,_mm_mul_ps(_mm_loadu_ps(w->unit_axes[2]),_mm_set1_ps(offset)));
  ssx3_animation_rotate_vector(rotated,roots[0]+4,delta);
  _mm_storeu_ps(roots[0],_mm_add_ps(_mm_loadu_ps(roots[0]),_mm_loadu_ps(rotated)));
 }
 if(p->pose_override){
  for(unsigned i=0;i<2;i++){
   memcpy(scene->bone_positions[bones[i]],w->homogeneous_origin,16);
   memcpy(scene->bone_rotations[bones[i]],w->identity_transform+4,16);
  }
  memcpy(roots[1],p->pose_override_transform,sizeof roots[1]);
 }
 if(!ssx3_menu_scene_compose_pose(scene,(const float (*)[8])roots,w))return EIO;
 float twist=p->channels[SSX3_PLAYER_TWIST_32C].current;
 if(!zero(twist)){
  float *board=scene->bone_transforms[binding->board_root],axis[4];first_axis(axis,board+4);
  __m128 reference=_mm_loadu_ps(p->pose_twist_axis_3f0),old=_mm_loadu_ps(axis),cross=cross4(reference,old);
  float length=_mm_cvtss_f32(_mm_sqrt_ps(sum4(_mm_mul_ps(cross,cross))));
  if(ssx3_native_original_compare_f32(length,1e-8f)==SSX3_NUM_GREATER){
   _mm_storeu_ps(axis,divide_length(cross,length));
   float clamped=ssx3_native_original_compare_f32(length,1.0f)==SSX3_NUM_LESS?length:1.0f;
   /*2494B/24978 use ACOS of the cross length, including the original
    * unusual angle rule. Do not replace it with a geometric ASIN. */
   float angle=ssx3_native_original_mul_f32(inverse_trig(clamped,1),twist);
   if(ssx3_native_original_compare_f32(_mm_cvtss_f32(sum4(_mm_mul_ps(reference,old))),0.0f)==SSX3_NUM_LESS)
    angle=ssx3_native_original_negate_f32(angle);
   float q[4],combined[4];error=axis_quaternion(q,axis,angle);if(error)return error;
   ssx3_animation_quaternion_product(combined,q,board+4);memcpy(board+4,combined,sizeof combined);
  }
  if(ssx3_native_original_compare_f32(p->pose_twist_lift_388,0.0f)==SSX3_NUM_GREATER)
   _mm_storeu_ps(board,_mm_add_ps(_mm_loadu_ps(board),_mm_mul_ps(_mm_mul_ps(_mm_loadu_ps(p->surface_normal),
    _mm_set1_ps(p->pose_twist_lift_388)),_mm_set1_ps(twist))));
  float local[8],combined[8];_mm_storeu_ps(local,_mm_mul_ps(_mm_loadu_ps(scene->bone_positions[binding->board_child]),_mm_loadu_ps(scene->scale)));
  memcpy(local+4,scene->bone_rotations[binding->board_child],16);
  ssx3_player_transform_multiply(combined,board,local,w->homogeneous_origin);
  memcpy(scene->bone_transforms[binding->board_child],combined,sizeof combined);
 }
 if(p->physics.submode!=13&&!zero(p->pose_feet_weight_384)){
  float target[8];
  ssx3_player_transform_multiply(target,scene->bone_transforms[binding->board_child],p->load_prefix.pose.right_foot_relative,w->homogeneous_origin);
  error=place_foot(scene,bones+2,target,p->pose_feet_weight_384,w);if(error)return error;
  ssx3_player_transform_multiply(target,scene->bone_transforms[binding->board_child],p->load_prefix.pose.left_foot_relative,w->homogeneous_origin);
  error=place_foot(scene,bones+5,target,p->pose_feet_weight_384,w);if(error)return error;
 }
 ssx3_native_mesh_local_transform(p->board_transform,root,root+4);
 return ssx3_player_rider_collision_refresh(&p->motion);
}
