#version 450
#extension GL_GOOGLE_include_directive : require
#include "vertex_numeric.glsl"
#include "fog.glsl"
/* Source variants: lit, color, lit/reflected, color/reflected, shadow. Final
 * material combiners are separate native fragment algorithms. */
layout(constant_id=1) const uint patch_variant=0u;
layout(location=0) in vec3 position_in;
layout(location=1) in vec3 normal_in;
layout(location=2) in vec3 reflection_normal_in;
layout(location=3) in vec4 color_in;
layout(location=4) in vec2 uv_in;
layout(set=0,binding=0,std140) uniform RasterInputs {
 vec4 prefix[8],viewport_scale,viewport_bias,target_extent;
 uvec4 alpha_test;
 vec4 texture_extent,fog_parameters;
 uvec4 fog_control;
} raster;
layout(set=0,binding=4,std140) uniform PatchInputs {
 vec4 world_rows[3],clip_rows[4];
 vec4 lighting_constant,lighting_squared[3];
 vec4 lighting_cross_xy_zx_yz[3],lighting_linear[3];
 vec4 uv_scale_offset,color_scale_bias,blend;
} terrain;
layout(location=0) out vec4 primary;
layout(location=1) out vec2 uv;
layout(location=2) out float fog_factor;
layout(location=3) out vec2 reflection_uv;
void main() {
 vec4 position=vec4(position_in,1.0),clip;
 for(int i=0;i<4;i++)clip[i]=native_gpu_dot(position,terrain.clip_rows[i]);
 if(patch_variant==0u || patch_variant==2u) {
  vec3 n;
  if(patch_variant==0u) {
   for(int i=0;i<3;i++)n[i]=native_gpu_dot3(normal_in,terrain.world_rows[i].xyz);
   float inverse=native_gpu_reciprocal_root(native_gpu_dot3(n,n));
   for(int i=0;i<3;i++)n[i]=native_gpu_mul(n[i],inverse);
  } else n=normal_in;
  vec3 square,cross;
  for(int i=0;i<3;i++)square[i]=native_gpu_mul(n[i],n[i]);
  cross.x=native_gpu_mul(n.x,n.y);cross.y=native_gpu_mul(n.z,n.x);cross.z=native_gpu_mul(n.y,n.z);
  for(int lane=0;lane<4;lane++) {
   float value=terrain.lighting_constant[lane];
   for(int i=0;i<3;i++)value=native_gpu_add(native_gpu_mul(terrain.lighting_squared[i][lane],square[i]),value);
   for(int i=0;i<3;i++)value=native_gpu_add(native_gpu_mul(terrain.lighting_cross_xy_zx_yz[i][lane],cross[i]),value);
   for(int i=0;i<3;i++)value=native_gpu_add(native_gpu_mul(terrain.lighting_linear[i][lane],n[i]),value);
   float scale=lane==3?terrain.color_scale_bias.z:terrain.color_scale_bias.x;
   float bias=lane==3?terrain.color_scale_bias.w:terrain.color_scale_bias.y;
   primary[lane]=native_gpu_add(native_gpu_mul(value,scale),bias);
  }
 } else {
  for(int i=0;i<3;i++)primary[i]=native_gpu_add(color_in[i],color_in[i]);
  primary.a=patch_variant==3u?terrain.blend.w:native_gpu_mul(terrain.blend.w,color_in.a);
 }
 for(int i=0;i<4;i++)primary[i]=isnan(primary[i])?1.0:clamp(primary[i],0.0,1.0);
 uv.x=native_gpu_add(native_gpu_mul(uv_in.x,terrain.uv_scale_offset.x),terrain.uv_scale_offset.y);
 uv.y=native_gpu_add(native_gpu_mul(uv_in.y,terrain.uv_scale_offset.x),terrain.uv_scale_offset.z);
 reflection_uv=vec2(0.0);
 if(patch_variant==2u || patch_variant==3u) {
  vec3 view=clip.xyz,n;
  for(int i=0;i<3;i++)n[i]=native_gpu_dot3(reflection_normal_in,terrain.clip_rows[i].xyz);
  float vi=native_gpu_reciprocal_root(native_gpu_dot3(view,view));
  float ni=native_gpu_reciprocal_root(native_gpu_dot3(n,n));
  for(int i=0;i<3;i++){view[i]=native_gpu_mul(view[i],vi);n[i]=native_gpu_mul(n[i],ni);}
  float d=native_gpu_dot3(view,n);
  for(int i=0;i<2;i++) {
   float t=native_gpu_add(native_gpu_mul(n[i],terrain.uv_scale_offset.w),native_gpu_mul(view[i],d));
   reflection_uv[i]=native_gpu_add(native_gpu_mul(t,-terrain.color_scale_bias.x),terrain.color_scale_bias.x);
  }
 }
 float fog_distance=patch_variant==4u?terrain.blend.x:clip.w;
 fog_factor=native_fog_factor(fog_distance,raster.fog_parameters,raster.fog_control);
 float reciprocal=native_gpu_reciprocal(clip.w);vec3 window,scaled;
 for(int i=0;i<3;i++) {
  scaled[i]=native_gpu_mul(clip[i],raster.viewport_scale[i]);
  window[i]=native_gpu_add(native_gpu_mul(scaled[i],reciprocal),raster.viewport_bias[i]);
 }
 gl_Position=native_gpu_geometry_clip(window,scaled,clip.w,raster.target_extent);
}
