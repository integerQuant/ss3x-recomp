#version 450
#extension GL_GOOGLE_include_directive : require
#include "vertex_numeric.glsl"
#include "fog.glsl"
layout(location=0) in vec4 color_seed;
layout(location=1) in vec3 velocity_seed;
layout(location=2) in vec2 position_seed;
layout(location=3) in float sequence_value;
layout(set=0,binding=0,std140) uniform CommonInputs {
 vec4 common_prefix[10],target_extent;
 uvec4 alpha_test;
 vec4 texture_extent,fog_parameters;
 uvec4 fog_control;
 vec4 fog_color;
} frame_input;
layout(set=0,binding=4,std140) uniform AnimatedInputs {
 vec4 color_scale,time_control,destination,motion_curve;
 vec4 motion_basis[3],target_basis[3],color_basis[3];
 vec4 size_envelope,lifetime_gate;
 vec4 motion_origin,target_origin,color_origin,point_draw;
 vec4 final_transform[4],point_size_denominator,viewport_scale,viewport_bias;
} effect;
layout(location=0) out vec4 primary;
layout(location=2) out float fog_factor;
/* Separate GPU multiply and add preserve the source instruction widths. */
float animated_mad(float a,float b,float c) {return native_gpu_add(native_gpu_mul(a,b),c);}
vec4 animated_mad4(float a,vec4 b,vec4 c) {
 return vec4(animated_mad(a,b.x,c.x),animated_mad(a,b.y,c.y),
             animated_mad(a,b.z,c.z),animated_mad(a,b.w,c.w));
}
void main() {
 float phase=animated_mad(sequence_value,-effect.time_control.y,effect.time_control.x);
 /* These comparisons must be qualified for NV2A NaN selection before this
  * draft is admitted. */
 phase=native_gpu_max(0.000001,phase);
 float gate=animated_mad(color_seed.w,effect.lifetime_gate.y,effect.lifetime_gate.x);
 if(!(gate>0.0) || isinf(gate) || isnan(phase) || !native_gpu_less(phase,gate)) {
  gl_Position=vec4(0.0,0.0,-1.0,1.0);
  gl_PointSize=1.0;
  primary=vec4(0.0);
  fog_factor=0.0;
  return;
 }
 float limited=native_gpu_min(phase,effect.time_control.z);
 vec4 velocity=animated_mad4(velocity_seed.x,effect.motion_basis[0],effect.motion_origin);
 vec4 origin=animated_mad4(position_seed.x,effect.target_basis[0],effect.target_origin);
 velocity=animated_mad4(velocity_seed.y,effect.motion_basis[1],velocity);
 origin=animated_mad4(position_seed.y,effect.target_basis[1],origin);
 velocity=animated_mad4(velocity_seed.z,effect.motion_basis[2],velocity);
 vec4 delta;
 for(int i=0;i<4;i++)delta[i]=native_gpu_mul(native_gpu_add(-velocity[i],effect.destination[i]),limited);
 origin=animated_mad4(phase,effect.target_basis[2],origin);
 float weight=animated_mad(limited,effect.motion_curve.y,effect.motion_curve.x);
 vec4 position=animated_mad4(phase,effect.destination,origin);
 for(int i=0;i<4;i++)position[i]=animated_mad(delta[i],weight,position[i]);
 float inverse_gate=native_gpu_unclamped_reciprocal(gate);
 vec4 clip;
 for(int i=0;i<4;i++)clip[i]=native_gpu_dot(position,effect.final_transform[i]);
 float inverse_w=native_gpu_reciprocal(clip.w);
 vec3 window;
 for(int i=0;i<3;i++)window[i]=animated_mad(native_gpu_mul(clip[i],effect.viewport_scale[i]),inverse_w,effect.viewport_bias[i]);
 vec4 color;
 for(int i=0;i<4;i++)color[i]=native_gpu_mul(color_seed.x,effect.color_basis[0][i]);
 color=animated_mad4(color_seed.y,effect.color_basis[1],color);
 float size=animated_mad(color_seed.z,effect.size_envelope.y,effect.size_envelope.x);
 float size_step=native_gpu_mul(phase,effect.size_envelope.z);
 float denominator=native_gpu_dot(position,effect.point_size_denominator);
 color=animated_mad4(phase,effect.color_basis[2],color);
 size=animated_mad(size_step,inverse_gate,size);
 float visible=1.0;
 window.z=native_gpu_add(animated_mad(window.z,visible,visible),-1.0);
 for(int i=0;i<4;i++) {
  float channel=animated_mad(color[i],i==3?effect.color_scale.w:effect.color_scale.x,effect.color_origin[i]);
  primary[i]=isnan(channel)?1.0:clamp(channel,0.0,1.0);
 }
 float diameter=animated_mad(native_gpu_unclamped_reciprocal(denominator),size,effect.point_draw.w)*frame_input.target_extent.z;
 fog_factor=native_fog_factor(clip.w,frame_input.fog_parameters,frame_input.fog_control);
 gl_Position=native_gpu_particle_clip(window,clip.w,denominator,diameter,frame_input.target_extent,gl_PointSize);
}
