#include "scene/lighting/accumulate.h"
#include "scene/lighting/weight.h"
#include "scene/mesh/owner.h"
#include "services/numeric/renderer_numeric.h"

/* 1B4100, reached through 1B42C0. Hex literals retain the exact original F32
 * constants. Each update follows the original RGB lane and store order. */
void ssx3_scene_light_accumulate(struct ssx3_quadratic_lighting *out,
 const float rgb[3],float scale,const float direction[3])
{
 const float k60=0x1.05f8d2p+0f,k64=0x1.b7570cp-1f,k68=0x1.7c7ae2p-1f;
 const float k6c=0x1.b7570cp-2f,k70=0x1.fb4e54p-3f,k74=0x1.c5bf8cp-1f;
 const float k78=0x1.17b13ap-1f,k7c=0x1.42f61ep-2f,k80=0x1.17b13ap+0f;
 const float k84=0x1.f45458p-2f,k88=0x1.20dd82p-2f;
 float x=direction[0],y=direction[1],z=direction[2];
 float z_basis=ssx3_native_original_light_z_basis(z);
 float xy_basis=ssx3_native_original_light_xy_basis(x,y);
 for(unsigned lane=0;lane<3;lane++) {
  float p=ssx3_native_original_mul_f32(scale,rgb[lane]);
  float a10=ssx3_native_original_mul_f32(p,k88);
  float t=ssx3_native_original_mul_f32(p,k84);
  float a14=ssx3_native_original_mul_f32(t,y);
  float a18=ssx3_native_original_mul_f32(t,z);
  float a1c=ssx3_native_original_mul_f32(t,x);
  t=ssx3_native_original_mul_f32(p,k80);
  float t4=ssx3_native_original_mul_f32(t,x);
  float a20=ssx3_native_original_mul_f32(t4,y);
  float a24=ssx3_native_original_mul3_f32(t,y,z);
  float a2c=ssx3_native_original_mul_f32(t4,z);
  t=ssx3_native_original_mul_f32(p,k7c);
  float a28=ssx3_native_original_mul_f32(z_basis,t);
  t=ssx3_native_original_mul_f32(p,k78);
  float a30=ssx3_native_original_mul_f32(xy_basis,t);
  out->constant[lane]=ssx3_native_original_light_constant_add(a10,k74,a28,k70,out->constant[lane]);
  t=ssx3_native_original_mul_f32(a30,k6c);
  out->squared[0][lane]=ssx3_native_original_add_f32(t,out->squared[0][lane]);
  out->squared[1][lane]=ssx3_native_original_sub_f32(out->squared[1][lane],t);
  out->squared[2][lane]=ssx3_native_original_mul_add_f32(a28,k68,out->squared[2][lane]);
  out->cross_xy_zx_yz[0][lane]=ssx3_native_original_mul_add_f32(a20,k64,out->cross_xy_zx_yz[0][lane]);
  out->cross_xy_zx_yz[1][lane]=ssx3_native_original_mul_add_f32(a2c,k64,out->cross_xy_zx_yz[1][lane]);
  out->cross_xy_zx_yz[2][lane]=ssx3_native_original_mul_add_f32(a24,k64,out->cross_xy_zx_yz[2][lane]);
  out->linear[0][lane]=ssx3_native_original_mul_add_f32(a1c,k60,out->linear[0][lane]);
  out->linear[1][lane]=ssx3_native_original_mul_add_f32(a14,k60,out->linear[1][lane]);
  out->linear[2][lane]=ssx3_native_original_mul_add_f32(a18,k60,out->linear[2][lane]);
 }
}

/* 1B5660 uses the actual normalized point/spot direction rather than the
 * differently rounded scoring direction. It clamps intensity before creating
 * RGB in source blue/green/red evaluation order. */
void ssx3_scene_light_apply(struct ssx3_quadratic_lighting *out,
 const struct ssx3_scene_light *light,const float point[3])
{
 if(light->subtype!=1 && light->subtype!=2)return;
 float direction[4],distance,reciprocal,cosine;
 int accepted=light->subtype==1?
  ssx3_scene_spot_direction(&light->range,point,direction,&distance,&reciprocal,&cosine):
  ssx3_scene_point_direction(&light->range,point,direction,&distance,&reciprocal);
 if(!accepted)return;
 if(light->subtype==1) {
  enum ssx3_numeric_order outer=ssx3_native_original_compare_f32(cosine,light->outer_cone);
  if(outer==SSX3_NUM_LESS || outer==SSX3_NUM_UNORDERED)return;
 }
 float fade=ssx3_native_original_scene_light_fade(light->range.radius,distance);
 float intensity=ssx3_native_original_scene_light_base(reciprocal,light->distance_exponent,light->scale,fade);
 if(light->subtype==1) {
  enum ssx3_numeric_order inner=ssx3_native_original_compare_f32(cosine,light->inner_cone);
  if(inner==SSX3_NUM_LESS || inner==SSX3_NUM_UNORDERED) {
   intensity=ssx3_native_original_scene_light_power_mul(light->inner_cone,light->cone_exponent,intensity);
   intensity=ssx3_native_original_scene_light_cone_mix(cosine,light->outer_cone,light->inner_cone,intensity);
  } else intensity=ssx3_native_original_scene_light_power_mul(cosine,light->cone_exponent,intensity);
 }
 /* 16E30's two FCOMPs short-circuit in this order, including unordered. */
 if(ssx3_native_original_compare_f32(intensity,0.0f)==SSX3_NUM_LESS)intensity=0.0f;
 else if(ssx3_native_original_compare_f32(intensity,5.0f)==SSX3_NUM_GREATER)intensity=5.0f;
 else intensity=ssx3_native_original_load_store_f32(intensity);
 float color[3];
 color[2]=ssx3_native_original_mul_f32(intensity,light->color_rgb[2]);
 color[1]=ssx3_native_original_mul_f32(intensity,light->color_rgb[1]);
 color[0]=ssx3_native_original_mul_f32(intensity,light->color_rgb[0]);
 ssx3_scene_light_accumulate(out,color,1.0f,direction);
}

void ssx3_scene_lights_apply_four(struct ssx3_quadratic_lighting *out,
 const struct ssx3_scene_light *const *lights,uint32_t count,const float point[3])
{
 const struct ssx3_scene_light *selected[4];
 ssx3_scene_light_select_four(lights,count,point,selected);
 for(unsigned i=0;i<4;i++)if(selected[i])ssx3_scene_light_apply(out,selected[i],point);
}
