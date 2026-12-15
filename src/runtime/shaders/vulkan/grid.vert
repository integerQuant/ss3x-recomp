#version 450
#extension GL_GOOGLE_include_directive : require
#include "vertex_numeric.glsl"
#include "fog.glsl"
/* Programs 20, 17 and 18 share the semantic grid source. The last field is
 * decoded by the native input owner from the original two-component S1 data. */
layout(location=0) in vec3 position_in;
layout(location=1) in vec2 uv_in;
layout(location=2) in vec3 normal_in;
layout(location=3) in vec2 lightmap_in;
layout(constant_id=1) const uint grid_variant=0u;
layout(set=0,binding=0,std140) uniform GridInputs {
 vec4 final_transform[4],viewport_scale,viewport_bias;
 vec4 projected_uv_rows[2],parameters,reserved;
 vec4 target_extent;
 uvec4 alpha_test;
 vec4 texture_extent;
 vec4 fog_parameters;
 uvec4 fog_control;
} grid;
layout(location=0) out vec4 primary;
layout(location=1) out vec2 uv;
layout(location=2) out float fog_distance;
layout(location=3) out vec2 lightmap_uv;
layout(location=4) out vec2 reflection_uv;
void main() {
 vec4 position=vec4(position_in,1.0);
 float clip_w=native_gpu_dot(position,grid.final_transform[3]);
 vec3 clip;
 for(int i=0;i<3;i++)clip[i]=native_gpu_dot(position,grid.final_transform[i]);
 float reciprocal=native_gpu_reciprocal(clip_w);
 vec3 window,scaled;
 for(int i=0;i<3;i++){
  scaled[i]=native_gpu_mul(clip[i],grid.viewport_scale[i]);
  window[i]=native_gpu_add(native_gpu_mul(scaled[i],reciprocal),grid.viewport_bias[i]);
 }
 if(grid_variant==2u){
  uv=vec2(native_gpu_dot(position,grid.projected_uv_rows[0]),
          native_gpu_dot(position,grid.projected_uv_rows[1]));
  lightmap_uv=vec2(0.0);
 }else{
  uv=vec2(native_gpu_mul(uv_in.x,grid.parameters.x),native_gpu_mul(uv_in.y,grid.parameters.x));
  lightmap_uv=lightmap_in;
 }
 reflection_uv=vec2(0.0);
 if(grid_variant==1u){
  vec3 transformed_normal;
  for(int i=0;i<3;i++)transformed_normal[i]=native_gpu_dot3(normal_in,grid.final_transform[i].xyz);
  float nrsq=native_gpu_reciprocal_root(native_gpu_dot3(transformed_normal,transformed_normal));
  vec3 n,view;
  float vrsq=native_gpu_reciprocal_root(native_gpu_dot3(clip,clip));
  for(int i=0;i<3;i++){
   n[i]=native_gpu_mul(transformed_normal[i],nrsq);
   view[i]=native_gpu_mul(clip[i],vrsq);
  }
  float facing=native_gpu_dot3(view,n);
  for(int i=0;i<2;i++){
   float component=native_gpu_mul(view[i],facing);
   reflection_uv[i]=native_gpu_add(native_gpu_mul(component,-grid.parameters.y),grid.parameters.y);
  }
 }
 /* Original unwritten primary result defaults to (0,0,0,1). */
 primary=vec4(0.0,0.0,0.0,1.0);
 float fade_distance=grid_variant==2u?native_gpu_mul(clip_w,0.5):clip_w;
 fog_distance=native_fog_factor(fade_distance,grid.fog_parameters,grid.fog_control);
 gl_Position=native_gpu_geometry_clip(window,scaled,clip_w,grid.target_extent);
}
