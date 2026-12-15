#version 450
#extension GL_GOOGLE_include_directive : require
#include "vertex_numeric.glsl"
layout(location=0) in vec3 position_in;
layout(location=3) in float palette_row_in;
layout(location=4) in vec3 morph_delta_in;
layout(set=0,binding=0,std140) uniform RasterInputs {
 vec4 prefix[10],target_extent;
 uvec4 alpha_test;
 vec4 texture_extent,fog_parameters;
 uvec4 fog_control;
} raster;
layout(set=0,binding=4,std140) uniform SecondaryMeshInputs {
 vec4 palette_rows[128];
 vec4 final_transform[4];
 vec4 viewport_scale,viewport_bias;
 vec4 color_rgba;
} mesh;
layout(location=0) out vec4 primary;
void main() {
 int row=int(floor(uintBitsToFloat(native_gpu_input(palette_row_in))));
 vec3 p;for(int i=0;i<3;i++)p[i]=native_gpu_add(position_in[i],morph_delta_in[i]);
 vec4 position=vec4(p,1.0), transformed, clip;
 for(int i=0;i<4;i++)transformed[i]=native_gpu_dot(position,mesh.palette_rows[row+i]);
 for(int i=0;i<4;i++)clip[i]=native_gpu_dot(transformed,mesh.final_transform[i]);
 float reciprocal=native_gpu_reciprocal(clip.w);vec3 window,scaled;
 for(int i=0;i<3;i++) {
  scaled[i]=native_gpu_mul(clip[i],mesh.viewport_scale[i]);
  window[i]=native_gpu_add(native_gpu_mul(scaled[i],reciprocal),mesh.viewport_bias[i]);
 }
 primary=mesh.color_rgba;
 for(int i=0;i<4;i++)primary[i]=isnan(primary[i])?1.0:clamp(primary[i],0.0,1.0);
 gl_Position=native_gpu_geometry_clip(window,scaled,clip.w,raster.target_extent);
}
