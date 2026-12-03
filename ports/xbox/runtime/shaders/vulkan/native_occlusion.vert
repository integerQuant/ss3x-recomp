#version 450
#extension GL_GOOGLE_include_directive : require
#include "native_vertex_numeric.glsl"
layout(location=0) in vec3 window_position;
layout(location=1) in vec4 color_bgra;
layout(set=0,binding=0,std140) uniform VisibilityRaster {
 vec4 first_transform[4],final_transform[4];
 vec4 viewport_scale,viewport_bias,target_extent;
 uvec4 alpha_test;
 vec4 texture_extent,fog_parameters;
 uvec4 fog_control;
 vec4 fog_color;
} raster;
layout(location=0) out vec4 primary;
void main() {
 /* Original program30 writes only position XYZ and primary RGBA. Result
  * defaults are (0,0,0,1), as specified by NV_vertex_program section2.14.1.5.
  * These inputs already hold window coordinates; no matrix is applied. */
 gl_Position=native_gpu_window_clip(window_position,1.0,raster.target_extent.xy);
 primary=color_bgra.bgra;
}
