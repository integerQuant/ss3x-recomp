#version 450
#extension GL_GOOGLE_include_directive : require
#include "vertex_numeric.glsl"
#include "fog.glsl"
layout(location=0) in vec3 position_in;
layout(location=1) in vec4 color_in;
layout(location=2) in vec2 uv_in;
layout(set=0,binding=0,std140) uniform PrimitiveRaster {
 vec4 first_transform[4],final_transform[4];
 vec4 viewport_scale,viewport_bias,target_extent;
 uvec4 alpha_test;
 vec4 texture_extent,fog_parameters;
 uvec4 fog_control;
 vec4 fog_color;
} raster;
layout(set=0,binding=4,std140) uniform IndexedStripInputs {
 vec4 transform[4];
 vec4 depth_offset;
 vec4 uv_scales;
} strip;
layout(location=0) out vec4 primary;
layout(location=1) out vec2 uv;
layout(location=2) out float fog_factor;
layout(location=4) out vec2 second_uv;
layout(location=5) out vec2 third_uv;
void main() {
 vec4 p=vec4(position_in,1.0);
 float w=native_gpu_dot(p,strip.transform[3]);
 float reciprocal=native_gpu_reciprocal(w);
 float depth_reciprocal=native_gpu_reciprocal(native_gpu_add(w,strip.depth_offset.y));
 vec3 window,scaled;
 for(int i=0;i<3;i++) {
  float coordinate=native_gpu_dot(p,strip.transform[i]);
  if(i==2) coordinate=native_gpu_add(strip.depth_offset.x,coordinate);
  scaled[i]=native_gpu_mul(coordinate,raster.viewport_scale[i]);
  window[i]=native_gpu_add(native_gpu_mul(scaled[i],i==2?depth_reciprocal:reciprocal),raster.viewport_bias[i]);
 }
 if(strip.depth_offset.y!=0.0)scaled.z=0.0;
 gl_Position=native_gpu_geometry_clip(window,scaled,w,raster.target_extent);
 primary=color_in.bgra;
 uv=uv_in;
 second_uv=vec2(native_gpu_mul(uv_in.x,strip.uv_scales.x),native_gpu_mul(uv_in.y,strip.uv_scales.x));
 third_uv=vec2(native_gpu_mul(uv_in.x,strip.uv_scales.y),native_gpu_mul(uv_in.y,strip.uv_scales.y));
 fog_factor=native_fog_factor(w,raster.fog_parameters,raster.fog_control);
}
