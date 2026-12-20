#ifndef SSX3_GPU_VULKAN_RUNTIME_DRAW_H
#define SSX3_GPU_VULKAN_RUNTIME_DRAW_H
#include "runtime/vulkan/images.h"
#include "scene/mesh/shader.h"
#include "scene/mesh/secondary_shader.h"
#include "scene/patches/shader.h"
#include "rendering/geometry/primitive_shader.h"
#include "scene/particles/track_shader.h"
#include "scene/weather/weather_points.h"
#include "scene/particles/color_shader.h"
#include "rendering/geometry/wrapped_points.h"
/* The caller retains these exact image owners and serializes all mutations
 * through completion/close. Vertex bytes are copied into owned Vulkan memory
 * before this call returns; no guest pointer is retained. */
struct ssx3_vk_runtime_draw;
struct ssx3_vk_runtime_pipeline_cache;
enum ssx3_material_source { SSX3_MAT_ZERO=0, SSX3_MAT_PRIMARY=1, SSX3_MAT_SECONDARY=2, SSX3_MAT_FOG=3, SSX3_MAT_STAGE=4 };
enum ssx3_material_mapping { SSX3_MATERIAL_MAP_UNSIGNED=0, SSX3_MATERIAL_MAP_INVERT=1, SSX3_MATERIAL_MAP_EXPAND=2, SSX3_MATERIAL_MAP_EXPAND_INVERT=3, SSX3_MATERIAL_MAP_BIAS=4, SSX3_MATERIAL_MAP_BIAS_INVERT=5, SSX3_MATERIAL_MAP_SIGNED=6, SSX3_MATERIAL_MAP_NEGATE=7 };
/* Shader contract: stage RGB and alpha are clamp(A*B,-1,1). Final RGB is
 * clamp(A*B+(1-A)*C+D,0,1); final alpha is clamp(final alpha,0,1).
 * Each operand selects a source, optional alpha channel, then mapping. */
enum ssx3_material_slot { SSX3_MAT_RGB_A, SSX3_MAT_RGB_B, SSX3_MAT_ALPHA_A, SSX3_MAT_ALPHA_B, SSX3_MAT_FINAL_A, SSX3_MAT_FINAL_B, SSX3_MAT_FINAL_C, SSX3_MAT_FINAL_D, SSX3_MAT_FINAL_ALPHA, SSX3_MAT_OPERAND_COUNT };
struct ssx3_material_operand { enum ssx3_material_source source; uint32_t alpha; enum ssx3_material_mapping mapping; };
/* Native layouts consumed directly by the authored Vulkan vertex shaders. */
enum ssx3_vk_vertex_layout {
 SSX3_VK_VERTEX_PRETRANSFORMED=0,
 SSX3_VK_VERTEX_GLYPH=1,
 SSX3_VK_VERTEX_BILLBOARD=2,
 SSX3_VK_VERTEX_SPHERE=3,
 SSX3_VK_VERTEX_BLIT=4,
 SSX3_VK_VERTEX_GRID_STANDARD=5,
 SSX3_VK_VERTEX_GRID_REFLECTED=6,
 SSX3_VK_VERTEX_GRID_PROJECTED=7,
 SSX3_VK_VERTEX_MESH=8,
 SSX3_VK_VERTEX_SCREEN_QUAD=9,
 SSX3_VK_VERTEX_MESH_STRIP=10,
 SSX3_VK_VERTEX_INDEXED_STRIP=11,
 SSX3_VK_VERTEX_OCCLUSION=12,
 SSX3_VK_VERTEX_MESH_SECONDARY=13,
 SSX3_VK_VERTEX_PATCH=14,
 SSX3_VK_VERTEX_PARTICLE_TRACKS=15,
 SSX3_VK_VERTEX_WEATHER=16,
 SSX3_VK_VERTEX_PARTICLE_COLORS=17,
 SSX3_VK_VERTEX_WRAPPED_POINTS=18,
 SSX3_VK_VERTEX_ANIMATED_POINTS=19
};
struct ssx3_vk_grid_vertex {float position[3],uv[2],normal[3];int16_t lightmap[2];};
struct ssx3_vk_sphere_vertex {float position[3],uv[2];};
struct ssx3_vk_blit_vertex {float position[2],texel[2];};
struct ssx3_vk_glyph_vertex { float position[3];uint32_t color_argb;float uv[2]; };
struct ssx3_vk_billboard_vertex {
 float position[3];uint32_t color_argb;float offset[2],uv[2],unused[4];
};
/* Rows, not a GLSL column-major mat4. Snapshot is copied with the vertices;
 * no renderer object or source-thread pointer survives admission. */
struct ssx3_vk_glyph_uniforms {
 float first_transform[4][4],final_transform[4][4];
 float viewport_scale[4],viewport_bias[4];
};
struct ssx3_vk_sphere_uniforms {
 float center_radius[4],color_rgba[4],view_origin_offset[4],facing_parameters[4];
 float final_transform[4][4],viewport_scale[4],viewport_bias[4];
};
struct ssx3_vk_grid_uniforms {
 float final_transform[4][4],viewport_scale[4],viewport_bias[4];
 float projected_uv_rows[2][4],parameters[4],reserved[4];
};
struct ssx3_vk_occlusion_vertex {float position[3];uint32_t color_bgra;};
struct ssx3_vk_shader_viewport {float scale[4],bias[4];};
struct ssx3_vk_draw_sampler {
 VkSamplerAddressMode address_u,address_v;VkFilter min_filter,mag_filter;VkSamplerMipmapMode mip_filter;float min_lod,max_lod,lod_bias;
};
enum ssx3_vk_fragment_kind {
 SSX3_VK_FRAGMENT_TEXTURE_MODULATE=0,
 SSX3_VK_FRAGMENT_COLOR_MATERIAL=1,
 SSX3_VK_FRAGMENT_TEXTURE_OPAQUE=2,
 SSX3_VK_FRAGMENT_GRID_STANDARD=3,
 SSX3_VK_FRAGMENT_GRID_REFLECTED=4,
 SSX3_VK_FRAGMENT_GRID_PROJECTED=5,
 SSX3_VK_FRAGMENT_SPHERE_FOG=6,
 SSX3_VK_FRAGMENT_LINE_FOG=7,
 SSX3_VK_FRAGMENT_MESH_BASIC=8,
 SSX3_VK_FRAGMENT_MESH_REFLECTED=9,
 SSX3_VK_FRAGMENT_SCREEN_QUAD=10,
 SSX3_VK_FRAGMENT_MESH_STRIP=11,
 SSX3_VK_FRAGMENT_INDEXED_STRIP=12,
 SSX3_VK_FRAGMENT_OCCLUSION=13,
 SSX3_VK_FRAGMENT_MESH_SECONDARY=14,
 SSX3_VK_FRAGMENT_PATCH_SURFACE=15,
 SSX3_VK_FRAGMENT_PATCH_DETAIL=16,
 SSX3_VK_FRAGMENT_PATCH_REFLECTION=17,
 SSX3_VK_FRAGMENT_PATCH_SURFACE_BLEND=18,
 SSX3_VK_FRAGMENT_PATCH_DETAIL_BLEND=19,
 SSX3_VK_FRAGMENT_PATCH_REFLECTION_BLEND=20,
 SSX3_VK_FRAGMENT_PATCH_SPECIAL=21,
 SSX3_VK_FRAGMENT_PARTICLE_TRACKS=22,
 SSX3_VK_FRAGMENT_WEATHER=23,
 SSX3_VK_FRAGMENT_PARTICLE_COLORS=24
};
enum ssx3_vk_fog_curve {SSX3_VK_FOG_LINEAR,SSX3_VK_FOG_EXPONENTIAL,SSX3_VK_FOG_EXPONENTIAL_SQUARED};
enum ssx3_vk_fragment_variant {
 SSX3_VK_FRAG_VARIANT_REFERENCE=0,
 SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA=1,
 SSX3_VK_FRAG_VARIANT_EXACT_NO_DEPTH=2,
 SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA_NO_DEPTH=3,
 SSX3_VK_FRAG_VARIANT_BEAM_DEPTH_NO_ALPHA=4,
 SSX3_VK_FRAG_VARIANT_BEAM_DEPTH_ALPHA=5
};
enum ssx3_vk_shading_rate {
 SSX3_VK_SHADING_RATE_1X1=0,
 SSX3_VK_SHADING_RATE_2X1=1,
 SSX3_VK_SHADING_RATE_1X2=2,
 SSX3_VK_SHADING_RATE_2X2=3
};
struct ssx3_vk_runtime_draw_request {
 const void *vertices;uint32_t vertex_count;
 const uint16_t *indices;uint32_t index_count;
 enum ssx3_vk_vertex_layout vertex_layout;
 const struct ssx3_vk_glyph_uniforms *glyph_uniforms;
 const struct ssx3_vk_sphere_uniforms *sphere_uniforms;
 const struct ssx3_vk_grid_uniforms *grid_uniforms;
 const struct ssx3_vk_mesh_uniforms *mesh_uniforms;
 const struct ssx3_vk_mesh_secondary_uniforms *mesh_secondary_uniforms;
 const struct ssx3_vk_patch_uniforms *patch_uniforms;
 /* Source owner admits positive shader point sizes and faithful raster
  * limits before submission. Both65-row tracks are copied with this block. */
 const struct ssx3_vk_particle_track_uniforms *particle_track_uniforms;
 const struct ssx3_vk_weather_point_uniforms *weather_uniforms;
 const struct ssx3_vk_particle_color_uniforms *particle_color_uniforms;
 const struct ssx3_vk_wrapped_uniforms *wrapped_point_uniforms;
 const struct ssx3_vk_animated_point_uniforms *animated_point_uniforms;
 enum ssx3_vk_patch_vertex_variant patch_variant;
 /* Logical base/detail stages omitted by the native material. Their
  * disabled-stage value is part of that algorithm, with no sampled owner. */
 unsigned patch_disabled_textures;
 const struct ssx3_vk_mesh_strip_uniforms *mesh_strip_uniforms;
 const struct ssx3_vk_indexed_strip_uniforms *indexed_strip_uniforms;
 const struct ssx3_vk_shader_viewport *shader_viewport;
 VkPrimitiveTopology topology;
 VkCullModeFlags cull_mode; VkFrontFace front_face;
 uint32_t width,height,scissor_x,scissor_y,scissor_width,scissor_height;
 uint32_t logical_width,logical_height;
 float canvas_x_scale,projection_x_scale;
 VkViewport viewport;
 VkColorComponentFlags color_mask; uint32_t depth_enable,depth_write; VkCompareOp depth_func;
 uint32_t stencil_enable;VkStencilOpState stencil;
 uint32_t blend_enable; VkBlendFactor blend_src,blend_dst; VkBlendOp blend_equation;
 VkSamplerAddressMode address_u,address_v; VkFilter min_filter,mag_filter; VkSamplerMipmapMode mip_filter;
 float min_lod,max_lod,lod_bias;
 float texture_anisotropy,texture_mip_bias;
 unsigned texture_quality_eligible;
 struct ssx3_vk_draw_sampler lightmap_sampler,reflection_sampler;
 enum ssx3_vk_fragment_kind fragment_kind;uint32_t alpha_discard;
 enum ssx3_vk_fragment_variant fragment_variant;
 enum ssx3_vk_shading_rate shading_rate;
 uint32_t alpha_test,alpha_reference;VkCompareOp alpha_compare;
 uint8_t blend_constant_rgba[4];
 struct ssx3_material_operand operands[SSX3_MAT_OPERAND_COUNT];float fog_color[4];
 float fog_bias,fog_slope;uint32_t fog_enabled;enum ssx3_vk_fog_curve fog_curve;
 unsigned source_readback;
 unsigned measure_visibility; /* Actual precise samples-passed query around this draw. */
 unsigned scenery_id;
 unsigned profile_view,profile_sky,beam_classified;
 unsigned defer_submit; /* accepted/prepared only; explicit batch flush required */
};
#define SSX3_SDK_PACKET_LIMIT 8u
struct ssx3_sdk_draw_packet {
 struct ssx3_vk_runtime_draw_request request;
 uint64_t texture_serial;
};
struct ssx3_vk_runtime_draw_target {
 struct ssx3_vk_image *color,*depth,*texture,*lightmap,*reflection;
 /* An admitted native surface supplies its single-level view. Zero retains
  * the original single-level image view. Depth may be absent. */
 VkImageView color_view;uint32_t color_level;
};
/* Bounded owner-held prepared draws; callers retain exact target/texture
 * image owners and serialize all their mutations until close. Successful
 * append means prepared, not GPU submitted or completed. */
#define SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT 2048u
#define SSX3_VK_SHADOW_PASS_LIMIT 8u
struct ssx3_vk_runtime_draw_batch;
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_append_shadow(struct ssx3_vk_context *,
 struct ssx3_vk_runtime_draw_batch *,const struct ssx3_vk_runtime_draw_target *,const struct ssx3_vk_runtime_draw_request *,const uint8_t [4]);
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_open(struct ssx3_vk_context *,
 struct ssx3_vk_runtime_pipeline_cache **,struct ssx3_vk_runtime_draw_batch **,const struct ssx3_vk_runtime_draw_target *);
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_append(struct ssx3_vk_context *,
 struct ssx3_vk_runtime_draw_batch *,const struct ssx3_vk_runtime_draw_request *);
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_append_scene(struct ssx3_vk_context *,
 struct ssx3_vk_runtime_draw_batch *,const struct ssx3_vk_runtime_draw_target *,const struct ssx3_vk_runtime_draw_request *);
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_append_target(struct ssx3_vk_context *,
 struct ssx3_vk_runtime_draw_batch *,const struct ssx3_vk_runtime_draw_target *,const struct ssx3_vk_runtime_draw_request *);
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_clear_color(struct ssx3_vk_context *,
 struct ssx3_vk_runtime_draw_batch *,const uint8_t [4]);
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_stage_tail(struct ssx3_vk_context *,
 struct ssx3_vk_runtime_draw_batch *,const struct ssx3_vk_runtime_draw_target *,const struct ssx3_vk_runtime_draw_request *,unsigned last);
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_select_tail(struct ssx3_vk_context *,
 struct ssx3_vk_runtime_draw_batch *);
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_submit(struct ssx3_vk_context *,
 struct ssx3_vk_runtime_draw_batch *);
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_wait(struct ssx3_vk_context *,
 struct ssx3_vk_runtime_draw_batch *);
/* Reuse prepared GPU resources only after the actual submission completes. */
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_rearm(struct ssx3_vk_context *,
 struct ssx3_vk_runtime_draw_batch *);
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_visibility(struct ssx3_vk_context *,
 struct ssx3_vk_runtime_draw_batch *,unsigned draw_index,uint64_t *,unsigned *available);
void ssx3_vk_runtime_draw_batch_info(const struct ssx3_vk_runtime_draw_batch *,uint64_t *,uint64_t *,unsigned *,size_t *,unsigned *);
void ssx3_vk_runtime_draw_batch_fragment_stats_info(const struct ssx3_vk_runtime_draw_batch *,
 unsigned *ranges,unsigned *total_ranges,unsigned *truncated_draws,unsigned *missing,unsigned *skipped_secondary,uint64_t *invocations);
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_close(struct ssx3_vk_context *,
 struct ssx3_vk_runtime_draw_batch **);
int ssx3_vk_runtime_draw_capture_setup_failed(const struct ssx3_vk_runtime_draw *);
unsigned ssx3_vk_runtime_sample_mask(const struct ssx3_vk_runtime_draw_request *);
size_t ssx3_vk_runtime_vertex_stride(const struct ssx3_vk_runtime_draw_request *);
int ssx3_vk_runtime_draw_request_supported(const struct ssx3_vk_runtime_draw_request *);
enum ssx3_vk_status ssx3_vk_runtime_draw_begin(struct ssx3_vk_context *,
 struct ssx3_vk_runtime_draw **,const struct ssx3_vk_runtime_draw_target *,
 const struct ssx3_vk_runtime_draw_request *);
/* Cache belongs to the surface/context; draws retain entries until close. */
enum ssx3_vk_status ssx3_vk_runtime_draw_begin_cached(struct ssx3_vk_context *,
 struct ssx3_vk_runtime_pipeline_cache **,struct ssx3_vk_runtime_draw **,
 const struct ssx3_vk_runtime_draw_target *,const struct ssx3_vk_runtime_draw_request *);
/* Create actual authored shader modules at renderer initialization. The
 * same context cache supplies them to subsequent pipeline creation. Partial
 * failure retains real modules for retry/normal cache teardown. */
enum ssx3_vk_status ssx3_vk_runtime_programs_prepare(struct ssx3_vk_context *,
 struct ssx3_vk_runtime_pipeline_cache **);
enum ssx3_vk_status ssx3_vk_runtime_pipeline_caches_forget_image(struct ssx3_vk_context *,struct ssx3_vk_image *);
enum ssx3_vk_status ssx3_vk_runtime_pipeline_cache_close(struct ssx3_vk_context *,
 struct ssx3_vk_runtime_pipeline_cache **);
enum ssx3_vk_status ssx3_vk_runtime_draw_resume(struct ssx3_vk_context *,struct ssx3_vk_runtime_draw *);
/* Returns only a real query result after this draw's normal fence completed.
 * Cleanup retirement alone never makes a visibility result available. */
enum ssx3_vk_status ssx3_vk_runtime_draw_visibility(struct ssx3_vk_context *,struct ssx3_vk_runtime_draw *,uint64_t *,unsigned *available);
enum ssx3_vk_status ssx3_vk_runtime_draw_readback(struct ssx3_vk_context *,struct ssx3_vk_runtime_draw *,void *,void *,size_t);
enum ssx3_vk_status ssx3_vk_runtime_draw_close(struct ssx3_vk_context *,struct ssx3_vk_runtime_draw **);
void ssx3_vk_runtime_draw_info(const struct ssx3_vk_runtime_draw *,uint64_t *,uint64_t *,size_t *,unsigned *);
#endif
