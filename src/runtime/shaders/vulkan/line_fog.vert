#version 450
#extension GL_GOOGLE_include_directive : require
#include "vertex_numeric.glsl"
#include "fog.glsl"
layout(set=0,binding=0,std140) uniform LineInputs {
 vec4 unused_first_transform[4],final_transform[4];
 vec4 viewport_scale,viewport_bias,target_extent;
 uvec4 alpha_test;
 vec4 texture_extent,fog_parameters;
 uvec4 fog_control;
 vec4 fog_color;
} line;
layout(location=0) in vec3 position_in;
layout(location=1) in vec4 color_in;
layout(location=0) out vec4 primary;
layout(location=2) out float fog_factor;
void main() {
 vec4 position=vec4(position_in,1.0),clip;
 for(int i=0;i<4;i++)clip[i]=native_gpu_dot(position,line.final_transform[i]);
 float inverse=native_gpu_reciprocal(clip.w);
 vec3 window,scaled;
 for(int i=0;i<3;i++) {
  scaled[i]=native_gpu_mul(clip[i],line.viewport_scale[i]);
  window[i]=native_gpu_add(native_gpu_mul(scaled[i],inverse),line.viewport_bias[i]);
 }
 for(int i=0;i<4;i++)primary[i]=isnan(color_in.bgra[i])?1.0:clamp(color_in.bgra[i],0.0,1.0);
 fog_factor=native_fog_factor(clip.w,line.fog_parameters,line.fog_control);
 gl_Position=native_gpu_geometry_clip(window,scaled,clip.w,line.target_extent);
}
