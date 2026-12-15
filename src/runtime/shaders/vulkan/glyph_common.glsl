/* Reconstructed glyph transforms. Original program 6 applies final rows;
 * program 5 first transforms a center, adds two vertex offsets, then applies
 * final rows. These are fixed native algorithms, with no program/register VM.
 *
 * GPU arithmetic is round-to-zero F32 with denormal inputs/results flushed.
 * Integer significand arithmetic makes that rule independent of the Vulkan
 * device's default F32 rounding. No FP state is represented on the game CPU.
 */
layout(constant_id=0) const bool billboard=false;
layout(set=0,binding=0,std140) uniform GlyphTransform {
 vec4 first_transform[4];
 vec4 final_transform[4];
 vec4 viewport_scale,viewport_bias,target_extent;
} glyph;
layout(location=0) in vec3 position_in;
layout(location=1) in vec4 color_in;
layout(location=2) in vec2 offset_or_uv_in;
layout(location=3) in vec2 billboard_uv_in;

#include "vertex_numeric.glsl"
vec4 glyph_position(out float clip_w) {
 vec4 p=vec4(position_in,1.0);
 if(billboard){
  vec4 transformed;
  transformed.x=native_gpu_dot(p,glyph.first_transform[0]);
  transformed.y=native_gpu_dot(p,glyph.first_transform[1]);
  transformed.z=native_gpu_dot(p,glyph.first_transform[2]);
  transformed.w=native_gpu_dot(p,glyph.first_transform[3]);
  transformed.x=native_gpu_add(transformed.x,offset_or_uv_in.x);
  transformed.y=native_gpu_add(transformed.y,offset_or_uv_in.y);
  p=transformed;
 }
 clip_w=native_gpu_dot(p,glyph.final_transform[3]);
 vec3 clip;
 clip.x=native_gpu_dot(p,glyph.final_transform[0]);
 clip.y=native_gpu_dot(p,glyph.final_transform[1]);
 clip.z=native_gpu_dot(p,glyph.final_transform[2]);
 float reciprocal=native_gpu_reciprocal(clip_w);
 vec3 window,scaled;
 for(int i=0;i<3;i++){
  scaled[i]=native_gpu_mul(clip[i],glyph.viewport_scale[i]);
  window[i]=native_gpu_add(native_gpu_mul(scaled[i],reciprocal),glyph.viewport_bias[i]);
 }
 /* Vulkan rasterization consumes clip coordinates. Preserve the existing
  * title's 1/16-pixel position truncation and logical D24 conversion, with
  * separate native operations (no contraction or algebraic reassociation).
  * The hardware viewport is the whole target; viewport_scale/bias already
  * implement the game viewport in the reconstructed transform above. */
 return native_gpu_geometry_clip(window,scaled,clip_w,glyph.target_extent);
}
