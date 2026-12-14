#include "scene/lighting/distance.h"
#include "services/numeric/renderer_numeric.h"

/* 151B00: the three coordinate differences and radius square each have an
 * F32 store; the products and adds in each dot do not. */
int ssx3_scene_light_distance(const struct ssx3_scene_light_range *light,
 const float point[3],float *distance,float *reciprocal,float *cosine)
{
 float radius_squared=ssx3_native_original_mul_f32(light->radius,light->radius);
 float delta[3];
 delta[0]=ssx3_native_original_sub_f32(light->position[0],point[0]);
 delta[1]=ssx3_native_original_sub_f32(light->position[1],point[1]);
 delta[2]=ssx3_native_original_sub_f32(light->position[2],point[2]);
 float squared=ssx3_native_original_dot3_zyx(delta,delta);
 /* Original FCOMP accepts equality, less-than and unordered. */
 if(ssx3_native_original_compare_f32(squared,radius_squared)==SSX3_NUM_GREATER)return 0;
 float d,inv;
 /* FUCOMPP chooses the special path only on ordered equality with zero. */
 if(ssx3_native_float_equal(0.0f,squared))d=inv=1.0f;
 else {
  d=ssx3_native_original_sqrt_f32(squared);
  inv=ssx3_native_original_div_f32(1.0f,d);
 }
 if(cosine) {
  float dot=ssx3_native_original_dot3_zyx(delta,light->direction);
  dot=ssx3_native_original_negate_f32(dot);
  *cosine=ssx3_native_original_mul_f32(dot,inv);
 }
 *distance=d;*reciprocal=inv;
 return 1;
}

static int coefficient_direction(const struct ssx3_scene_light_range *light,
 const float point[3],float direction[4],float *distance,float *reciprocal,
 float *cosine,int spot)
{
 float radius_squared=ssx3_native_original_mul_f32(light->radius,light->radius);
 float delta[3];
 delta[0]=ssx3_native_original_sub_f32(light->position[0],point[0]);
 delta[1]=ssx3_native_original_sub_f32(light->position[1],point[1]);
 delta[2]=ssx3_native_original_sub_f32(light->position[2],point[2]);
 float squared=ssx3_native_original_dot3_zyx(delta,delta);
 if(ssx3_native_original_compare_f32(squared,radius_squared)==SSX3_NUM_GREATER)return 0;
 float d,inv;
 if(spot && ssx3_native_float_equal(0.0f,squared))d=inv=1.0f;
 else {
  d=ssx3_native_original_sqrt_f32(squared);
  inv=ssx3_native_original_div_f32(1.0f,d);
 }
 /* Point writes the scalar outputs before normalization; all outputs are
  * distinct native caller locals, matching the converted source caller. */
 if(!spot) {*distance=d;*reciprocal=inv;}
 float unit[3];
 unit[0]=ssx3_native_original_mul_f32(inv,delta[0]);
 unit[1]=ssx3_native_original_mul_f32(inv,delta[1]);
 unit[2]=ssx3_native_original_mul_f32(inv,delta[2]);
 if(spot) {
  float dot=ssx3_native_original_dot3_zyx(unit,light->direction);
  *cosine=ssx3_native_original_negate_f32(dot);
  *distance=d;*reciprocal=inv;
 }
 direction[0]=unit[0];direction[1]=unit[1];direction[2]=unit[2];direction[3]=1.0f;
 return 1;
}
int ssx3_scene_point_direction(const struct ssx3_scene_light_range *light,
 const float point[3],float direction[4],float *distance,float *reciprocal)
{return coefficient_direction(light,point,direction,distance,reciprocal,0,0);}
int ssx3_scene_spot_direction(const struct ssx3_scene_light_range *light,
 const float point[3],float direction[4],float *distance,float *reciprocal,float *cosine)
{return coefficient_direction(light,point,direction,distance,reciprocal,cosine,1);}
