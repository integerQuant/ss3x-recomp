#ifndef SSX3_NATIVE_PATCH_SHADER_H
#define SSX3_NATIVE_PATCH_SHADER_H
enum ssx3_vk_patch_vertex_variant {
 SSX3_VK_PATCH_LIT,SSX3_VK_PATCH_COLOR,SSX3_VK_PATCH_LIT_REFLECTED,
 SSX3_VK_PATCH_COLOR_REFLECTED,SSX3_VK_PATCH_SHADOW
};
/* Native terrain vertex inputs: load/admission decodes the source S1/CMP
 * formats into ordinary values. The unused color or normal is never sampled
 * by its respective authored vertex algorithm. */
struct ssx3_vk_patch_vertex {
 float position[3],normal[3],reflection_normal[3],color[4],uv[2];
};
/* std140 binding 4. Rows and quadratic-lighting terms are actual captured
 * source values; no shader-register file is part of this native interface. */
struct ssx3_vk_patch_uniforms {
 float world_rows[3][4],clip_rows[4][4];
 float lighting_constant[4],lighting_squared[3][4];
 float lighting_cross_xy_zx_yz[3][4],lighting_linear[3][4];
 /* x = UV scale, yz = per-command UV offset, w = reflection normal scale. */
 float uv_scale_offset[4];
 /* RGB scale/bias followed by alpha scale/bias for quadratic lighting. */
 float color_scale_bias[4];
 /* x = fixed fog distance for the shadow vertex material; w = blend. */
 float blend[4];
};
#endif
