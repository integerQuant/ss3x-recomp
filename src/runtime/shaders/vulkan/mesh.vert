#version 450
#extension GL_GOOGLE_include_directive : require
#include "vertex_numeric.glsl"
#include "fog.glsl"
/* The simple material's mesh transform. Vertices are decoded by the real
 * mesh owner; matrix rows and the lighting snapshot are admitted per part. */
layout(location=0) in vec3 position_in;
layout(location=1) in vec3 normal_in;
layout(location=2) in vec2 uv_in;
layout(location=3) in float palette_row_in;
layout(location=4) in vec3 morph_delta_in;
layout(constant_id=1) const uint mesh_reflected=0u;
layout(set=0,binding=0,std140) uniform RasterInputs {
 vec4 prefix[10],target_extent;
 uvec4 alpha_test;
 vec4 texture_extent,fog_parameters;
 uvec4 fog_control;
} raster;
layout(set=0,binding=4,std140) uniform MeshInputs {
 vec4 palette_rows[128];
 vec4 lighting_constant, lighting_squared[3];
 vec4 lighting_cross_xy_zx_yz[3], lighting_linear[3];
 vec4 projected_normal_rows[2],final_transform[4],viewport_scale,viewport_bias;
} mesh;
layout(location=0) out vec4 primary;
layout(location=1) out vec2 uv;
layout(location=2) out float fog_factor;
layout(location=3) out vec4 secondary;
layout(location=4) out vec2 detail_uv;
layout(location=5) out vec2 reflected_uv;
void main() {
 /* Original ARL floors the source value. Admission verifies this index and
  * the complete referenced four-row palette backing before the draw. */
 int row=int(floor(uintBitsToFloat(native_gpu_input(palette_row_in))));
 vec3 p;for(int i=0;i<3;i++)p[i]=native_gpu_add(position_in[i],morph_delta_in[i]);
 vec4 position=vec4(p,1.0),transformed;
 vec3 normal;
 for(int i=0;i<4;i++)transformed[i]=native_gpu_dot(position,mesh.palette_rows[row+i]);
 for(int i=0;i<3;i++)normal[i]=native_gpu_dot3(normal_in,mesh.palette_rows[row+i].xyz);
 float inverse_length=native_gpu_reciprocal_root(native_gpu_dot3(normal,normal));
 vec3 n;for(int i=0;i<3;i++)n[i]=native_gpu_mul(normal[i],inverse_length);
 vec3 squared,cross;
 for(int i=0;i<3;i++)squared[i]=native_gpu_mul(n[i],n[i]);
 cross.x=native_gpu_mul(n.x,n.y);cross.y=native_gpu_mul(n.z,n.x);cross.z=native_gpu_mul(n.y,n.z);
 for(int lane=0;lane<4;lane++) {
  float light=mesh.lighting_constant[lane];
  for(int i=0;i<3;i++)light=native_gpu_add(native_gpu_mul(mesh.lighting_squared[i][lane],squared[i]),light);
  /* The source accumulates xy, zx, yz in that order. */
  for(int i=0;i<3;i++)light=native_gpu_add(native_gpu_mul(mesh.lighting_cross_xy_zx_yz[i][lane],cross[i]),light);
  for(int i=0;i<3;i++)light=native_gpu_add(native_gpu_mul(mesh.lighting_linear[i][lane],n[i]),light);
  primary[lane]=native_gpu_max(light,0.0);
  secondary[lane]=native_gpu_add(native_gpu_mul(lane==0?n.x:lane==1?n.y:lane==2?n.z:inverse_length,0.5),0.5);
 }
 /* The NV2A color output is clamped per vertex before interpolation. */
 for(int lane=0;lane<4;lane++) {
  primary[lane]=isnan(primary[lane])?1.0:clamp(primary[lane],0.0,1.0);
  secondary[lane]=isnan(secondary[lane])?1.0:clamp(secondary[lane],0.0,1.0);
 }
 vec4 clip;for(int i=0;i<4;i++)clip[i]=native_gpu_dot(transformed,mesh.final_transform[i]);
 float reciprocal=native_gpu_reciprocal(clip.w);vec3 window,scaled;
 for(int i=0;i<3;i++) {
  scaled[i]=native_gpu_mul(clip[i],mesh.viewport_scale[i]);
  window[i]=native_gpu_add(native_gpu_mul(scaled[i],reciprocal),mesh.viewport_bias[i]);
 }
 uv=uv_in;detail_uv=uv_in;
 if(mesh_reflected!=0u) {
  vec4 vector=vec4(n,inverse_length);
  reflected_uv=vec2(native_gpu_dot(vector,mesh.projected_normal_rows[0]),
                    native_gpu_dot(vector,mesh.projected_normal_rows[1]));
 } else reflected_uv=vec2(0.0);
 fog_factor=native_fog_factor(clip.w,raster.fog_parameters,raster.fog_control);
 gl_Position=native_gpu_geometry_clip(window,scaled,clip.w,raster.target_extent);
}
