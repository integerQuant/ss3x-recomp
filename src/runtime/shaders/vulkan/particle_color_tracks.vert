#version 450
#extension GL_GOOGLE_include_directive : require
#include "vertex_numeric.glsl"
#include "fog.glsl"
layout(location=0) in vec4 color_seed;
/* Locations 1 and 2 retain the real generated stream layout. */
layout(location=1) in vec3 destination_seed;
layout(location=2) in vec2 linear_seed;
layout(location=3) in float sequence_value;
layout(set=0,binding=0,std140) uniform CommonInputs {
 vec4 common_prefix[10],target_extent;
 uvec4 alpha_test;
 vec4 texture_extent,fog_parameters;
 uvec4 fog_control;
 vec4 fog_color;
} frame_input;
layout(set=0,binding=4,std140) uniform ParticleInputs {
 vec4 color_scale,time_control,destination,motion_curve;
 vec4 motion_basis[3],target_basis[3],color_basis[3];
 vec4 size_envelope,lifetime_gate;
 vec4 motion_origin,target_origin,color_origin,point_draw;
 vec4 final_transform[4],point_size_denominator,viewport_scale,viewport_bias;
 vec4 linear_track[43],destination_track[43],color_track[43];
} effect;
layout(location=0) out vec4 primary;
layout(location=2) out float fog_factor;
float particle_mad(float a,float b,float c)
{return native_gpu_add(native_gpu_mul(a,b),c);}
vec4 particle_mad4(float a,vec4 b,vec4 c)
{return vec4(particle_mad(a,b.x,c.x),particle_mad(a,b.y,c.y),
             particle_mad(a,b.z,c.z),particle_mad(a,b.w,c.w));}
void main()
{
 /* Admission proves both indexed endpoints lie in the actual 43-row owner. */
 float track_position=native_gpu_mul(sequence_value,effect.motion_curve.w);
 int index=int(floor(track_position));
 float phase=particle_mad(sequence_value,effect.time_control.y,effect.time_control.x);
 float gate=particle_mad(color_seed.w,effect.lifetime_gate.y,effect.lifetime_gate.x);
 if(!(gate>0.0) || isinf(gate) || isnan(phase) || !native_gpu_less(phase,gate) || effect.destination_track[index].w==0.0) {
  gl_Position=vec4(0.0,0.0,-1.0,1.0);
  gl_PointSize=1.0;
  primary=vec4(0.0);
  fog_factor=0.0;
  return;
 }
 float fraction=native_gpu_add(track_position,-effect.linear_track[index].w);
 vec3 linear_delta,destination_delta;
 for(int i=0;i<3;i++) {
  linear_delta[i]=native_gpu_add(effect.linear_track[index+1][i],-effect.linear_track[index][i]);
  destination_delta[i]=native_gpu_add(effect.destination_track[index+1][i],-effect.destination_track[index][i]);
 }
 vec3 linear_track,destination_track;
 for(int i=0;i<3;i++) {
  linear_track[i]=particle_mad(fraction,linear_delta[i],effect.linear_track[index][i]);
  destination_track[i]=particle_mad(fraction,destination_delta[i],effect.destination_track[index][i]);
 }
 float limited=native_gpu_min(phase,effect.time_control.z);
 vec3 destination_base,linear_base;
 for(int i=0;i<3;i++) {
  destination_base[i]=native_gpu_add(effect.motion_origin[i],destination_track[i]);
  linear_base[i]=native_gpu_add(effect.target_origin[i],linear_track[i]);
 }
 for(int i=0;i<3;i++)destination_base[i]=particle_mad(destination_seed.x,effect.motion_basis[0][i],destination_base[i]);
 for(int i=0;i<3;i++)destination_base[i]=particle_mad(destination_seed.y,effect.motion_basis[1][i],destination_base[i]);
 for(int i=0;i<3;i++)linear_base[i]=particle_mad(linear_seed.x,effect.target_basis[0][i],linear_base[i]);
 for(int i=0;i<3;i++)destination_base[i]=particle_mad(destination_seed.z,effect.motion_basis[2][i],destination_base[i]);
 for(int i=0;i<3;i++)linear_base[i]=particle_mad(linear_seed.y,effect.target_basis[1][i],linear_base[i]);
 vec3 delta;
 for(int i=0;i<3;i++)delta[i]=native_gpu_add(-destination_base[i],effect.destination[i]);
 for(int i=0;i<3;i++)linear_base[i]=particle_mad(phase,effect.target_basis[2][i],linear_base[i]);
 for(int i=0;i<3;i++)delta[i]=native_gpu_mul(limited,delta[i]);
 float weight=particle_mad(limited,effect.motion_curve.y,effect.motion_curve.x);
 vec4 position=vec4(0.0,0.0,0.0,1.0);
 for(int i=0;i<3;i++) {
  float base=particle_mad(phase,effect.destination[i],linear_base[i]);
  position[i]=particle_mad(weight,delta[i],base);
 }
 float inverse_gate=native_gpu_unclamped_reciprocal(gate);
 vec4 clip;
 for(int i=0;i<4;i++)clip[i]=native_gpu_dot(position,effect.final_transform[i]);
 float inverse_w=native_gpu_reciprocal(clip.w);
 vec3 window;
 for(int i=0;i<3;i++)window[i]=particle_mad(native_gpu_mul(clip[i],effect.viewport_scale[i]),inverse_w,effect.viewport_bias[i]);
 vec4 color;
 for(int i=0;i<4;i++)color[i]=native_gpu_mul(color_seed.x,effect.color_basis[0][i]);
 color=particle_mad4(color_seed.y,effect.color_basis[1],color);
 float size=particle_mad(color_seed.z,effect.size_envelope.y,effect.size_envelope.x);
 float size_step=native_gpu_mul(phase,effect.size_envelope.z);
 float denominator=native_gpu_dot(position,effect.point_size_denominator);
 float visible=effect.destination_track[index].w;
 color=particle_mad4(phase,effect.color_basis[2],color);
 size=particle_mad(size_step,inverse_gate,size);
 window.z=native_gpu_add(particle_mad(window.z,visible,visible),-1.0);
 for(int i=0;i<4;i++) {
  float first=native_gpu_mul(effect.color_track[index][i],effect.color_origin[i]);
  float next=native_gpu_mul(effect.color_origin[i],effect.color_track[index+1][i]);
  float delta=native_gpu_add(next,-first);
  float origin=particle_mad(fraction,delta,first);
  float channel=particle_mad(color[i],i==3?effect.color_scale.w:effect.color_scale.x,origin);
  primary[i]=isnan(channel)?1.0:clamp(channel,0.0,1.0);
 }
 float diameter=native_gpu_mul(native_gpu_unclamped_reciprocal(denominator),size)*frame_input.target_extent.z;
 fog_factor=native_fog_factor(clip.w,frame_input.fog_parameters,frame_input.fog_control);
 gl_Position=native_gpu_particle_clip(window,clip.w,denominator,diameter,frame_input.target_extent,gl_PointSize);
}
