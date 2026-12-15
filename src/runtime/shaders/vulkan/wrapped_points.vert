#version 450
#extension GL_GOOGLE_include_directive : require
#include "vertex_numeric.glsl"
#include "fog.glsl"
layout(location=0) in vec3 position_in;
layout(set=0,binding=0,std140) uniform CommonInputs {
 vec4 common_prefix[10],target_extent;
 uvec4 alpha_test;
 vec4 texture_extent,fog_parameters;
 uvec4 fog_control;
 vec4 fog_color;
} frame_input;
layout(set=0,binding=4,std140) uniform WrappedInputs {
 vec4 offset,color,lower_bound_size,upper_bound;
 vec4 local_transform[4],final_transform[4];
 vec4 point_size_denominator,viewport_scale,viewport_bias;
} effect;
layout(location=0) out vec4 primary;
layout(location=2) out float fog_factor;
void main() {
 vec4 position=vec4(0.0,0.0,0.0,1.0);
 for (int i=0;i<3;i++) {
  float shifted=native_gpu_add(position_in[i],effect.offset[i]);
  float below=native_gpu_less(shifted,effect.lower_bound_size[i])?1.0:0.0;
  float wrapped=native_gpu_add(shifted,below);
  float above=!native_gpu_less(wrapped,effect.upper_bound[i])?1.0:0.0;
  position[i]=native_gpu_add(wrapped,-above);
 }
 vec4 local,clip;
 for (int i=0;i<4;i++) local[i]=native_gpu_dot(position,effect.local_transform[i]);
 for (int i=0;i<4;i++) clip[i]=native_gpu_dot(local,effect.final_transform[i]);
 float reciprocal=native_gpu_reciprocal(clip.w);
 vec3 window;
 for (int i=0;i<3;i++) {
  float scaled=native_gpu_mul(clip[i],effect.viewport_scale[i]);
  window[i]=native_gpu_add(native_gpu_mul(scaled,reciprocal),effect.viewport_bias[i]);
 }
 float denominator=native_gpu_dot(local,effect.point_size_denominator);
 float diameter=native_gpu_mul(effect.lower_bound_size.w,native_gpu_unclamped_reciprocal(denominator))*frame_input.target_extent.z;
 vec4 color=effect.color.yzwx;
 for(int i=0;i<4;i++) primary[i]=isnan(color[i])?1.0:clamp(color[i],0.0,1.0);
 fog_factor=native_fog_factor(clip.w,frame_input.fog_parameters,frame_input.fog_control);
 gl_Position=native_gpu_particle_clip(window,clip.w,denominator,diameter,frame_input.target_extent,gl_PointSize);
}
