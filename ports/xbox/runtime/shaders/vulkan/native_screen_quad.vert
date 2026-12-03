#version 450
#extension GL_GOOGLE_include_directive : require
#include "native_vertex_numeric.glsl"
layout(location=0) in vec4 position_in;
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
layout(location=0) out vec4 primary;
layout(location=1) out vec2 uv;
void main() {
 /* All three source vertex instructions are MOV; position is already in
  * the source window coordinate space and must not use a game matrix. */
 gl_Position=native_gpu_window_clip(position_in.xyz,position_in.w,raster.target_extent.xy);
 primary=color_in.bgra;
 uv=uv_in;
}
