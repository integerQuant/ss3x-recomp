#version 450
#extension GL_GOOGLE_include_directive : require
#include "native_vertex_numeric.glsl"
#include "native_fog.glsl"
layout(location=0) in vec3 position_in;
layout(location=1) in vec2 uv_in;
layout(set=0,binding=0,std140) uniform SphereInputs {
 vec4 center_radius,color_rgba,view_origin_offset,facing_parameters;
 vec4 final_transform[4],viewport_scale,viewport_bias,target_extent;
 uvec4 alpha_test;vec4 texture_extent,fog_parameters;uvec4 fog_control;vec4 fog_color;
} sphere;
layout(location=0) out vec4 primary;
layout(location=1) out vec2 uv;
layout(location=2) out float fog_factor;
void main() {
 vec4 position=vec4(0.0,0.0,0.0,1.0);
 vec3 direction;
 for(int i=0;i<3;i++){
  position[i]=native_gpu_add(native_gpu_mul(position_in[i],sphere.center_radius.w),sphere.center_radius[i]);
  direction[i]=native_gpu_add(position[i],sphere.view_origin_offset[i]);
 }
 float clip_w=native_gpu_dot(position,sphere.final_transform[3]);
 vec3 clip;
 for(int i=0;i<3;i++)clip[i]=native_gpu_dot(position,sphere.final_transform[i]);
 float reciprocal=native_gpu_reciprocal(clip_w);
 float reciprocal_root=native_gpu_reciprocal_root(native_gpu_dot3(direction,direction));
 for(int i=0;i<3;i++)direction[i]=native_gpu_mul(reciprocal_root,direction[i]);
 vec3 window;
 for(int i=0;i<3;i++){
  float scaled=native_gpu_mul(clip[i],sphere.viewport_scale[i]);
  window[i]=native_gpu_add(native_gpu_mul(scaled,reciprocal),sphere.viewport_bias[i]);
 }
 float facing=native_gpu_dot3(direction,position_in);
 facing=native_gpu_max(facing,0.0);
 float square=native_gpu_mul(facing,facing);
 float cube=native_gpu_mul(facing,square);
 float weighted=native_gpu_add(native_gpu_mul(cube,sphere.facing_parameters.x),sphere.facing_parameters.y);
 primary=vec4(sphere.color_rgba.rgb,native_gpu_mul(sphere.color_rgba.a,weighted));
 for(int lane=0;lane<4;lane++)primary[lane]=isnan(primary[lane])?1.0:clamp(primary[lane],0.0,1.0);
 fog_factor=native_fog_factor(clip_w,sphere.fog_parameters,sphere.fog_control);
 uv=uv_in;
 gl_Position=native_gpu_window_clip(window,clip_w,sphere.target_extent.xy);
}
