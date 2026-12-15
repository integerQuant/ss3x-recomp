#version 450
#extension GL_GOOGLE_include_directive : require
#include "vertex_numeric.glsl"
#include "fog.glsl"
layout(location=0) in vec4 cell_seed;
layout(location=1) in vec4 opacity_seed;
layout(set=0,binding=0,std140) uniform CommonInputs {
 vec4 common_prefix[10],target_extent;
 uvec4 alpha_test;
 vec4 texture_extent,fog_parameters;
 uvec4 fog_control;
 vec4 fog_color;
} frame_input;
layout(set=0,binding=4,std140) uniform WeatherInputs {
 vec4 patch_positions[64];
 vec4 point_size_limits,patch_sampling,opacity_direction;
 vec4 final_transform[4],point_size_denominator,viewport_scale,viewport_bias;
} effect;
layout(location=0) out vec4 primary;
layout(location=2) out float fog_factor;
void main() {
 vec4 phase,opacity;
 for(int i=0;i<4;i++) {
  phase[i]=native_gpu_add(cell_seed[i],-1.0);
  opacity[i]=native_gpu_add(opacity_seed[i],-effect.patch_sampling.x);
 }
 float grid_y=native_gpu_mul(effect.patch_sampling.y,phase.y);
 float grid_x=native_gpu_mul(effect.patch_sampling.y,phase.x);
 /* EXP.y is the fractional part; the following ADD removes it. Admission
  * establishes generated seeds [1,2) and source sampling {1.5,6.9,8,9},
  * making all three patch indices finite and inside the 64 native points. */
 float fractional_x=native_gpu_add(grid_x,-floor(grid_x));
 float column=native_gpu_add(grid_x,-fractional_x);
 float first=native_gpu_add(native_gpu_mul(column,effect.patch_sampling.z),grid_y);
 float side=native_gpu_less(opacity.w,0.0)?0.0:1.0;
 float selected=native_gpu_add(native_gpu_mul(side,effect.patch_sampling.w),first);
 vec3 origin=effect.patch_positions[int(floor(selected))].xyz;
 int base=int(floor(first));
 vec3 horizontal,vertical,position3;
 for(int i=0;i<3;i++) {
  horizontal[i]=native_gpu_add(effect.patch_positions[base+1][i],-origin[i]);
  vertical[i]=native_gpu_add(effect.patch_positions[base+8][i],-origin[i]);
  float along=native_gpu_add(native_gpu_mul(horizontal[i],phase.z),origin[i]);
  position3[i]=native_gpu_add(native_gpu_mul(vertical[i],phase.w),along);
 }
 vec4 position=vec4(position3,1.0),clip;
 for(int i=0;i<4;i++)clip[i]=native_gpu_dot(position,effect.final_transform[i]);
 float denominator=native_gpu_dot(position,effect.point_size_denominator);
 float size=native_gpu_mul(native_gpu_reciprocal(denominator),effect.point_size_limits.x);
 size=native_gpu_max(size,effect.point_size_limits.y);
 float diameter=native_gpu_min(size,effect.point_size_limits.z)*frame_input.target_extent.z;
 float alpha=native_gpu_dot3(opacity.xyz,effect.opacity_direction.xyz);
 alpha=native_gpu_max(native_gpu_min(alpha,1.0),0.0);
 primary=vec4(1.0,1.0,1.0,alpha);
 float inverse_w=native_gpu_reciprocal(clip.w);
 vec3 window;
 for(int i=0;i<3;i++)window[i]=native_gpu_add(
  native_gpu_mul(native_gpu_mul(clip[i],effect.viewport_scale[i]),inverse_w),effect.viewport_bias[i]);
 fog_factor=native_fog_factor(clip.w,frame_input.fog_parameters,frame_input.fog_control);
 gl_Position=native_gpu_particle_clip(window,clip.w,denominator,diameter,frame_input.target_extent,gl_PointSize);
}
