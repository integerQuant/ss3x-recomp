#include "runtime/vulkan/runtime_draw.h"
#include "platform/common/time.h"
#include "platform/common/frame_profile.h"
#include "runtime/render/image_version.h"
#include "runtime/render/geometry_cache.h"
#include "runtime/render/depth_logical_pack.h"
#include "platform/common/video_aspect.h"
#include "rendering/display/widescreen.h"
#include "gpu_vulkan_shaders.h"
#include <math.h>
#include <fenv.h>
#include <float.h>
#include <stdio.h>
#if defined(__x86_64__) || defined(__i386__)
#include <xmmintrin.h>
#if defined(__SSE2__)
#include <emmintrin.h>
#endif
#endif
_Static_assert(sizeof(float)==4 && FLT_RADIX==2 && FLT_MANT_DIG==24 && FLT_MAX_EXP==128,"Vulkan F32 readback requires IEEE binary32");
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
struct ssx3_material_push { uint32_t operands[27], padding; float fog[4]; };
_Static_assert(sizeof(struct ssx3_material_push)==128 && offsetof(struct ssx3_material_push,fog)==112,"material push layout");

struct native_uniform_block {
 union {struct ssx3_vk_glyph_uniforms glyph;struct ssx3_vk_sphere_uniforms sphere;struct ssx3_vk_grid_uniforms grid;} transform;
 float target_extent[4];uint32_t alpha_test[4];float texture_extent[4];
 float fog_parameters[4];uint32_t fog_control[4];float fog_color[4];
};
_Static_assert(sizeof(struct ssx3_vk_glyph_vertex)==24 && sizeof(struct ssx3_vk_billboard_vertex)==48 &&
 sizeof(struct ssx3_vk_grid_vertex)==36 && sizeof(struct ssx3_vk_sphere_vertex)==20 && sizeof(struct ssx3_vk_blit_vertex)==16 && sizeof(struct ssx3_vk_mesh_vertex)==48,"native vertex layouts");
_Static_assert(sizeof(struct ssx3_vk_glyph_uniforms)==160 && sizeof(struct ssx3_vk_sphere_uniforms)==160 && sizeof(struct ssx3_vk_grid_uniforms)==160 &&
 sizeof(struct native_uniform_block)==256 && offsetof(struct native_uniform_block,target_extent)==160 &&
 offsetof(struct native_uniform_block,alpha_test)==176 && offsetof(struct native_uniform_block,texture_extent)==192 && offsetof(struct native_uniform_block,fog_parameters)==208 &&
 offsetof(struct native_uniform_block,fog_control)==224 && offsetof(struct native_uniform_block,fog_color)==240,"native uniform layout");
_Static_assert(sizeof(struct ssx3_vk_mesh_uniforms)==2336 &&
 offsetof(struct ssx3_vk_mesh_uniforms,lighting_constant)==2048 &&
 offsetof(struct ssx3_vk_mesh_uniforms,projected_normal_rows)==2208 &&
 offsetof(struct ssx3_vk_mesh_uniforms,final_transform)==2240 &&
 offsetof(struct ssx3_vk_mesh_uniforms,viewport_scale)==2304 &&
 offsetof(struct ssx3_vk_mesh_uniforms,viewport_bias)==2320,"native mesh uniforms");
_Static_assert(sizeof(struct ssx3_vk_screen_quad_vertex)==28 &&
 sizeof(struct ssx3_vk_mesh_strip_vertex)==24 && sizeof(struct ssx3_vk_indexed_strip_vertex)==20 &&
 sizeof(struct ssx3_vk_mesh_strip_uniforms)==96 && offsetof(struct ssx3_vk_mesh_strip_uniforms,transform)==16 &&
 offsetof(struct ssx3_vk_mesh_strip_uniforms,alpha)==80 && sizeof(struct ssx3_vk_indexed_strip_uniforms)==96 &&
 offsetof(struct ssx3_vk_indexed_strip_uniforms,depth_offset)==64 &&
 offsetof(struct ssx3_vk_indexed_strip_uniforms,uv_scales)==80,"native primitive layouts");
_Static_assert(sizeof(struct ssx3_vk_mesh_secondary_uniforms)==2160 &&
 offsetof(struct ssx3_vk_mesh_secondary_uniforms,final_transform)==2048 &&
 offsetof(struct ssx3_vk_mesh_secondary_uniforms,color_rgba)==2144,"native secondary mesh uniforms");
_Static_assert(sizeof(struct ssx3_vk_patch_vertex)==60 && offsetof(struct ssx3_vk_patch_vertex,reflection_normal)==24 &&
 offsetof(struct ssx3_vk_patch_vertex,color)==36 && offsetof(struct ssx3_vk_patch_vertex,uv)==52,"native terrain vertex layout");
_Static_assert(sizeof(struct ssx3_vk_patch_uniforms)==320 && offsetof(struct ssx3_vk_patch_uniforms,clip_rows)==48 &&
 offsetof(struct ssx3_vk_patch_uniforms,lighting_constant)==112 && offsetof(struct ssx3_vk_patch_uniforms,uv_scale_offset)==272 &&
 offsetof(struct ssx3_vk_patch_uniforms,blend)==304,"native terrain uniform layout");
_Static_assert(sizeof(struct ssx3_vk_animated_point_vertex)==40 &&
 offsetof(struct ssx3_vk_animated_point_vertex,velocity_seed)==16 &&
 offsetof(struct ssx3_vk_animated_point_vertex,position_seed)==28 &&
 offsetof(struct ssx3_vk_animated_point_vertex,sequence)==36,"native particle vertex layout");
_Static_assert(sizeof(struct ssx3_vk_particle_track_uniforms)==2496 &&
 offsetof(struct ssx3_vk_particle_track_uniforms,linear_track)==416 &&
 offsetof(struct ssx3_vk_particle_track_uniforms,destination_track)==1456,"native particle snapshot layout");
_Static_assert(sizeof(struct ssx3_vk_weather_point_vertex)==32 &&
 sizeof(struct ssx3_vk_weather_point_uniforms)==1184 &&
 sizeof(struct ssx3_vk_particle_color_uniforms)==2480 &&
 offsetof(struct ssx3_vk_particle_color_uniforms,linear_track)==416 &&
 offsetof(struct ssx3_vk_particle_color_uniforms,destination_track)==1104 &&
 offsetof(struct ssx3_vk_particle_color_uniforms,color_track)==1792,"native point semantic layouts");
static int patch_fragment(enum ssx3_vk_fragment_kind f){return f>=SSX3_VK_FRAGMENT_PATCH_SURFACE&&f<=SSX3_VK_FRAGMENT_PATCH_SPECIAL;}
static int grid_layout(enum ssx3_vk_vertex_layout v){return v>=SSX3_VK_VERTEX_GRID_STANDARD&&v<=SSX3_VK_VERTEX_GRID_PROJECTED;}
static size_t semantic_uniform_size(const struct ssx3_vk_runtime_draw_request*q){
 switch(q->vertex_layout){
 case SSX3_VK_VERTEX_MESH:return sizeof(struct ssx3_vk_mesh_uniforms);
 case SSX3_VK_VERTEX_MESH_SECONDARY:return sizeof(struct ssx3_vk_mesh_secondary_uniforms);
 case SSX3_VK_VERTEX_PATCH:return sizeof(struct ssx3_vk_patch_uniforms);
 case SSX3_VK_VERTEX_PARTICLE_TRACKS:return sizeof(struct ssx3_vk_particle_track_uniforms);
 case SSX3_VK_VERTEX_WEATHER:return sizeof(struct ssx3_vk_weather_point_uniforms);
 case SSX3_VK_VERTEX_PARTICLE_COLORS:return sizeof(struct ssx3_vk_particle_color_uniforms);
 case SSX3_VK_VERTEX_WRAPPED_POINTS:return sizeof(struct ssx3_vk_wrapped_uniforms);
 case SSX3_VK_VERTEX_ANIMATED_POINTS:return sizeof(struct ssx3_vk_animated_point_uniforms);
 case SSX3_VK_VERTEX_MESH_STRIP:return sizeof(struct ssx3_vk_mesh_strip_uniforms);
 case SSX3_VK_VERTEX_INDEXED_STRIP:return sizeof(struct ssx3_vk_indexed_strip_uniforms);
 default:return 0;
 }
}
static const void *semantic_uniform_data(const struct ssx3_vk_runtime_draw_request*q){
 switch(q->vertex_layout){
 case SSX3_VK_VERTEX_MESH:return q->mesh_uniforms;
 case SSX3_VK_VERTEX_MESH_SECONDARY:return q->mesh_secondary_uniforms;
 case SSX3_VK_VERTEX_PATCH:return q->patch_uniforms;
 case SSX3_VK_VERTEX_PARTICLE_TRACKS:return q->particle_track_uniforms;
 case SSX3_VK_VERTEX_WEATHER:return q->weather_uniforms;
 case SSX3_VK_VERTEX_PARTICLE_COLORS:return q->particle_color_uniforms;
 case SSX3_VK_VERTEX_WRAPPED_POINTS:return q->wrapped_point_uniforms;
 case SSX3_VK_VERTEX_ANIMATED_POINTS:return q->animated_point_uniforms;
 case SSX3_VK_VERTEX_MESH_STRIP:return q->mesh_strip_uniforms;
 case SSX3_VK_VERTEX_INDEXED_STRIP:return q->indexed_strip_uniforms;
 default:return NULL;
 }
}
static int color_material(const struct ssx3_vk_runtime_draw_request*q){return q->fragment_kind==SSX3_VK_FRAGMENT_COLOR_MATERIAL;}
static unsigned patch_texture_arity(enum ssx3_vk_fragment_kind fragment){
 return fragment==SSX3_VK_FRAGMENT_PATCH_SURFACE||fragment==SSX3_VK_FRAGMENT_PATCH_SURFACE_BLEND||fragment==SSX3_VK_FRAGMENT_PATCH_SPECIAL?1u:2u;
}
unsigned ssx3_vk_runtime_sample_mask(const struct ssx3_vk_runtime_draw_request*q){
 if(patch_fragment(q->fragment_kind))return ((1u<<patch_texture_arity(q->fragment_kind))-1u)&~q->patch_disabled_textures;
 if(color_material(q)||q->fragment_kind==SSX3_VK_FRAGMENT_LINE_FOG||q->fragment_kind==SSX3_VK_FRAGMENT_OCCLUSION||q->fragment_kind==SSX3_VK_FRAGMENT_MESH_SECONDARY)return 0;
 return (q->fragment_kind==SSX3_VK_FRAGMENT_GRID_REFLECTED||q->fragment_kind==SSX3_VK_FRAGMENT_MESH_REFLECTED)?7u:q->fragment_kind==SSX3_VK_FRAGMENT_GRID_STANDARD?3u:1u;
}
static struct ssx3_vk_image *sample_image(const struct ssx3_vk_runtime_draw_target*t,unsigned i){return i==0?t->texture:i==1?t->lightmap:t->reflection;}
static struct ssx3_vk_draw_sampler sample_state(const struct ssx3_vk_runtime_draw_request*q,unsigned i){
 if(i==1)return q->lightmap_sampler;if(i==2)return q->reflection_sampler;
 return (struct ssx3_vk_draw_sampler){q->address_u,q->address_v,q->min_filter,q->mag_filter,q->mip_filter,q->min_lod,q->max_lod,q->lod_bias};
}
static struct ssx3_vk_draw_sampler effective_sample_state(const struct ssx3_vk_runtime_draw_request*q,unsigned i,const VkPhysicalDeviceLimits*limits){
 struct ssx3_vk_draw_sampler s=sample_state(q,i);
 if(q->texture_anisotropy>0.0f)s.min_filter=s.mag_filter=VK_FILTER_LINEAR;
 if(q->texture_mip_bias!=0.0f){double value=(double)s.lod_bias+(double)q->texture_mip_bias;
  if(value>limits->maxSamplerLodBias)value=limits->maxSamplerLodBias;
  if(value<-(double)limits->maxSamplerLodBias)value=-(double)limits->maxSamplerLodBias;
  s.lod_bias=(float)value;}
 return s;
}
static int sampler_valid(struct ssx3_vk_draw_sampler s){
 return s.address_u>=VK_SAMPLER_ADDRESS_MODE_REPEAT&&s.address_u<=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE&&
  s.address_v>=VK_SAMPLER_ADDRESS_MODE_REPEAT&&s.address_v<=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE&&
  s.min_filter>=VK_FILTER_NEAREST&&s.min_filter<=VK_FILTER_LINEAR&&s.mag_filter>=VK_FILTER_NEAREST&&s.mag_filter<=VK_FILTER_LINEAR&&
  s.mip_filter>=VK_SAMPLER_MIPMAP_MODE_NEAREST&&s.mip_filter<=VK_SAMPLER_MIPMAP_MODE_LINEAR&&isfinite(s.min_lod)&&isfinite(s.max_lod)&&isfinite(s.lod_bias)&&s.min_lod<=s.max_lod;
}
size_t ssx3_vk_runtime_vertex_stride(const struct ssx3_vk_runtime_draw_request*q){
 switch(q->vertex_layout){
 case SSX3_VK_VERTEX_GLYPH:return sizeof(struct ssx3_vk_glyph_vertex);
 case SSX3_VK_VERTEX_BILLBOARD:return sizeof(struct ssx3_vk_billboard_vertex);
 case SSX3_VK_VERTEX_SPHERE:return sizeof(struct ssx3_vk_sphere_vertex);
 case SSX3_VK_VERTEX_BLIT:return sizeof(struct ssx3_vk_blit_vertex);
 case SSX3_VK_VERTEX_MESH:case SSX3_VK_VERTEX_MESH_SECONDARY:return sizeof(struct ssx3_vk_mesh_vertex);
 case SSX3_VK_VERTEX_PATCH:return sizeof(struct ssx3_vk_patch_vertex);
 case SSX3_VK_VERTEX_PARTICLE_TRACKS:case SSX3_VK_VERTEX_PARTICLE_COLORS:case SSX3_VK_VERTEX_ANIMATED_POINTS:return sizeof(struct ssx3_vk_animated_point_vertex);
 case SSX3_VK_VERTEX_WRAPPED_POINTS:return sizeof(struct ssx3_vk_wrapped_vertex);
 case SSX3_VK_VERTEX_WEATHER:return sizeof(struct ssx3_vk_weather_point_vertex);
 case SSX3_VK_VERTEX_SCREEN_QUAD:return sizeof(struct ssx3_vk_screen_quad_vertex);
 case SSX3_VK_VERTEX_OCCLUSION:return sizeof(struct ssx3_vk_occlusion_vertex);
 case SSX3_VK_VERTEX_MESH_STRIP:return sizeof(struct ssx3_vk_mesh_strip_vertex);
 case SSX3_VK_VERTEX_INDEXED_STRIP:return sizeof(struct ssx3_vk_indexed_strip_vertex);
 case SSX3_VK_VERTEX_GRID_STANDARD:case SSX3_VK_VERTEX_GRID_REFLECTED:case SSX3_VK_VERTEX_GRID_PROJECTED:return sizeof(struct ssx3_vk_grid_vertex);
 default:return color_material(q)?64u:48u;
 }
}

/* Native shader objects are owned by the graphics context, shared by actual
 * pipeline consumers, and retired with that context's cache. Creation does
 * not submit a draw or claim any GPU completion. */
struct native_program_source {const uint32_t *words;size_t bytes;};
static const struct native_program_source native_program_sources[]={
 {ssx3_vk_authored_draw_vert_spv,sizeof ssx3_vk_authored_draw_vert_spv},
 {ssx3_vk_native_blit_frag_spv,sizeof ssx3_vk_native_blit_frag_spv},
 {ssx3_vk_native_blit_vert_spv,sizeof ssx3_vk_native_blit_vert_spv},
 {ssx3_vk_native_color_frag_spv,sizeof ssx3_vk_native_color_frag_spv},
 {ssx3_vk_native_glyph_vert_spv,sizeof ssx3_vk_native_glyph_vert_spv},
 {ssx3_vk_native_grid_projected_frag_spv,sizeof ssx3_vk_native_grid_projected_frag_spv},
 {ssx3_vk_native_grid_reflected_frag_spv,sizeof ssx3_vk_native_grid_reflected_frag_spv},
 {ssx3_vk_native_grid_standard_frag_spv,sizeof ssx3_vk_native_grid_standard_frag_spv},
 {ssx3_vk_native_grid_vert_spv,sizeof ssx3_vk_native_grid_vert_spv},
 {ssx3_vk_native_indexed_strip_frag_spv,sizeof ssx3_vk_native_indexed_strip_frag_spv},
 {ssx3_vk_native_indexed_strip_vert_spv,sizeof ssx3_vk_native_indexed_strip_vert_spv},
 {ssx3_vk_native_line_fog_frag_spv,sizeof ssx3_vk_native_line_fog_frag_spv},
 {ssx3_vk_native_line_fog_vert_spv,sizeof ssx3_vk_native_line_fog_vert_spv},
 {ssx3_vk_native_mesh_basic_frag_spv,sizeof ssx3_vk_native_mesh_basic_frag_spv},
 {ssx3_vk_native_mesh_reflected_frag_spv,sizeof ssx3_vk_native_mesh_reflected_frag_spv},
 {ssx3_vk_native_mesh_secondary_frag_spv,sizeof ssx3_vk_native_mesh_secondary_frag_spv},
 {ssx3_vk_native_mesh_secondary_vert_spv,sizeof ssx3_vk_native_mesh_secondary_vert_spv},
 {ssx3_vk_native_mesh_strip_frag_spv,sizeof ssx3_vk_native_mesh_strip_frag_spv},
 {ssx3_vk_native_mesh_strip_vert_spv,sizeof ssx3_vk_native_mesh_strip_vert_spv},
 {ssx3_vk_native_mesh_vert_spv,sizeof ssx3_vk_native_mesh_vert_spv},
 {ssx3_vk_native_occlusion_frag_spv,sizeof ssx3_vk_native_occlusion_frag_spv},
 {ssx3_vk_native_occlusion_vert_spv,sizeof ssx3_vk_native_occlusion_vert_spv},
 {ssx3_vk_native_particle_tracks_frag_spv,sizeof ssx3_vk_native_particle_tracks_frag_spv},
 {ssx3_vk_native_particle_tracks_vert_spv,sizeof ssx3_vk_native_particle_tracks_vert_spv},
 {ssx3_vk_native_weather_points_vert_spv,sizeof ssx3_vk_native_weather_points_vert_spv},
 {ssx3_vk_native_weather_points_frag_spv,sizeof ssx3_vk_native_weather_points_frag_spv},
 {ssx3_vk_native_particle_color_tracks_vert_spv,sizeof ssx3_vk_native_particle_color_tracks_vert_spv},
 {ssx3_vk_native_particle_color_tracks_frag_spv,sizeof ssx3_vk_native_particle_color_tracks_frag_spv},
 {ssx3_vk_native_wrapped_points_vert_spv,sizeof ssx3_vk_native_wrapped_points_vert_spv},
 {ssx3_vk_native_animated_points_vert_spv,sizeof ssx3_vk_native_animated_points_vert_spv},
 {ssx3_vk_native_patch_basic_vert_spv,sizeof ssx3_vk_native_patch_basic_vert_spv},
 {ssx3_vk_native_patch_detail_blend_frag_disabled1_spv,sizeof ssx3_vk_native_patch_detail_blend_frag_disabled1_spv},
 {ssx3_vk_native_patch_detail_blend_frag_disabled2_spv,sizeof ssx3_vk_native_patch_detail_blend_frag_disabled2_spv},
 {ssx3_vk_native_patch_detail_blend_frag_disabled3_spv,sizeof ssx3_vk_native_patch_detail_blend_frag_disabled3_spv},
 {ssx3_vk_native_patch_detail_blend_frag_no_alpha_spv,sizeof ssx3_vk_native_patch_detail_blend_frag_no_alpha_spv},
 {ssx3_vk_native_patch_detail_blend_frag_spv,sizeof ssx3_vk_native_patch_detail_blend_frag_spv},
 {ssx3_vk_native_patch_detail_frag_disabled1_spv,sizeof ssx3_vk_native_patch_detail_frag_disabled1_spv},
 {ssx3_vk_native_patch_detail_frag_disabled2_spv,sizeof ssx3_vk_native_patch_detail_frag_disabled2_spv},
 {ssx3_vk_native_patch_detail_frag_disabled3_spv,sizeof ssx3_vk_native_patch_detail_frag_disabled3_spv},
 {ssx3_vk_native_patch_detail_frag_no_alpha_spv,sizeof ssx3_vk_native_patch_detail_frag_no_alpha_spv},
 {ssx3_vk_native_patch_detail_frag_spv,sizeof ssx3_vk_native_patch_detail_frag_spv},
 {ssx3_vk_native_patch_reflection_blend_frag_disabled1_spv,sizeof ssx3_vk_native_patch_reflection_blend_frag_disabled1_spv},
 {ssx3_vk_native_patch_reflection_blend_frag_disabled2_spv,sizeof ssx3_vk_native_patch_reflection_blend_frag_disabled2_spv},
 {ssx3_vk_native_patch_reflection_blend_frag_disabled3_spv,sizeof ssx3_vk_native_patch_reflection_blend_frag_disabled3_spv},
 {ssx3_vk_native_patch_reflection_blend_frag_no_alpha_spv,sizeof ssx3_vk_native_patch_reflection_blend_frag_no_alpha_spv},
 {ssx3_vk_native_patch_reflection_blend_frag_spv,sizeof ssx3_vk_native_patch_reflection_blend_frag_spv},
 {ssx3_vk_native_patch_reflection_frag_disabled1_spv,sizeof ssx3_vk_native_patch_reflection_frag_disabled1_spv},
 {ssx3_vk_native_patch_reflection_frag_disabled2_spv,sizeof ssx3_vk_native_patch_reflection_frag_disabled2_spv},
 {ssx3_vk_native_patch_reflection_frag_disabled3_spv,sizeof ssx3_vk_native_patch_reflection_frag_disabled3_spv},
 {ssx3_vk_native_patch_reflection_frag_no_alpha_spv,sizeof ssx3_vk_native_patch_reflection_frag_no_alpha_spv},
 {ssx3_vk_native_patch_reflection_frag_spv,sizeof ssx3_vk_native_patch_reflection_frag_spv},
 {ssx3_vk_native_patch_special_frag_disabled1_spv,sizeof ssx3_vk_native_patch_special_frag_disabled1_spv},
 {ssx3_vk_native_patch_special_frag_no_alpha_no_depth_spv,sizeof ssx3_vk_native_patch_special_frag_no_alpha_no_depth_spv},
 {ssx3_vk_native_patch_special_frag_no_alpha_spv,sizeof ssx3_vk_native_patch_special_frag_no_alpha_spv},
 {ssx3_vk_native_patch_special_frag_no_depth_spv,sizeof ssx3_vk_native_patch_special_frag_no_depth_spv},
 {ssx3_vk_native_patch_special_frag_spv,sizeof ssx3_vk_native_patch_special_frag_spv},
 {ssx3_vk_native_patch_surface_blend_frag_disabled1_spv,sizeof ssx3_vk_native_patch_surface_blend_frag_disabled1_spv},
 {ssx3_vk_native_patch_surface_blend_frag_no_alpha_spv,sizeof ssx3_vk_native_patch_surface_blend_frag_no_alpha_spv},
 {ssx3_vk_native_patch_surface_blend_frag_spv,sizeof ssx3_vk_native_patch_surface_blend_frag_spv},
 {ssx3_vk_native_patch_surface_frag_disabled1_spv,sizeof ssx3_vk_native_patch_surface_frag_disabled1_spv},
 {ssx3_vk_native_patch_surface_frag_no_alpha_no_depth_spv,sizeof ssx3_vk_native_patch_surface_frag_no_alpha_no_depth_spv},
 {ssx3_vk_native_patch_surface_frag_no_alpha_spv,sizeof ssx3_vk_native_patch_surface_frag_no_alpha_spv},
 {ssx3_vk_native_patch_surface_frag_no_depth_spv,sizeof ssx3_vk_native_patch_surface_frag_no_depth_spv},
 {ssx3_vk_native_patch_surface_frag_spv,sizeof ssx3_vk_native_patch_surface_frag_spv},
 {ssx3_vk_native_screen_quad_frag_spv,sizeof ssx3_vk_native_screen_quad_frag_spv},
 {ssx3_vk_native_screen_quad_vert_spv,sizeof ssx3_vk_native_screen_quad_vert_spv},
 {ssx3_vk_native_sphere_fog_frag_spv,sizeof ssx3_vk_native_sphere_fog_frag_spv},
 {ssx3_vk_native_sphere_vert_spv,sizeof ssx3_vk_native_sphere_vert_spv},
 {ssx3_vk_native_textured_frag_spv,sizeof ssx3_vk_native_textured_frag_spv},
 {ssx3_vk_runtime_color_vert_spv,sizeof ssx3_vk_runtime_color_vert_spv},
};
enum { NATIVE_PROGRAM_COUNT=sizeof native_program_sources/sizeof native_program_sources[0] };

enum { PIPELINE_CACHE_SETS=512, PIPELINE_CACHE_WAYS=8, PIPELINE_CACHE_LIMIT=PIPELINE_CACHE_SETS*PIPELINE_CACHE_WAYS };
struct pipeline_key {
 VkPrimitiveTopology topology;VkCullModeFlags cull_mode;VkFrontFace front_face;
 unsigned has_depth;VkSampleCountFlagBits samples;enum ssx3_vk_vertex_layout vertex_layout;
 uint32_t fragment_kind,patch_variant,patch_disabled_textures,alpha_discard,fragment_variant,shading_rate,color_mask,depth_enable,depth_write,depth_func;
 uint32_t blend_enable,blend_src,blend_dst,blend_equation;
 uint32_t stencil_enable;VkStencilOp stencil_fail,stencil_pass,stencil_depth_fail;VkCompareOp stencil_compare;
};
struct pipeline_entry {
 struct pipeline_key key;uint64_t hash,last_used;unsigned refs,live;
 VkRenderPass pass;VkDescriptorSetLayout descriptor_layout;VkPipelineLayout layout;VkPipeline pipeline;
};
#define DRAW_OBJECT_POOL_LIMIT 16u
enum { SAMPLER_CACHE_SETS=128, SAMPLER_CACHE_WAYS=4, SAMPLER_CACHE_LIMIT=SAMPLER_CACHE_SETS*SAMPLER_CACHE_WAYS };
#define FRAMEBUFFER_CACHE_LIMIT 32u
#define BATCH_SEEN_IMAGE_SLOTS 16384u
_Static_assert(BATCH_SEEN_IMAGE_SLOTS>3u*SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT,"sample table needs a free slot");
struct batch_samples {
 struct ssx3_vk_image *images[3u*SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT];
 struct {uint32_t stamp,index;} slots[BATCH_SEEN_IMAGE_SLOTS];
 uint32_t stamp,count;
};
#define BATCH_ARENA_INITIAL_BYTES (8u*1024u*1024u)
#define BATCH_ARENA_MAX_BYTES (32u*1024u*1024u)
_Static_assert(BATCH_ARENA_MAX_BYTES<=INT32_MAX,"batch vertex base must fit vkCmdDrawIndexed");
struct draw_sampler_slot {VkSampler sampler;uint64_t hash;uint32_t min_filter,mag_filter,mip_filter,address_u,address_v;float min_lod,max_lod,lod_bias,max_anisotropy;uint64_t last_used;unsigned refs;};
struct draw_descriptor_slot {VkDescriptorPool pool;unsigned leased;};
enum { BATCH_DESCRIPTOR_LOOKUP=512,BATCH_DESCRIPTOR_KINDS=16,BATCH_DESCRIPTOR_CAPACITY=2*SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT };
struct batch_descriptor {VkDescriptorSet set;struct batch_descriptor *next;};
struct batch_descriptor_list {
 VkDescriptorSetLayout layout;
 struct batch_descriptor *head,*available;
};
struct draw_framebuffer_slot {VkFramebuffer fb;uint64_t color_id,depth_id;VkImageView color_view,depth_view,color_resolve_view,depth_resolve_view;VkRenderPass pass;uint32_t width,height;unsigned has_depth,refs;uint64_t last_used;};
#define VERTEX_POOL_LIMIT 16u
#define VERTEX_POOL_MAX_BUFFER (256u*1024u)
struct vertex_pool_slot {struct ssx3_vk_buffer buffer;unsigned leased,ready;};
struct ssx3_vk_runtime_draw_batch;
struct batch_semantic_snapshot {
 size_t size;
 VkDeviceSize offset;
 unsigned char bytes[4096];
};
enum fragment_stat_category {
 FRAG_CAT_SHADOW=0,
 FRAG_CAT_SKY=1,
 FRAG_CAT_TERRAIN_BASE=2,
 FRAG_CAT_TERRAIN_PROJECTED=3,
 FRAG_CAT_SURFACE_OPAQUE=4,
 FRAG_CAT_SURFACE_CUTOUT=5,
 FRAG_CAT_SURFACE_BLENDED=6,
 FRAG_CAT_DETAIL_OPAQUE=7,
 FRAG_CAT_DETAIL_CUTOUT=8,
 FRAG_CAT_DETAIL_BLENDED=9,
 FRAG_CAT_BEAM_ALPHA_OFF=10,
 FRAG_CAT_BEAM_ALPHA_ON=11,
 FRAG_CAT_MESH_OPAQUE=12,
 FRAG_CAT_MESH_CUTOUT=13,
 FRAG_CAT_MESH_BLENDED=14,
 FRAG_CAT_EFFECTS=15,
 FRAG_CAT_OCCLUSION=16,
 FRAG_CAT_OTHER=17
};
struct fragment_stat_sampler {
 uint32_t min_filter,mag_filter,mip_filter,address_u,address_v;
 uint32_t min_lod_bits,max_lod_bits,lod_bias_bits;
};
struct fragment_stat_key {
 unsigned view,shadow;
 enum fragment_stat_category category;
 enum ssx3_vk_vertex_layout vertex_layout;
 enum ssx3_vk_fragment_kind fragment_kind;
 uint32_t patch_variant,patch_disabled_textures,fragment_variant,shading_rate;
 uint32_t alpha_discard,alpha_test,alpha_compare,alpha_reference;
 uint32_t depth_enable,depth_write,depth_func,stencil_enable;
 uint32_t blend_enable,blend_src,blend_dst,blend_equation;
 uint32_t sample_mask,anisotropy_bits;
 struct fragment_stat_sampler samplers[3];
 uint32_t width,height,samples;
};
struct fragment_stat_range {
 unsigned pass,first,count;
 uint64_t vertices,indices;
 struct fragment_stat_key key;
};
#define PATCH_LIGHTING_BYTES (10u*4u*sizeof(float))
#define PATCH_LIGHTING_SLOTS 4096u
struct patch_lighting_table {
 struct { uint32_t stamp,index; uint64_t hash; } slots[PATCH_LIGHTING_SLOTS];
 unsigned char unique[SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT][PATCH_LIGHTING_BYTES];
 unsigned char last[PATCH_LIGHTING_BYTES];
 uint32_t stamp,count;
 unsigned last_valid;
};
struct ssx3_vk_runtime_pipeline_cache {
 struct ssx3_vk_runtime_pipeline_cache **slot;struct ssx3_vk_context *context;
 struct ssx3_vk_runtime_pipeline_cache *next;
 uintptr_t cookie;VkDevice device;unsigned registered;
 VkPipelineCache vk_pipeline_cache;
 VkRenderPass shared_pass[3][2];
 uint64_t lru_clock;
 VkShaderModule programs[NATIVE_PROGRAM_COUNT];
 struct pipeline_entry entries[PIPELINE_CACHE_LIMIT];
 struct pipeline_entry *last_pipeline;
 struct vertex_pool_slot vertex_slots[VERTEX_POOL_LIMIT],uniform_slots[VERTEX_POOL_LIMIT],semantic_slots[VERTEX_POOL_LIMIT],index_slots[VERTEX_POOL_LIMIT];
 struct draw_sampler_slot samplers[SAMPLER_CACHE_LIMIT];
 struct draw_descriptor_slot descriptors[DRAW_OBJECT_POOL_LIMIT];
 struct draw_framebuffer_slot framebuffers[FRAMEBUFFER_CACHE_LIMIT];
 struct ssx3_vk_runtime_draw_batch *batch_pool_owner;
 VkCommandBuffer tail_commands;
 VkDescriptorPool batch_descriptor_pool;
 struct batch_descriptor_list batch_layouts[BATCH_DESCRIPTOR_KINDS];
 struct batch_descriptor batch_sets[BATCH_DESCRIPTOR_CAPACITY];
 unsigned batch_allocated;
 uint64_t descriptor_allocations,descriptor_reuses;
 struct native_uniform_block batch_uniform_snapshot;
 VkDeviceSize batch_uniform_offset;
 unsigned batch_uniform_valid;
 struct batch_semantic_snapshot batch_semantics[4];
 uint64_t uniform_hits,uniform_bytes_saved;
 uint64_t semantic_hits,semantic_bytes_saved;
 uint64_t patch_lighting_draws,patch_lighting_same_prev,patch_lighting_same_prev_diff_xform;
 uint64_t patch_lighting_repeat,patch_lighting_repeat_diff_xform,patch_lighting_unique_total;
 struct patch_lighting_table *patch_lighting;
 struct ssx3_vk_runtime_draw *batch_descriptors[BATCH_DESCRIPTOR_LOOKUP],*last_descriptor;
 uint64_t descriptor_hits,adjacent_hits,vertex_binds_saved,index_binds_saved;
 VkQueryPool batch_queries;
 VkQueryPool batch_stat_queries;
 struct fragment_stat_range *batch_stat_ranges;
 unsigned batch_query_count,batch_results_valid;
 uint64_t batch_results[SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT];
 struct ssx3_vk_runtime_draw *batch_draw_slots;
 struct ssx3_vk_buffer batch_geom_arena,batch_uniform_arena;
 VkDeviceSize batch_geom_used,batch_uniform_used;
 VkDeviceSize batch_geom_target_size,batch_uniform_target_size;
 unsigned batch_geom_grow,batch_uniform_grow;
 unsigned reuse_geometry,geometry_local;
 struct ssx3_geometry_cache *geometry;
 uint64_t geometry_hits,geometry_saved,geometry_stored,geometry_resets,geometry_evictions,geometry_transient;
 struct batch_samples *batch_samples;
 unsigned format_checks_ready,r16_sscaled_ok,rgba8_linear_ok;
};
static uint64_t sampler_key_hash(struct ssx3_vk_draw_sampler s,float anisotropy){
 uint32_t f0,f1,f2,f3;
 memcpy(&f0,&s.min_lod,4);memcpy(&f1,&s.max_lod,4);memcpy(&f2,&s.lod_bias,4);
 memcpy(&f3,&anisotropy,4);
 if(f0==0x80000000u)f0=0;if(f1==0x80000000u)f1=0;if(f2==0x80000000u)f2=0;
 uint32_t words[9]={(uint32_t)s.min_filter,(uint32_t)s.mag_filter,(uint32_t)s.mip_filter,
  (uint32_t)s.address_u,(uint32_t)s.address_v,f0,f1,f2,f3};
 uint64_t h=UINT64_C(14695981039346656037);
 for(unsigned i=0;i<9;i++){h^=words[i];h*=UINT64_C(1099511628211);}
 return h;
}
static VkDeviceSize align_up_vk(VkDeviceSize v,VkDeviceSize align){
 if(align<=1u)return v;
 VkDeviceSize rem=v%align;
 return rem?v+(align-rem):v;
}
static struct pipeline_key pipeline_key_from(const struct ssx3_vk_runtime_draw_request*q,unsigned has_depth,VkSampleCountFlagBits samples,unsigned dynamic){
 struct pipeline_key k={.topology=q->topology,.cull_mode=q->cull_mode,.front_face=q->front_face,
 .has_depth=has_depth,.samples=samples,.vertex_layout=q->vertex_layout,.fragment_kind=q->fragment_kind,
 .patch_variant=q->vertex_layout==SSX3_VK_VERTEX_PATCH?(uint32_t)q->patch_variant:0,.patch_disabled_textures=q->patch_disabled_textures,.alpha_discard=q->alpha_discard,
 .fragment_variant=(uint32_t)q->fragment_variant,.shading_rate=(uint32_t)q->shading_rate,
 .color_mask=q->color_mask,.depth_enable=q->depth_enable,.depth_write=q->depth_write,.depth_func=q->depth_func,
 .blend_enable=q->blend_enable,.blend_src=q->blend_src,.blend_dst=q->blend_dst,.blend_equation=q->blend_equation,
 .stencil_enable=q->stencil_enable,.stencil_fail=q->stencil.failOp,.stencil_pass=q->stencil.passOp,
 .stencil_depth_fail=q->stencil.depthFailOp,.stencil_compare=q->stencil.compareOp};
 if(dynamic){
  k.cull_mode=0;k.front_face=0;k.color_mask=0;
  k.depth_enable=k.blend_enable=k.stencil_enable=0;
 }
 if(!k.depth_enable)k.depth_write=k.depth_func=0;
 if(!k.blend_enable)k.blend_src=k.blend_dst=k.blend_equation=0;
 if(!k.stencil_enable){k.stencil_fail=k.stencil_pass=k.stencil_depth_fail=VK_STENCIL_OP_KEEP;k.stencil_compare=VK_COMPARE_OP_NEVER;}
 return k;
}
static int pipeline_key_equal(const struct pipeline_key*a,const struct pipeline_key*b){
 return a->topology==b->topology&&a->cull_mode==b->cull_mode&&a->front_face==b->front_face&&a->has_depth==b->has_depth&&a->samples==b->samples&&a->vertex_layout==b->vertex_layout&&
  a->fragment_kind==b->fragment_kind&&a->patch_variant==b->patch_variant&&a->patch_disabled_textures==b->patch_disabled_textures&&a->alpha_discard==b->alpha_discard&&
  a->fragment_variant==b->fragment_variant&&a->shading_rate==b->shading_rate&&a->color_mask==b->color_mask&&
  a->depth_enable==b->depth_enable&&a->depth_write==b->depth_write&&a->depth_func==b->depth_func&&
  a->blend_enable==b->blend_enable&&a->blend_src==b->blend_src&&a->blend_dst==b->blend_dst&&a->blend_equation==b->blend_equation&&
  a->stencil_enable==b->stencil_enable&&a->stencil_fail==b->stencil_fail&&a->stencil_pass==b->stencil_pass&&
  a->stencil_depth_fail==b->stencil_depth_fail&&a->stencil_compare==b->stencil_compare;
}
static uint64_t pipeline_key_hash(const struct pipeline_key *k){
 uint32_t words[]={
  (uint32_t)k->topology,(uint32_t)k->cull_mode,(uint32_t)k->front_face,k->has_depth,(uint32_t)k->samples,
  (uint32_t)k->vertex_layout,k->fragment_kind,k->patch_variant,k->patch_disabled_textures,
  k->alpha_discard,k->fragment_variant,k->shading_rate,k->color_mask,k->depth_enable,k->depth_write,(uint32_t)k->depth_func,
  k->blend_enable,(uint32_t)k->blend_src,(uint32_t)k->blend_dst,(uint32_t)k->blend_equation,
  k->stencil_enable,(uint32_t)k->stencil_fail,(uint32_t)k->stencil_pass,
  (uint32_t)k->stencil_depth_fail,(uint32_t)k->stencil_compare
 };
 uint64_t h=UINT64_C(14695981039346656037);
 for(unsigned i=0;i<sizeof words/sizeof words[0];i++){h^=words[i];h*=UINT64_C(1099511628211);}
 return h;
}
static int pipeline_cache_owner(struct ssx3_vk_context*c,struct ssx3_vk_runtime_pipeline_cache*p){
 return c&&c->original_self==c&&p&&p->slot&&*p->slot==p&&p->context==c&&p->cookie==c->owner_cookie&&p->device==c->device;
}
static enum ssx3_vk_status pipeline_cache_get(struct ssx3_vk_context*c,struct ssx3_vk_runtime_pipeline_cache**slot,
 struct ssx3_vk_runtime_pipeline_cache**out){
 *out=NULL;if(!slot)return SSX3_VK_OK;
 if(*slot){if(!pipeline_cache_owner(c,*slot))return SSX3_VK_ARGUMENT;*out=*slot;return SSX3_VK_OK;}
 struct ssx3_vk_runtime_pipeline_cache*p=calloc(1,sizeof *p);
 if(!p)return SSX3_VK_OK; /* Optional cache allocation: normal draw-owned path. */
 enum ssx3_vk_status st=ssx3_vk_child_open(c);if(st){free(p);return st;}
 VkPipelineCacheCreateInfo pci={.sType=VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
 if(vkCreatePipelineCache(c->device,&pci,NULL,&p->vk_pipeline_cache)!=VK_SUCCESS)p->vk_pipeline_cache=VK_NULL_HANDLE;
 p->slot=slot;p->context=c;p->cookie=c->owner_cookie;p->device=c->device;p->registered=1;
 p->batch_geom_target_size=BATCH_ARENA_INITIAL_BYTES;p->batch_uniform_target_size=BATCH_ARENA_INITIAL_BYTES;
 const char *reuse=getenv("SSX3_VK_GEOMETRY_CACHE");
 p->reuse_geometry=!reuse||!strcmp(reuse,"1");
 p->next=c->runtime_caches;c->runtime_caches=p;
 *slot=p;*out=p;return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_runtime_pipeline_caches_forget_image(struct ssx3_vk_context*c,struct ssx3_vk_image*image){
 if(!c||c->original_self!=c||!image||image->owner!=c)return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 if(!c->device_lost&&c->command_state!=SSX3_VK_IDLE)return SSX3_VK_BUSY;
 VkImageView v=image->view,r=image->resolve?image->resolve->view:VK_NULL_HANDLE;
 for(struct ssx3_vk_runtime_pipeline_cache*p=c->runtime_caches;p;p=p->next){
  if(!pipeline_cache_owner(c,p))return SSX3_VK_ARGUMENT;
  for(unsigned i=0;i<FRAMEBUFFER_CACHE_LIMIT;i++){struct draw_framebuffer_slot*f=&p->framebuffers[i];
   if(f->fb&&((v&&(f->color_view==v||f->depth_view==v||f->color_resolve_view==v||f->depth_resolve_view==v))||(r&&(f->color_view==r||f->depth_view==r||f->color_resolve_view==r||f->depth_resolve_view==r)))&&f->refs)return SSX3_VK_BUSY;
  }
 }
 enum ssx3_vk_status st=ssx3_vk_retire_for_cleanup(c);if(st)return st;
 for(struct ssx3_vk_runtime_pipeline_cache*p=c->runtime_caches;p;p=p->next)for(unsigned i=0;i<FRAMEBUFFER_CACHE_LIMIT;i++){
  struct draw_framebuffer_slot*f=&p->framebuffers[i];
  if(f->fb&&((v&&(f->color_view==v||f->depth_view==v||f->color_resolve_view==v||f->depth_resolve_view==v))||(r&&(f->color_view==r||f->depth_view==r||f->color_resolve_view==r||f->depth_resolve_view==r)))){vkDestroyFramebuffer(c->device,f->fb,NULL);memset(f,0,sizeof *f);}
 }
 return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_runtime_pipeline_cache_close(struct ssx3_vk_context*c,struct ssx3_vk_runtime_pipeline_cache**slot){
 if(!c||!slot)return SSX3_VK_ARGUMENT;if(!*slot)return SSX3_VK_OK;
 struct ssx3_vk_runtime_pipeline_cache*p=*slot;
 if(!pipeline_cache_owner(c,p)||p->slot!=slot)return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 if(!c->device_lost&&c->command_state!=SSX3_VK_IDLE)return SSX3_VK_BUSY;
 if(p->batch_pool_owner)return SSX3_VK_BUSY;
 for(unsigned i=0;i<PIPELINE_CACHE_LIMIT;i++)if(p->entries[i].refs)return SSX3_VK_BUSY;
 for(unsigned i=0;i<VERTEX_POOL_LIMIT;i++)if(p->vertex_slots[i].leased||p->uniform_slots[i].leased||p->semantic_slots[i].leased||p->index_slots[i].leased)return SSX3_VK_BUSY;
 for(unsigned i=0;i<SAMPLER_CACHE_LIMIT;i++)if(p->samplers[i].refs)return SSX3_VK_BUSY;
 for(unsigned i=0;i<DRAW_OBJECT_POOL_LIMIT;i++)if(p->descriptors[i].leased)return SSX3_VK_BUSY;
 for(unsigned i=0;i<FRAMEBUFFER_CACHE_LIMIT;i++)if(p->framebuffers[i].refs)return SSX3_VK_BUSY;
 enum ssx3_vk_status st=ssx3_vk_retire_for_cleanup(c);if(st)return st;
 if(p->tail_commands){
  vkFreeCommandBuffers(c->device,c->command_pool,1,&p->tail_commands);
  p->tail_commands=VK_NULL_HANDLE;
 }
 st=ssx3_vk_buffer_close(c,&p->batch_geom_arena);if(st)return st;
 if(p->geometry)p->geometry_evictions+=p->geometry->evictions;
 free(p->geometry);p->geometry=NULL;
 if(c->profiling_enabled&&p->geometry_stored)fprintf(stderr,"NATIVE_GEOMETRY_CACHE local=%u hits=%llu saved_bytes=%llu stored_bytes=%llu resets=%llu page_evictions=%llu transient_bytes=%llu\n",
  p->geometry_local,(unsigned long long)p->geometry_hits,(unsigned long long)p->geometry_saved,
  (unsigned long long)p->geometry_stored,(unsigned long long)p->geometry_resets,
  (unsigned long long)p->geometry_evictions,(unsigned long long)p->geometry_transient);
 st=ssx3_vk_buffer_close(c,&p->batch_uniform_arena);if(st)return st;
 for(unsigned i=0;i<VERTEX_POOL_LIMIT;i++){st=ssx3_vk_buffer_close(c,&p->vertex_slots[i].buffer);if(st)return st;p->vertex_slots[i].ready=0;st=ssx3_vk_buffer_close(c,&p->uniform_slots[i].buffer);if(st)return st;p->uniform_slots[i].ready=0;st=ssx3_vk_buffer_close(c,&p->semantic_slots[i].buffer);if(st)return st;p->semantic_slots[i].ready=0;st=ssx3_vk_buffer_close(c,&p->index_slots[i].buffer);if(st)return st;p->index_slots[i].ready=0;}
 if(p->batch_queries){vkDestroyQueryPool(c->device,p->batch_queries,NULL);p->batch_queries=VK_NULL_HANDLE;}
 if(p->batch_stat_queries){vkDestroyQueryPool(c->device,p->batch_stat_queries,NULL);p->batch_stat_queries=VK_NULL_HANDLE;}
 free(p->batch_stat_ranges);p->batch_stat_ranges=NULL;
 free(p->patch_lighting);p->patch_lighting=NULL;
 if(p->batch_descriptor_pool){vkDestroyDescriptorPool(c->device,p->batch_descriptor_pool,NULL);p->batch_descriptor_pool=VK_NULL_HANDLE;}
 for(unsigned i=0;i<BATCH_DESCRIPTOR_KINDS;i++)if(p->batch_layouts[i].layout){
  vkDestroyDescriptorSetLayout(c->device,p->batch_layouts[i].layout,NULL);p->batch_layouts[i].layout=VK_NULL_HANDLE;
 }
 for(unsigned i=0;i<DRAW_OBJECT_POOL_LIMIT;i++){if(p->descriptors[i].pool){vkDestroyDescriptorPool(c->device,p->descriptors[i].pool,NULL);p->descriptors[i].pool=VK_NULL_HANDLE;}}
 for(unsigned i=0;i<FRAMEBUFFER_CACHE_LIMIT;i++){if(p->framebuffers[i].fb){vkDestroyFramebuffer(c->device,p->framebuffers[i].fb,NULL);p->framebuffers[i].fb=VK_NULL_HANDLE;}}
 for(unsigned i=0;i<SAMPLER_CACHE_LIMIT;i++){if(p->samplers[i].sampler){vkDestroySampler(c->device,p->samplers[i].sampler,NULL);p->samplers[i].sampler=VK_NULL_HANDLE;}}
 for(unsigned i=0;i<PIPELINE_CACHE_LIMIT;i++){struct pipeline_entry*e=&p->entries[i];
  if(e->pipeline){vkDestroyPipeline(c->device,e->pipeline,NULL);e->pipeline=VK_NULL_HANDLE;}
  if(e->layout){vkDestroyPipelineLayout(c->device,e->layout,NULL);e->layout=VK_NULL_HANDLE;}
  if(e->descriptor_layout){vkDestroyDescriptorSetLayout(c->device,e->descriptor_layout,NULL);e->descriptor_layout=VK_NULL_HANDLE;}
  e->pass=VK_NULL_HANDLE;
  e->live=0;
 }
 for(unsigned j=0;j<3;j++)for(unsigned i=0;i<2;i++)if(p->shared_pass[j][i]){vkDestroyRenderPass(c->device,p->shared_pass[j][i],NULL);p->shared_pass[j][i]=VK_NULL_HANDLE;}
 for(unsigned i=0;i<NATIVE_PROGRAM_COUNT;i++)if(p->programs[i]){
  vkDestroyShaderModule(c->device,p->programs[i],NULL);p->programs[i]=VK_NULL_HANDLE;
 }
 if(p->vk_pipeline_cache){vkDestroyPipelineCache(c->device,p->vk_pipeline_cache,NULL);p->vk_pipeline_cache=VK_NULL_HANDLE;}
 free(p->batch_draw_slots);p->batch_draw_slots=NULL;
 free(p->batch_samples);p->batch_samples=NULL;
 if(p->registered){st=ssx3_vk_child_close(c);if(st)return st;p->registered=0;}
 struct ssx3_vk_runtime_pipeline_cache **link=&c->runtime_caches;while(*link&&*link!=p)link=&(*link)->next;
 if(!*link)return SSX3_VK_ARGUMENT;*link=p->next;
 if((c->profiling_enabled||c->profile_lighting)&&p->descriptor_allocations)
  fprintf(stderr,"NATIVE_BATCH_DESCRIPTORS allocated=%llu reused=%llu shared=%llu vertex_binds_saved=%llu index_binds_saved=%llu semantic_hits=%llu semantic_bytes_saved=%llu adjacent=%llu uniform_hits=%llu uniform_bytes_saved=%llu\n",
   (unsigned long long)p->descriptor_allocations,(unsigned long long)p->descriptor_reuses,(unsigned long long)p->descriptor_hits,
   (unsigned long long)p->vertex_binds_saved,(unsigned long long)p->index_binds_saved,
   (unsigned long long)p->semantic_hits,(unsigned long long)p->semantic_bytes_saved,(unsigned long long)p->adjacent_hits,
   (unsigned long long)p->uniform_hits,(unsigned long long)p->uniform_bytes_saved);
 if(c->profile_lighting&&p->patch_lighting_draws)
  fprintf(stderr,"NATIVE_PATCH_LIGHTING_TOTALS draws=%llu unique=%llu repeat=%llu repeat_diff_xform=%llu same_prev=%llu same_prev_diff_xform=%llu\n",
   (unsigned long long)p->patch_lighting_draws,(unsigned long long)p->patch_lighting_unique_total,
   (unsigned long long)p->patch_lighting_repeat,(unsigned long long)p->patch_lighting_repeat_diff_xform,
   (unsigned long long)p->patch_lighting_same_prev,(unsigned long long)p->patch_lighting_same_prev_diff_xform);
 free(p);*slot=NULL;return SSX3_VK_OK;
}

struct ssx3_vk_runtime_draw {
 struct ssx3_vk_runtime_draw **slot;struct ssx3_vk_context *context;uintptr_t cookie;
 struct ssx3_vk_runtime_pipeline_cache **cache_slot;
 struct ssx3_vk_runtime_draw_target target;
 struct ssx3_vk_buffer *vertex_buffer,*uniform_buffer,*semantic_buffer,*index_buffer;struct vertex_pool_slot *vertex_slot,*uniform_slot,*semantic_slot,*index_slot;
 VkDeviceSize vertex_offset,index_offset,uniform_offset,semantic_offset;
 uint32_t first_vertex,descriptor_bucket,sample_mask;
 uint64_t sample_ids[3];
 VkImageView sample_views[3];
 size_t vertex_bytes,index_bytes,uniform_bytes,semantic_bytes;
 unsigned vertex_from_arena,index_from_arena,uniform_from_arena,semantic_from_arena;
 unsigned from_batch_struct_pool,from_batch_descriptor_pool,borrowed_pass;
 unsigned char *readback_copy;size_t readback_bytes;
 VkShaderModule vs,fs;VkPipeline pipeline;VkPipelineLayout layout;
 VkRenderPass pass;VkFramebuffer framebuffer;VkSampler samplers[3];
 VkQueryPool visibility_pool;
 unsigned pooled_visibility,visibility_index;
 struct ssx3_vk_runtime_pipeline_cache *cache;struct pipeline_entry *entry;
 struct draw_sampler_slot *sampler_slots[3];struct draw_descriptor_slot *descriptor_slot;
 struct draw_framebuffer_slot *fb_slot;
 VkDescriptorSetLayout descriptor_layout;VkDescriptorPool descriptor_pool;VkDescriptorSet descriptor;
 uint64_t attempt,submission;unsigned registered,active,submitted,complete,capture_setup_failed;
 unsigned borrowed_vertex_program,borrowed_fragment_program,borrowed_framebuffer;
 struct ssx3_vk_runtime_draw_request request;
 struct ssx3_vk_buffer vertices,uniforms,semantic_uniforms,indices,readback;
};
static int vk_owner(struct ssx3_vk_context*c,struct ssx3_vk_runtime_draw*d){
 return c&&d&&d->slot&&*d->slot==d&&d->context==c&&d->cookie==c->owner_cookie;
}
static enum ssx3_vk_status native(struct ssx3_vk_context*c,VkResult r,const char*what){
 return ssx3_vk_native_error(c,r,what,NULL);
}
/* Preserve the failing native admission, including its actual reason. These
 * fields are returned by the existing image-call error path, not an audit. */
static enum ssx3_vk_status profile_refuse(struct ssx3_vk_context *c,const char *detail)
{
 if(c&&!c->error.status){c->error.status=SSX3_VK_PROFILE;c->error.result=VK_SUCCESS;c->error.has_result=0;
  snprintf(c->error.operation,sizeof c->error.operation,"native draw admission");
  snprintf(c->error.detail,sizeof c->error.detail,"%s",detail);}
 return SSX3_VK_PROFILE;
}
static enum ssx3_vk_status program_create(struct ssx3_vk_context *c,
 struct ssx3_vk_runtime_pipeline_cache *cache,const VkShaderModuleCreateInfo *info,
 VkShaderModule *out)
{
 if(!cache)return native(c,vkCreateShaderModule(c->device,info,NULL,out),"native draw program");
 for(unsigned i=0;i<NATIVE_PROGRAM_COUNT;i++) {
  const struct native_program_source *source=&native_program_sources[i];
  if(source->words!=info->pCode||source->bytes!=info->codeSize)continue;
  if(!cache->programs[i]) {
   VkShaderModule made=VK_NULL_HANDLE;
   enum ssx3_vk_status status=native(c,vkCreateShaderModule(c->device,info,NULL,&made),"native draw program");
   if(status)return status;
   cache->programs[i]=made;
  }
  *out=cache->programs[i];return SSX3_VK_OK;
 }
 return profile_refuse(c,"shader program is absent from the native cache registry");
}
static enum ssx3_vk_status prepare_scene_pipelines(struct ssx3_vk_context *,struct ssx3_vk_runtime_pipeline_cache *);
enum ssx3_vk_status ssx3_vk_runtime_programs_prepare(struct ssx3_vk_context *c,
 struct ssx3_vk_runtime_pipeline_cache **owner)
{
 if(!c||c->original_self!=c||!owner||!c->device)return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 if(c->device_lost)return SSX3_VK_DEVICE_LOST;
 if(c->command_state!=SSX3_VK_IDLE||c->submission_in_use)return SSX3_VK_BUSY;
 struct ssx3_vk_runtime_pipeline_cache *cache=NULL;
 enum ssx3_vk_status status=pipeline_cache_get(c,owner,&cache);
 if(status)return status;
 if(!cache)return SSX3_VK_NOMEM;
 for(unsigned i=0;i<NATIVE_PROGRAM_COUNT;i++) {
  VkShaderModuleCreateInfo info={.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
   .codeSize=native_program_sources[i].bytes,.pCode=native_program_sources[i].words};
  VkShaderModule module=VK_NULL_HANDLE;
  status=program_create(c,cache,&info,&module);
  if(status)return status; /* The cache retains every successful allocation. */
 }
 return prepare_scene_pipelines(c,cache);
}
#define NEW_VK(type,dest,expression,label) do {type made=VK_NULL_HANDLE;VkResult v=(expression);if(v==VK_SUCCESS)(dest)=made;enum ssx3_vk_status z=native(c,v,label);if(z)return z;}while(0)
static int draw_image_valid(struct ssx3_vk_context*c,struct ssx3_vk_image*i,VkFormat f,VkImageUsageFlags u,int recording_tail){
 return i&&i->original_self==i&&i->owner==c&&i->owner_cookie==c->owner_cookie&&
  i->registered&&i->image&&i->view&&i->memory&&i->levels&&
  (i->format==f||(u==VK_IMAGE_USAGE_SAMPLED_BIT&&c->enabled_features.textureCompressionBC&&ssx3_vk_block_bytes(i->format)))&&
  (i->usage&u)==u&&(recording_tail||i->layout_known)&&i->layout!=VK_IMAGE_LAYOUT_UNDEFINED;
}
static int image_valid(struct ssx3_vk_context*c,struct ssx3_vk_image*i,VkFormat f,VkImageUsageFlags u){
 return draw_image_valid(c,i,f,u,0);
}
static VkImageView color_view(const struct ssx3_vk_runtime_draw_target*t){
 return t->color_view?t->color_view:t->color->view;
}
static uint32_t level_extent(uint32_t extent,uint32_t level){
 uint32_t result=extent>>level;return result?result:1;
}
static int indices_valid(const uint16_t *indices,uint32_t count,uint32_t vertices){
 if(vertices>UINT16_MAX)return 1;
 uint32_t i=0;
#if defined(__SSE2__)
 if(count>=8){
  __m128i limit=_mm_set1_epi16((short)(vertices-1u)),excess=_mm_setzero_si128();
  for(;count-i>=8;i+=8){
   __m128i values=_mm_loadu_si128((const __m128i *)(indices+i));
   excess=_mm_or_si128(excess,_mm_subs_epu16(values,limit));
  }
  if(_mm_movemask_epi8(_mm_cmpeq_epi16(excess,_mm_setzero_si128()))!=0xffff)return 0;
 }
#endif
 for(;i<count;i++)if(indices[i]>=vertices)return 0;
 return 1;
}
static int fragment_variant_valid(const struct ssx3_vk_runtime_draw_request *q){
 if(q->fragment_variant<SSX3_VK_FRAG_VARIANT_REFERENCE||q->fragment_variant>SSX3_VK_FRAG_VARIANT_BEAM_DEPTH_ALPHA)return 0;
 if(q->shading_rate<SSX3_VK_SHADING_RATE_1X1||q->shading_rate>SSX3_VK_SHADING_RATE_2X2)return 0;
 if(q->shading_rate!=SSX3_VK_SHADING_RATE_1X1&&
    !(q->shading_rate==SSX3_VK_SHADING_RATE_2X2&&
      (q->fragment_variant==SSX3_VK_FRAG_VARIANT_BEAM_DEPTH_NO_ALPHA||
       q->fragment_variant==SSX3_VK_FRAG_VARIANT_BEAM_DEPTH_ALPHA)))return 0;
 if(q->beam_classified>1u)return 0;
 if(q->fragment_variant==SSX3_VK_FRAG_VARIANT_REFERENCE)return 1;
 if(q->vertex_layout!=SSX3_VK_VERTEX_PATCH||!patch_fragment(q->fragment_kind)||q->patch_disabled_textures)return 0;
 int surface_or_special=q->fragment_kind==SSX3_VK_FRAGMENT_PATCH_SURFACE||q->fragment_kind==SSX3_VK_FRAGMENT_PATCH_SPECIAL;
 int no_alpha=!q->alpha_discard&&!q->alpha_test;
 int no_depth=(!q->depth_enable||q->depth_func==VK_COMPARE_OP_ALWAYS)&&!q->depth_write&&!q->stencil_enable&&!q->measure_visibility&&!q->scenery_id;
 switch(q->fragment_variant){
 case SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA:return no_alpha;
 case SSX3_VK_FRAG_VARIANT_EXACT_NO_DEPTH:return surface_or_special&&no_depth;
 case SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA_NO_DEPTH:return surface_or_special&&no_alpha&&no_depth;
 case SSX3_VK_FRAG_VARIANT_BEAM_DEPTH_NO_ALPHA:
 case SSX3_VK_FRAG_VARIANT_BEAM_DEPTH_ALPHA:{
  int full_vp=q->viewport.x==0.0f&&q->viewport.y==0.0f&&
   q->viewport.width==(float)q->width&&q->viewport.height==(float)q->height&&
   q->viewport.minDepth==0.0f&&q->viewport.maxDepth==1.0f;
  int beam_state=q->fragment_kind==SSX3_VK_FRAGMENT_PATCH_SPECIAL&&
   q->beam_classified==1u&&q->cull_mode==VK_CULL_MODE_NONE&&
   q->blend_enable&&q->blend_equation==VK_BLEND_OP_ADD&&
   q->blend_src==VK_BLEND_FACTOR_SRC_ALPHA&&q->blend_dst==VK_BLEND_FACTOR_ONE&&
   (q->color_mask==7u||q->color_mask==15u)&&full_vp&&
   q->depth_enable&&!q->depth_write&&q->depth_func==VK_COMPARE_OP_LESS_OR_EQUAL&&
   !q->stencil_enable&&!q->measure_visibility&&!q->scenery_id&&
   !q->alpha_discard&&q->profile_view<2u;
  if(!beam_state)return 0;
  return q->fragment_variant==SSX3_VK_FRAG_VARIANT_BEAM_DEPTH_NO_ALPHA?!q->alpha_test:q->alpha_test!=0u;
 }
 default:return 0;
 }
}
static int fragment_variant_uses_alpha_spec(enum ssx3_vk_fragment_variant v){
 return v!=SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA&&
        v!=SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA_NO_DEPTH&&
        v!=SSX3_VK_FRAG_VARIANT_BEAM_DEPTH_NO_ALPHA;
}
static int request_valid(const struct ssx3_vk_runtime_draw_request*q,unsigned *mask){
 if(!q||q->texture_quality_eligible>1u)return 0;
 if(!(q->texture_anisotropy==0.0f||q->texture_anisotropy==2.0f||q->texture_anisotropy==4.0f||q->texture_anisotropy==8.0f||q->texture_anisotropy==16.0f)||
    !isfinite(q->texture_mip_bias)||q->texture_mip_bias< -2.0f||q->texture_mip_bias>2.0f||truncf(q->texture_mip_bias*4.0f)!=q->texture_mip_bias*4.0f)return 0;
 if((q->logical_width==0)!=(q->logical_height==0))return 0;
 if(q->logical_width&&(q->logical_width>q->width||q->logical_height>q->height))return 0;
 if(q->logical_width&&(uint64_t)q->width*q->logical_height!=(uint64_t)q->height*q->logical_width&&
    (q->logical_width!=640||q->logical_height!=480||ssx3_host_video_aspect_extent(q->width,q->height)==SSX3_HOST_VIDEO_ASPECT_COUNT))return 0;
 if(!isfinite(q->canvas_x_scale)||q->canvas_x_scale<0.0f||q->canvas_x_scale>1.0f)return 0;
 if(!isfinite(q->projection_x_scale)||q->projection_x_scale<0.0f||q->projection_x_scale>4.0f/3.0f||(q->projection_x_scale&&q->canvas_x_scale))return 0;
 if(q->canvas_x_scale&&(!q->logical_width||q->canvas_x_scale!=(float)((double)q->logical_width*q->height/((double)q->logical_height*q->width))))return 0;
 switch(q->topology){
 case VK_PRIMITIVE_TOPOLOGY_POINT_LIST:
  if(q->vertex_layout!=SSX3_VK_VERTEX_PARTICLE_TRACKS && q->vertex_layout!=SSX3_VK_VERTEX_WEATHER && q->vertex_layout!=SSX3_VK_VERTEX_PARTICLE_COLORS && q->vertex_layout!=SSX3_VK_VERTEX_WRAPPED_POINTS && q->vertex_layout!=SSX3_VK_VERTEX_ANIMATED_POINTS)return 0;break;
 case VK_PRIMITIVE_TOPOLOGY_LINE_LIST:case VK_PRIMITIVE_TOPOLOGY_LINE_STRIP:
 case VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST:case VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP:
 case VK_PRIMITIVE_TOPOLOGY_TRIANGLE_FAN:break;
 default:return 0;
 }
 if(!q->vertices||!q->vertex_count||q->vertex_count>65536||
    q->vertex_layout<SSX3_VK_VERTEX_PRETRANSFORMED||q->vertex_layout>SSX3_VK_VERTEX_ANIMATED_POINTS||
    
    !isfinite(q->viewport.x)||!isfinite(q->viewport.y)||
    !isfinite(q->viewport.width)||!isfinite(q->viewport.height)||
    !isfinite(q->viewport.minDepth)||!isfinite(q->viewport.maxDepth)||
    q->viewport.width<=0||q->viewport.height<=0||
    q->viewport.minDepth<0||q->viewport.minDepth>1||q->viewport.maxDepth<0||q->viewport.maxDepth>1||
    (q->cull_mode&~VK_CULL_MODE_FRONT_AND_BACK)||
    (q->front_face!=VK_FRONT_FACE_COUNTER_CLOCKWISE&&q->front_face!=VK_FRONT_FACE_CLOCKWISE)||
    !q->width||!q->height||
    q->scissor_x>INT32_MAX||q->scissor_y>INT32_MAX||q->scissor_x>q->width||q->scissor_y>q->height||
    q->scissor_width>q->width-q->scissor_x||q->scissor_height>q->height-q->scissor_y||
    (q->color_mask&~15u)||q->depth_enable>1||q->depth_write>1||q->blend_enable>1||
    q->depth_func<VK_COMPARE_OP_NEVER||q->depth_func>VK_COMPARE_OP_ALWAYS||q->blend_src<VK_BLEND_FACTOR_ZERO||q->blend_dst<VK_BLEND_FACTOR_ZERO||q->blend_equation<VK_BLEND_OP_ADD||q->blend_src>VK_BLEND_FACTOR_SRC_ALPHA_SATURATE||q->blend_dst>VK_BLEND_FACTOR_SRC_ALPHA_SATURATE||
    q->blend_equation>VK_BLEND_OP_MAX||q->fragment_kind<SSX3_VK_FRAGMENT_TEXTURE_MODULATE||q->fragment_kind>SSX3_VK_FRAGMENT_PARTICLE_COLORS||q->alpha_discard>1u||q->alpha_test>1u||q->alpha_reference>255u||q->stencil_enable>1u||q->measure_visibility>1u||
    q->stencil.failOp<VK_STENCIL_OP_KEEP||q->stencil.failOp>VK_STENCIL_OP_DECREMENT_AND_WRAP||
    q->stencil.passOp<VK_STENCIL_OP_KEEP||q->stencil.passOp>VK_STENCIL_OP_DECREMENT_AND_WRAP||
    q->stencil.depthFailOp<VK_STENCIL_OP_KEEP||q->stencil.depthFailOp>VK_STENCIL_OP_DECREMENT_AND_WRAP||
    q->stencil.compareOp<VK_COMPARE_OP_NEVER||q->stencil.compareOp>VK_COMPARE_OP_ALWAYS||
    q->stencil.compareMask>255u||q->stencil.writeMask>255u||q->stencil.reference>255u||
    (q->alpha_test&&(q->alpha_compare<VK_COMPARE_OP_NEVER||q->alpha_compare>VK_COMPARE_OP_ALWAYS))||q->defer_submit>1u)return 0;
 switch(q->vertex_layout){
 case SSX3_VK_VERTEX_WRAPPED_POINTS:
  if(!q->wrapped_point_uniforms || q->topology!=VK_PRIMITIVE_TOPOLOGY_POINT_LIST || q->fragment_kind!=SSX3_VK_FRAGMENT_PARTICLE_COLORS)return 0;break;
 case SSX3_VK_VERTEX_ANIMATED_POINTS:
  if(!q->animated_point_uniforms || q->topology!=VK_PRIMITIVE_TOPOLOGY_POINT_LIST || q->fragment_kind!=SSX3_VK_FRAGMENT_PARTICLE_COLORS)return 0;break;
 case SSX3_VK_VERTEX_PARTICLE_COLORS:{
  if(!q->particle_color_uniforms || q->topology!=VK_PRIMITIVE_TOPOLOGY_POINT_LIST || q->fragment_kind!=SSX3_VK_FRAGMENT_PARTICLE_COLORS)return 0;
  float step=q->particle_color_uniforms->effect.effect.motion_curve[3];
  if(!isfinite(step)||step<0)return 0;
  const struct ssx3_vk_animated_point_vertex *v=q->vertices;
  for(uint32_t i=0;i<q->vertex_count;i++){double product=(double)v[i].sequence*(double)step;
   if(product<0||!(product<42.0-0x1p-19))return 0;}
  break;
 }
 case SSX3_VK_VERTEX_WEATHER:{
  if(!q->weather_uniforms || q->topology!=VK_PRIMITIVE_TOPOLOGY_POINT_LIST || q->fragment_kind!=SSX3_VK_FRAGMENT_WEATHER)return 0;
  /* With the fixed source constants and seeds in [1,2), column is 0..6
   * and grid_y is [0,7); floor(first) is 0..54, so +8 and +9 stay below 64. */
  const float *sampling=q->weather_uniforms->patch_sampling;
  if(sampling[0]!=1.5f || sampling[1]!=6.9f || sampling[2]!=8.0f || sampling[3]!=9.0f)return 0;
  const struct ssx3_vk_weather_point_vertex *v=q->vertices;
  for(uint32_t i=0;i<q->vertex_count;i++)for(unsigned j=0;j<4;j++)
   if(!(v[i].cell_seed[j]>=1.0f && v[i].cell_seed[j]<2.0f && v[i].opacity_seed[j]>=1.0f && v[i].opacity_seed[j]<2.0f))return 0;
  break;
 }
 case SSX3_VK_VERTEX_PARTICLE_TRACKS:{
  if(!q->particle_track_uniforms||q->topology!=VK_PRIMITIVE_TOPOLOGY_POINT_LIST||
     q->fragment_kind!=SSX3_VK_FRAGMENT_PARTICLE_TRACKS)return 0;
  float step=q->particle_track_uniforms->effect.effect.motion_curve[3];
  if(!isfinite(step)||step<0)return 0;
  const struct ssx3_vk_animated_point_vertex *vertices=q->vertices;
  /* Admit the indexed65-row operation once, before GPU ownership transfer.
   * F64 exactly holds this signed16-by-F32 product. Exclude the midpoint
   * that could round to64 in the shader, including its tie-to-even case. */
  for(uint32_t i=0;i<q->vertex_count;i++){
   double product=(double)vertices[i].sequence*(double)step;
   if(product<0||!(product<64.0-0x1p-19))return 0;
  }
  break;
 }
 case SSX3_VK_VERTEX_GLYPH:
  if(!q->glyph_uniforms||(q->fragment_kind!=SSX3_VK_FRAGMENT_TEXTURE_MODULATE&&q->fragment_kind!=SSX3_VK_FRAGMENT_LINE_FOG))return 0;break;
 case SSX3_VK_VERTEX_BILLBOARD:
  if(!q->glyph_uniforms||q->fragment_kind!=SSX3_VK_FRAGMENT_TEXTURE_MODULATE)return 0;break;
 case SSX3_VK_VERTEX_SPHERE:
  if(!q->sphere_uniforms||q->fragment_kind!=SSX3_VK_FRAGMENT_SPHERE_FOG)return 0;break;
 case SSX3_VK_VERTEX_BLIT:
  if(q->fragment_kind!=SSX3_VK_FRAGMENT_TEXTURE_OPAQUE)return 0;break;
 case SSX3_VK_VERTEX_PATCH:
  if(!q->patch_uniforms||!q->shader_viewport||!patch_fragment(q->fragment_kind)||
     q->patch_variant<SSX3_VK_PATCH_LIT||q->patch_variant>SSX3_VK_PATCH_SHADOW||
     q->patch_disabled_textures>=(1u<<patch_texture_arity(q->fragment_kind)))return 0;
  break;
 case SSX3_VK_VERTEX_MESH_SECONDARY:
  if(!q->mesh_secondary_uniforms||q->fragment_kind!=SSX3_VK_FRAGMENT_MESH_SECONDARY)return 0;break;
 case SSX3_VK_VERTEX_MESH:
  if(!q->mesh_uniforms||(q->fragment_kind!=SSX3_VK_FRAGMENT_MESH_BASIC&&q->fragment_kind!=SSX3_VK_FRAGMENT_MESH_REFLECTED))return 0;
  break;
 case SSX3_VK_VERTEX_OCCLUSION:
  if(q->fragment_kind!=SSX3_VK_FRAGMENT_OCCLUSION)return 0;break;
 case SSX3_VK_VERTEX_SCREEN_QUAD:
  if(q->fragment_kind!=SSX3_VK_FRAGMENT_SCREEN_QUAD)return 0;break;
 case SSX3_VK_VERTEX_MESH_STRIP:
  if(!q->mesh_strip_uniforms||!q->shader_viewport||q->fragment_kind!=SSX3_VK_FRAGMENT_MESH_STRIP)return 0;break;
 case SSX3_VK_VERTEX_INDEXED_STRIP:
  if(!q->indexed_strip_uniforms||!q->shader_viewport||
     (q->fragment_kind!=SSX3_VK_FRAGMENT_INDEXED_STRIP&&
      !(q->fragment_kind==SSX3_VK_FRAGMENT_LINE_FOG&&q->blend_enable&&q->blend_src==VK_BLEND_FACTOR_ZERO&&q->blend_dst==VK_BLEND_FACTOR_ONE&&q->blend_equation==VK_BLEND_OP_ADD)))return 0;break;
 case SSX3_VK_VERTEX_GRID_STANDARD:case SSX3_VK_VERTEX_GRID_REFLECTED:case SSX3_VK_VERTEX_GRID_PROJECTED:
  if(!q->grid_uniforms||q->fragment_kind!=(enum ssx3_vk_fragment_kind)(SSX3_VK_FRAGMENT_GRID_STANDARD+q->vertex_layout-SSX3_VK_VERTEX_GRID_STANDARD))return 0;break;
 default:if(q->fragment_kind!=SSX3_VK_FRAGMENT_TEXTURE_MODULATE&&q->fragment_kind!=SSX3_VK_FRAGMENT_COLOR_MATERIAL)return 0;break;
 }
 if(q->vertex_layout!=SSX3_VK_VERTEX_PATCH&&q->patch_disabled_textures)return 0;
 if(!fragment_variant_valid(q))return 0;
 if(color_material(q)){
  for(unsigned i=0;i<SSX3_MAT_OPERAND_COUNT;i++){
   const struct ssx3_material_operand *o=&q->operands[i];
   if(o->source<SSX3_MAT_ZERO||o->source>SSX3_MAT_STAGE||o->alpha>1||o->mapping<SSX3_MATERIAL_MAP_UNSIGNED||o->mapping>SSX3_MATERIAL_MAP_NEGATE||
      (i<4&&(o->source==SSX3_MAT_FOG||o->source==SSX3_MAT_STAGE))||
      (i>=4&&o->mapping>SSX3_MATERIAL_MAP_INVERT)||((i==2||i==3||i==8)&&!o->alpha))return 0;
  }
 }
 *mask=ssx3_vk_runtime_sample_mask(q);
 for(unsigned i=0;i<3;i++)if((*mask&(1u<<i))&&!sampler_valid(sample_state(q,i)))return 0;
 if((q->indices!=NULL)!=(q->index_count!=0))return 0;
 if(q->index_count&&!indices_valid(q->indices,q->index_count,q->vertex_count))return 0;
 if(q->vertex_layout==SSX3_VK_VERTEX_MESH||q->vertex_layout==SSX3_VK_VERTEX_MESH_SECONDARY){
  const struct ssx3_vk_mesh_vertex *vertices=q->vertices;
  uint32_t count=q->indices?q->index_count:q->vertex_count;
  for(uint32_t i=0;i<count;i++){
   uint32_t row;memcpy(&row,&vertices[q->indices?q->indices[i]:i].palette_row,sizeof row);
   /* ARL's referenced four rows must fit. Integer classification avoids
    * raising a CPU FP exception for an invalid GPU input at admission. */
   if((row&0x80000000u)?(row&0x7f800000u)!=0:row>=0x42fa0000u)return 0;
  }
 }

 if(q->vertex_layout==SSX3_VK_VERTEX_PRETRANSFORMED){
  const float *vertices=q->vertices;size_t stride=color_material(q)?16u:12u;
  for(size_t i=0;i<(size_t)q->vertex_count*stride;i++)
   if((color_material(q)||i%12u!=10u)&&!isfinite(vertices[i]))return 0;
 }
 if(color_material(q))for(unsigned i=0;i<4;i++)if(!isfinite(q->fog_color[i]))return 0;
 if((q->fragment_kind>=SSX3_VK_FRAGMENT_GRID_STANDARD&&q->fragment_kind<=SSX3_VK_FRAGMENT_MESH_REFLECTED)||
    q->fragment_kind==SSX3_VK_FRAGMENT_MESH_STRIP||q->vertex_layout==SSX3_VK_VERTEX_INDEXED_STRIP||patch_fragment(q->fragment_kind)){
  if(q->fog_enabled>1||q->fog_curve<SSX3_VK_FOG_LINEAR||q->fog_curve>SSX3_VK_FOG_EXPONENTIAL_SQUARED)return 0;
  for(unsigned i=0;i<3;i++)if(!isfinite(q->fog_color[i])||q->fog_color[i]<0||q->fog_color[i]>1)return 0;
 }
 return 1;
}

int ssx3_vk_runtime_draw_request_supported(const struct ssx3_vk_runtime_draw_request*q){unsigned mask;return request_valid(q,&mask);}

static int same_batch_descriptor(const struct ssx3_vk_runtime_draw *a,const struct ssx3_vk_runtime_draw *b){
 if(!a||!a->from_batch_descriptor_pool||!a->descriptor||!b->entry||a->entry!=b->entry||
    !a->uniform_from_arena||!b->uniform_from_arena||a->uniform_buffer!=b->uniform_buffer||
    a->semantic_buffer!=b->semantic_buffer||semantic_uniform_size(&a->request)!=semantic_uniform_size(&b->request))return 0;
 if(a->sample_mask!=b->sample_mask)return 0;
 for(unsigned i=0;i<3;i++)if(b->sample_mask&(1u<<i)){
  if(a->samplers[i]!=b->samplers[i]||a->sample_ids[i]!=b->sample_ids[i]||a->sample_views[i]!=b->sample_views[i])return 0;
 }
 return 1;
}
static int reuse_bindings(struct ssx3_vk_context *c,struct ssx3_vk_runtime_draw *d)
{
 struct ssx3_vk_runtime_draw *last=d->cache->last_descriptor;
 if(!last||!d->entry||last->entry!=d->entry||last->sample_mask!=d->sample_mask||
    d->uniform_buffer!=last->uniform_buffer||d->semantic_buffer!=last->semantic_buffer||
    semantic_uniform_size(&last->request)!=semantic_uniform_size(&d->request)||
    memcmp(&last->request.address_u,&d->request.address_u,
     offsetof(struct ssx3_vk_runtime_draw_request,fragment_kind)-offsetof(struct ssx3_vk_runtime_draw_request,address_u)))return 0;
 for(unsigned i=0;i<3;i++)if(d->sample_mask&(1u<<i)){
  const struct ssx3_vk_image *image=sample_image(&d->target,i);
  struct draw_sampler_slot *slot=last->sampler_slots[i];
  if(!slot||slot->refs>UINT32_MAX-3||last->sample_ids[i]!=image->image_id||last->sample_views[i]!=image->view)return 0;
 }
 for(unsigned i=0;i<3;i++)if(d->sample_mask&(1u<<i)){
  struct draw_sampler_slot *slot=last->sampler_slots[i];
  ++slot->refs;slot->last_used=++d->cache->lru_clock;
  d->sampler_slots[i]=slot;d->samplers[i]=slot->sampler;
  d->sample_ids[i]=last->sample_ids[i];d->sample_views[i]=last->sample_views[i];
 }
 d->descriptor=last->descriptor;d->descriptor_bucket=last->descriptor_bucket;
 if(c->profiling_enabled||c->profile_lighting){++d->cache->adjacent_hits;++d->cache->descriptor_hits;}
 return 1;
}
static uint64_t pipeline_time(void){
 struct timespec now;
 return ssx3_host_monotonic(&now)?0:(uint64_t)now.tv_sec*UINT64_C(1000000000)+(uint64_t)now.tv_nsec;
}
static enum ssx3_vk_status draw_descriptor_layout(struct ssx3_vk_context *c,
 const struct ssx3_vk_runtime_draw *d,VkDescriptorSetLayout *out){
 const struct ssx3_vk_runtime_draw_request *q=&d->request;
 VkDescriptorSetLayoutBinding binds[5];unsigned bind_count=0;
 binds[bind_count++]=(VkDescriptorSetLayoutBinding){.binding=0,.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT};
 for(unsigned i=0;i<3;i++)if(d->sample_mask&(1u<<i))binds[bind_count++]=(VkDescriptorSetLayoutBinding){.binding=1+i,.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_FRAGMENT_BIT};
 if(semantic_uniform_size(q))binds[bind_count++]=(VkDescriptorSetLayoutBinding){.binding=4,.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_VERTEX_BIT};
 VkDescriptorSetLayoutCreateInfo li={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=bind_count,.pBindings=binds};
 NEW_VK(VkDescriptorSetLayout,*out,vkCreateDescriptorSetLayout(c->device,&li,NULL,&made),"runtime draw descriptor layout");
 return SSX3_VK_OK;
}
static enum ssx3_vk_status create_objects(struct ssx3_vk_context*c,struct ssx3_vk_runtime_draw*d,
 unsigned use_batch_pool,unsigned has_depth,VkSampleCountFlagBits samples,unsigned prepare_only){
 const struct ssx3_vk_runtime_draw_request*q=&d->request;
 unsigned sample_index=samples==VK_SAMPLE_COUNT_4_BIT?2u:samples==VK_SAMPLE_COUNT_2_BIT?1u:0u;
 struct pipeline_key key=pipeline_key_from(q,has_depth,samples,c->dynamic_draw.CullMode!=NULL);
 struct pipeline_entry *hit=d->cache?d->cache->last_pipeline:NULL;
 uint64_t key_hash;
 unsigned set_base=0;
 if(hit&&hit->live&&pipeline_key_equal(&hit->key,&key))key_hash=hit->hash;
 else{
  hit=NULL;
  key_hash=pipeline_key_hash(&key);
  set_base=(unsigned)(key_hash&(PIPELINE_CACHE_SETS-1u))*PIPELINE_CACHE_WAYS;
  if(d->cache)for(unsigned i=set_base;i<set_base+PIPELINE_CACHE_WAYS;i++){
   struct pipeline_entry *e=&d->cache->entries[i];
   if(e->live&&e->hash==key_hash&&pipeline_key_equal(&e->key,&key)){hit=e;break;}
  }
 }
 if(hit){
  if(hit->refs==UINT32_MAX)return SSX3_VK_LIMIT;
  ++hit->refs;hit->last_used=++d->cache->lru_clock;d->cache->last_pipeline=hit;
  d->entry=hit;d->pass=hit->pass;d->borrowed_pass=1;d->descriptor_layout=hit->descriptor_layout;
  d->layout=hit->layout;d->pipeline=hit->pipeline;
 }
 if(!d->entry){
  if(d->cache&&d->cache->shared_pass[sample_index][has_depth]){
   d->pass=d->cache->shared_pass[sample_index][has_depth];d->borrowed_pass=1;
  }else{
   if(samples==VK_SAMPLE_COUNT_1_BIT){
   VkAttachmentDescription att[2]={
    {.format=VK_FORMAT_R8G8B8A8_UNORM,.samples=VK_SAMPLE_COUNT_1_BIT,.loadOp=VK_ATTACHMENT_LOAD_OP_LOAD,.storeOp=VK_ATTACHMENT_STORE_OP_STORE,.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE,.initialLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,.finalLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},
    {.format=VK_FORMAT_D32_SFLOAT_S8_UINT,.samples=VK_SAMPLE_COUNT_1_BIT,.loadOp=VK_ATTACHMENT_LOAD_OP_LOAD,.storeOp=VK_ATTACHMENT_STORE_OP_STORE,.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_LOAD,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_STORE,.initialLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,.finalLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL}};
   VkAttachmentReference color={0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},depth={1,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
   VkSubpassDescription sub={.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS,.colorAttachmentCount=1,.pColorAttachments=&color,.pDepthStencilAttachment=has_depth?&depth:NULL};
   VkPipelineStageFlags stage=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
   VkAccessFlags access=VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
   VkSubpassDependency dep={.srcSubpass=VK_SUBPASS_EXTERNAL,.dstSubpass=0,.srcStageMask=stage,.dstStageMask=stage,.srcAccessMask=access,.dstAccessMask=access};
   VkRenderPassCreateInfo rp={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,.attachmentCount=has_depth?2u:1u,.pAttachments=att,.subpassCount=1,.pSubpasses=&sub,.dependencyCount=1,.pDependencies=&dep};
   NEW_VK(VkRenderPass,d->pass,vkCreateRenderPass(c->device,&rp,NULL,&made),"runtime draw renderpass");
   }else{
    VkAttachmentDescription2 att[4]={
     {.sType=VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2,.format=VK_FORMAT_R8G8B8A8_UNORM,.samples=samples,.loadOp=VK_ATTACHMENT_LOAD_OP_LOAD,.storeOp=VK_ATTACHMENT_STORE_OP_STORE,.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE,.initialLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,.finalLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},
     {.sType=VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2,.format=VK_FORMAT_D32_SFLOAT_S8_UINT,.samples=samples,.loadOp=VK_ATTACHMENT_LOAD_OP_LOAD,.storeOp=VK_ATTACHMENT_STORE_OP_STORE,.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_LOAD,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_STORE,.initialLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,.finalLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL},
     {.sType=VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2,.format=VK_FORMAT_R8G8B8A8_UNORM,.samples=VK_SAMPLE_COUNT_1_BIT,.loadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.storeOp=VK_ATTACHMENT_STORE_OP_STORE,.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE,.initialLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,.finalLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},
     {.sType=VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2,.format=VK_FORMAT_D32_SFLOAT_S8_UINT,.samples=VK_SAMPLE_COUNT_1_BIT,.loadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.storeOp=VK_ATTACHMENT_STORE_OP_STORE,.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_STORE,.initialLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,.finalLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL}};
    VkAttachmentReference2 color={.sType=VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2,.attachment=0,.layout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT};
    VkAttachmentReference2 depth={.sType=VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2,.attachment=1,.layout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,.aspectMask=VK_IMAGE_ASPECT_DEPTH_BIT|VK_IMAGE_ASPECT_STENCIL_BIT};
    VkAttachmentReference2 cr={.sType=VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2,.attachment=has_depth?2u:1u,.layout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT};
    VkAttachmentReference2 dr={.sType=VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2,.attachment=3,.layout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,.aspectMask=VK_IMAGE_ASPECT_DEPTH_BIT|VK_IMAGE_ASPECT_STENCIL_BIT};
    if(!has_depth)att[1]=att[2];
    VkSubpassDescriptionDepthStencilResolve ds={.sType=VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_DEPTH_STENCIL_RESOLVE,.depthResolveMode=VK_RESOLVE_MODE_SAMPLE_ZERO_BIT,.stencilResolveMode=VK_RESOLVE_MODE_SAMPLE_ZERO_BIT,.pDepthStencilResolveAttachment=&dr};
    VkSubpassDescription2 sub={.sType=VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_2,.pNext=has_depth?&ds:NULL,.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS,.colorAttachmentCount=1,.pColorAttachments=&color,.pResolveAttachments=&cr,.pDepthStencilAttachment=has_depth?&depth:NULL};
    VkPipelineStageFlags stage=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    VkAccessFlags access=VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    VkSubpassDependency2 dep={.sType=VK_STRUCTURE_TYPE_SUBPASS_DEPENDENCY_2,.srcSubpass=VK_SUBPASS_EXTERNAL,.dstSubpass=0,.srcStageMask=stage,.dstStageMask=stage,.srcAccessMask=access,.dstAccessMask=access};
    VkRenderPassCreateInfo2 rp={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO_2,.attachmentCount=has_depth?4u:2u,.pAttachments=att,.subpassCount=1,.pSubpasses=&sub,.dependencyCount=1,.pDependencies=&dep};
    NEW_VK(VkRenderPass,d->pass,c->create_render_pass2(c->device,&rp,NULL,&made),"runtime multisample renderpass");
   }
   if(d->cache){d->cache->shared_pass[sample_index][has_depth]=d->pass;d->borrowed_pass=1;}
  }
 }
 if(!prepare_only&&!d->framebuffer){
  VkImageView cview=color_view(&d->target);
  VkImageView dview=has_depth?d->target.depth->view:VK_NULL_HANDLE;
  uint64_t cid=d->target.color?d->target.color->image_id:0;
  uint64_t did=has_depth&&d->target.depth?d->target.depth->image_id:0;
  int fb_cacheable=d->cache&&cid&&(d->target.color_view==VK_NULL_HANDLE||d->target.color_view==d->target.color->view)&&(!has_depth||did!=0);
  if(fb_cacheable){
   for(unsigned i=0;i<FRAMEBUFFER_CACHE_LIMIT;i++){
    struct draw_framebuffer_slot *e=&d->cache->framebuffers[i];
    if(e->fb&&e->color_id==cid&&e->depth_id==did&&e->color_view==cview&&e->depth_view==dview&&
       e->pass==d->pass&&e->width==q->width&&e->height==q->height&&e->has_depth==has_depth){
     if(e->refs==UINT32_MAX)return SSX3_VK_LIMIT;
     ++e->refs;e->last_used=++d->cache->lru_clock;d->fb_slot=e;d->framebuffer=e->fb;d->borrowed_framebuffer=1;break;
    }
   }
  }
  if(!d->framebuffer){
   VkImageView views[4]={cview,dview,VK_NULL_HANDLE,VK_NULL_HANDLE};
   if(samples!=VK_SAMPLE_COUNT_1_BIT){if(has_depth){views[2]=d->target.color->resolve->view;views[3]=d->target.depth->resolve->view;}else views[1]=d->target.color->resolve->view;}
   VkFramebufferCreateInfo fb={.sType=VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,.renderPass=d->pass,.attachmentCount=samples==VK_SAMPLE_COUNT_1_BIT?(has_depth?2u:1u):(has_depth?4u:2u),.pAttachments=views,.width=q->width,.height=q->height,.layers=1};
   NEW_VK(VkFramebuffer,d->framebuffer,vkCreateFramebuffer(c->device,&fb,NULL,&made),"runtime draw framebuffer");
   if(fb_cacheable){
    struct draw_framebuffer_slot *target=NULL;
    for(unsigned i=0;i<FRAMEBUFFER_CACHE_LIMIT;i++){
     struct draw_framebuffer_slot *e=&d->cache->framebuffers[i];
     if(!e->fb){target=e;break;}
     if(!e->refs&&(!target||e->last_used<target->last_used))target=e;
    }
    if(target){
     if(target->fb){vkDestroyFramebuffer(c->device,target->fb,NULL);target->fb=VK_NULL_HANDLE;}
     target->fb=d->framebuffer;target->color_id=cid;target->depth_id=did;target->color_view=cview;target->depth_view=dview;target->color_resolve_view=d->target.color->resolve?d->target.color->resolve->view:VK_NULL_HANDLE;target->depth_resolve_view=has_depth&&d->target.depth->resolve?d->target.depth->resolve->view:VK_NULL_HANDLE;
     target->pass=d->pass;target->width=q->width;target->height=q->height;target->has_depth=has_depth;
     target->last_used=++d->cache->lru_clock;target->refs=1;d->fb_slot=target;d->borrowed_framebuffer=1;
    }
   }
  }
 }
 VkPushConstantRange push={.stageFlags=VK_SHADER_STAGE_FRAGMENT_BIT,.offset=0,.size=128};
 unsigned native_vertex=q->vertex_layout!=SSX3_VK_VERTEX_PRETRANSFORMED;

 if(!d->entry){
  enum ssx3_vk_status st=draw_descriptor_layout(c,d,&d->descriptor_layout);
  if(st)return st;
 }
 if(!prepare_only){
 if(use_batch_pool&&d->cache&&d->cache->batch_descriptor_pool&&d->cache->batch_allocated<BATCH_DESCRIPTOR_CAPACITY){
  d->descriptor_pool=d->cache->batch_descriptor_pool;
  d->from_batch_descriptor_pool=1;
  if(d->uniform_from_arena&&reuse_bindings(c,d))return SSX3_VK_OK;
 }else{
  VkDescriptorPoolSize ps[2]={{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,3},{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,2}};
  VkDescriptorPoolCreateInfo pi={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=1,.poolSizeCount=2,.pPoolSizes=ps};
  if(d->cache)for(unsigned i=0;i<DRAW_OBJECT_POOL_LIMIT;i++){struct draw_descriptor_slot *e=&d->cache->descriptors[i];if(!e->leased){e->leased=1;d->descriptor_slot=e;d->descriptor_pool=e->pool;break;}}
  if(!d->descriptor_pool){NEW_VK(VkDescriptorPool,d->descriptor_pool,vkCreateDescriptorPool(c->device,&pi,NULL,&made),"runtime draw descriptor pool");if(d->descriptor_slot)d->descriptor_slot->pool=d->descriptor_pool;}
 }
 for(unsigned binding=0;binding<3;binding++)if(d->sample_mask&(1u<<binding)){
 struct ssx3_vk_draw_sampler state=effective_sample_state(q,binding,&c->properties.limits);
 float anisotropy=q->texture_anisotropy?q->texture_anisotropy:1.0f;
 uint64_t sh=sampler_key_hash(state,anisotropy);
 unsigned sbase=(unsigned)(sh&(SAMPLER_CACHE_SETS-1u))*SAMPLER_CACHE_WAYS;
 if(d->cache)for(unsigned i=sbase;i<sbase+SAMPLER_CACHE_WAYS;i++){struct draw_sampler_slot *e=&d->cache->samplers[i];
  if(e->sampler&&e->hash==sh&&e->min_filter==state.min_filter&&e->mag_filter==state.mag_filter&&e->mip_filter==state.mip_filter&&e->address_u==state.address_u&&e->address_v==state.address_v&&e->min_lod==state.min_lod&&e->max_lod==state.max_lod&&e->lod_bias==state.lod_bias&&e->max_anisotropy==anisotropy){
   if(e->refs==UINT32_MAX)return SSX3_VK_LIMIT;++e->refs;e->last_used=++d->cache->lru_clock;d->sampler_slots[binding]=e;d->samplers[binding]=e->sampler;break;
  }}
 if(!d->samplers[binding]){
  VkSamplerCreateInfo si={.sType=VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,.magFilter=state.mag_filter,.minFilter=state.min_filter,
  .mipmapMode=state.mip_filter,.addressModeU=state.address_u,.addressModeV=state.address_v,.addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
  .anisotropyEnable=q->texture_anisotropy>0.0f,.maxAnisotropy=anisotropy,.minLod=state.min_lod,.maxLod=state.max_lod,.mipLodBias=state.lod_bias};
  NEW_VK(VkSampler,d->samplers[binding],vkCreateSampler(c->device,&si,NULL,&made),"runtime draw sampler");
  if(d->cache){
   struct draw_sampler_slot *target=NULL;
   for(unsigned i=sbase;i<sbase+SAMPLER_CACHE_WAYS;i++){struct draw_sampler_slot *e=&d->cache->samplers[i];
    if(!e->sampler){target=e;break;}
    if(!e->refs&&(!target||e->last_used<target->last_used))target=e;
   }
   if(target){
    if(target->sampler){vkDestroySampler(c->device,target->sampler,NULL);target->sampler=VK_NULL_HANDLE;}
    target->sampler=d->samplers[binding];target->hash=sh;target->min_filter=state.min_filter;target->mag_filter=state.mag_filter;target->mip_filter=state.mip_filter;target->address_u=state.address_u;target->address_v=state.address_v;target->min_lod=state.min_lod;target->max_lod=state.max_lod;target->lod_bias=state.lod_bias;target->max_anisotropy=anisotropy;target->last_used=++d->cache->lru_clock;target->refs=1;d->sampler_slots[binding]=target;
   }
  }
 }
 }

 if(d->from_batch_descriptor_pool&&!d->cache)return SSX3_VK_ARGUMENT;
 uint64_t hash=key_hash;
 for(unsigned i=0;i<3;i++)if(d->sample_mask&(1u<<i)){
  const struct ssx3_vk_image *image=sample_image(&d->target,i);
  d->sample_ids[i]=image->image_id;d->sample_views[i]=image->view;
  hash=(hash^image->image_id^(uint64_t)(uintptr_t)d->samplers[i])*UINT64_C(0x9e3779b97f4a7c15);
 }
 if(d->from_batch_descriptor_pool&&d->uniform_from_arena){
  d->descriptor_bucket=(unsigned)(hash^(hash>>32))&(BATCH_DESCRIPTOR_LOOKUP-1u);
  struct ssx3_vk_runtime_draw *match=d->cache->batch_descriptors[d->descriptor_bucket];
  if(same_batch_descriptor(match,d)){
   d->descriptor=match->descriptor;
   if((c->profiling_enabled||c->profile_lighting)&&d->cache->descriptor_hits<UINT64_MAX)++d->cache->descriptor_hits;
   return SSX3_VK_OK;
  }
 }
 VkDescriptorSetAllocateInfo da={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=d->descriptor_pool,.descriptorSetCount=1,.pSetLayouts=&d->descriptor_layout};
 if(d->from_batch_descriptor_pool){
  struct ssx3_vk_runtime_pipeline_cache *p=d->cache;
  unsigned shape=d->sample_mask|(semantic_uniform_size(q)?8u:0u);
  struct batch_descriptor_list *list=&p->batch_layouts[shape];
  if(list->available){
   d->descriptor=list->available->set;list->available=list->available->next;
   if(p->descriptor_reuses<UINT64_MAX)++p->descriptor_reuses;
  }else{
   if(!list->layout){enum ssx3_vk_status st=draw_descriptor_layout(c,d,&list->layout);if(st)return st;}
   da.pSetLayouts=&list->layout;
   NEW_VK(VkDescriptorSet,d->descriptor,vkAllocateDescriptorSets(c->device,&da,&made),"batch draw descriptor");
   struct batch_descriptor *slot=&p->batch_sets[p->batch_allocated++];
   slot->set=d->descriptor;slot->next=list->head;list->head=slot;
   if(p->descriptor_allocations<UINT64_MAX)++p->descriptor_allocations;
  }
 }else NEW_VK(VkDescriptorSet,d->descriptor,vkAllocateDescriptorSets(c->device,&da,&made),"runtime draw descriptor");
 VkDescriptorImageInfo images[3];
 for(unsigned i=0;i<3;i++)if(d->sample_mask&(1u<<i))images[i]=(VkDescriptorImageInfo){d->samplers[i],d->sample_views[i],VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
 VkDescriptorBufferInfo uniform={.buffer=d->uniform_buffer->buffer,.offset=0,.range=sizeof(struct native_uniform_block)};
 VkDescriptorBufferInfo semantic={.buffer=d->semantic_buffer?d->semantic_buffer->buffer:VK_NULL_HANDLE,.offset=0,.range=semantic_uniform_size(q)};
 VkWriteDescriptorSet writes[5];unsigned write_count=0;
 writes[write_count++]=(VkWriteDescriptorSet){.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=d->descriptor,.dstBinding=0,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,.pBufferInfo=&uniform};
 for(unsigned i=0;i<3;i++)if(d->sample_mask&(1u<<i))writes[write_count++]=(VkWriteDescriptorSet){.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=d->descriptor,.dstBinding=1+i,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.pImageInfo=&images[i]};
 if(semantic_uniform_size(q))writes[write_count++]=(VkWriteDescriptorSet){.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=d->descriptor,.dstBinding=4,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,.pBufferInfo=&semantic};
 vkUpdateDescriptorSets(c->device,write_count,writes,0,NULL);
 }
 if(d->entry)return SSX3_VK_OK;
 VkPipelineLayoutCreateInfo pl={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
  .setLayoutCount=1,.pSetLayouts=&d->descriptor_layout,
  .pushConstantRangeCount=color_material(q)?1u:0u,.pPushConstantRanges=color_material(q)?&push:NULL};
 NEW_VK(VkPipelineLayout,d->layout,vkCreatePipelineLayout(c->device,&pl,NULL,&made),"runtime draw pipeline layout");
 VkShaderModuleCreateInfo sm={.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
  .codeSize=color_material(q)?ssx3_vk_runtime_color_vert_spv_bytes:ssx3_vk_authored_draw_vert_spv_bytes,
  .pCode=color_material(q)?ssx3_vk_runtime_color_vert_spv:ssx3_vk_authored_draw_vert_spv};
 if(native_vertex){
  if(q->vertex_layout==SSX3_VK_VERTEX_PARTICLE_TRACKS){sm.codeSize=ssx3_vk_native_particle_tracks_vert_spv_bytes;sm.pCode=ssx3_vk_native_particle_tracks_vert_spv;}
  else if(q->vertex_layout==SSX3_VK_VERTEX_WRAPPED_POINTS){sm.codeSize=ssx3_vk_native_wrapped_points_vert_spv_bytes;sm.pCode=ssx3_vk_native_wrapped_points_vert_spv;}
  else if(q->vertex_layout==SSX3_VK_VERTEX_ANIMATED_POINTS){sm.codeSize=ssx3_vk_native_animated_points_vert_spv_bytes;sm.pCode=ssx3_vk_native_animated_points_vert_spv;}
  else if(q->vertex_layout==SSX3_VK_VERTEX_PARTICLE_COLORS){sm.codeSize=ssx3_vk_native_particle_color_tracks_vert_spv_bytes;sm.pCode=ssx3_vk_native_particle_color_tracks_vert_spv;}
  else if(q->vertex_layout==SSX3_VK_VERTEX_WEATHER){sm.codeSize=ssx3_vk_native_weather_points_vert_spv_bytes;sm.pCode=ssx3_vk_native_weather_points_vert_spv;}
  else if(q->vertex_layout==SSX3_VK_VERTEX_SPHERE){sm.codeSize=ssx3_vk_native_sphere_vert_spv_bytes;sm.pCode=ssx3_vk_native_sphere_vert_spv;}
  else if(q->vertex_layout==SSX3_VK_VERTEX_BLIT){sm.codeSize=ssx3_vk_native_blit_vert_spv_bytes;sm.pCode=ssx3_vk_native_blit_vert_spv;}
  else if(q->vertex_layout==SSX3_VK_VERTEX_PATCH){sm.codeSize=ssx3_vk_native_patch_basic_vert_spv_bytes;sm.pCode=ssx3_vk_native_patch_basic_vert_spv;}
  else if(q->vertex_layout==SSX3_VK_VERTEX_MESH_SECONDARY){sm.codeSize=ssx3_vk_native_mesh_secondary_vert_spv_bytes;sm.pCode=ssx3_vk_native_mesh_secondary_vert_spv;}
  else if(q->vertex_layout==SSX3_VK_VERTEX_MESH){sm.codeSize=ssx3_vk_native_mesh_vert_spv_bytes;sm.pCode=ssx3_vk_native_mesh_vert_spv;}
  else if(q->vertex_layout==SSX3_VK_VERTEX_OCCLUSION){sm.codeSize=ssx3_vk_native_occlusion_vert_spv_bytes;sm.pCode=ssx3_vk_native_occlusion_vert_spv;}
  else if(q->vertex_layout==SSX3_VK_VERTEX_SCREEN_QUAD){sm.codeSize=ssx3_vk_native_screen_quad_vert_spv_bytes;sm.pCode=ssx3_vk_native_screen_quad_vert_spv;}
  else if(q->vertex_layout==SSX3_VK_VERTEX_MESH_STRIP){sm.codeSize=ssx3_vk_native_mesh_strip_vert_spv_bytes;sm.pCode=ssx3_vk_native_mesh_strip_vert_spv;}
  else if(q->vertex_layout==SSX3_VK_VERTEX_INDEXED_STRIP){sm.codeSize=ssx3_vk_native_indexed_strip_vert_spv_bytes;sm.pCode=ssx3_vk_native_indexed_strip_vert_spv;}
  else if(grid_layout(q->vertex_layout)){sm.codeSize=ssx3_vk_native_grid_vert_spv_bytes;sm.pCode=ssx3_vk_native_grid_vert_spv;}
  else if(q->fragment_kind==SSX3_VK_FRAGMENT_LINE_FOG){sm.codeSize=ssx3_vk_native_line_fog_vert_spv_bytes;sm.pCode=ssx3_vk_native_line_fog_vert_spv;}
  else {sm.codeSize=ssx3_vk_native_glyph_vert_spv_bytes;sm.pCode=ssx3_vk_native_glyph_vert_spv;}
 }
 {enum ssx3_vk_status status=program_create(c,d->cache,&sm,&d->vs);if(status)return status;d->borrowed_vertex_program=d->cache!=NULL;}
 sm.codeSize=color_material(q)?ssx3_vk_native_color_frag_spv_bytes:ssx3_vk_native_textured_frag_spv_bytes;
 sm.pCode=color_material(q)?ssx3_vk_native_color_frag_spv:ssx3_vk_native_textured_frag_spv;
 if(q->fragment_kind==SSX3_VK_FRAGMENT_TEXTURE_OPAQUE){sm.codeSize=ssx3_vk_native_blit_frag_spv_bytes;sm.pCode=ssx3_vk_native_blit_frag_spv;}
 switch(q->fragment_kind){
 case SSX3_VK_FRAGMENT_PARTICLE_TRACKS:sm.codeSize=ssx3_vk_native_particle_tracks_frag_spv_bytes;sm.pCode=ssx3_vk_native_particle_tracks_frag_spv;break;
 case SSX3_VK_FRAGMENT_PARTICLE_COLORS:sm.codeSize=ssx3_vk_native_particle_color_tracks_frag_spv_bytes;sm.pCode=ssx3_vk_native_particle_color_tracks_frag_spv;break;
 case SSX3_VK_FRAGMENT_WEATHER:sm.codeSize=ssx3_vk_native_weather_points_frag_spv_bytes;sm.pCode=ssx3_vk_native_weather_points_frag_spv;break;
 case SSX3_VK_FRAGMENT_PATCH_SURFACE:{
  if(q->fragment_variant==SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA){
   sm.codeSize=ssx3_vk_native_patch_surface_frag_no_alpha_spv_bytes;sm.pCode=ssx3_vk_native_patch_surface_frag_no_alpha_spv;
  }else if(q->fragment_variant==SSX3_VK_FRAG_VARIANT_EXACT_NO_DEPTH){
   sm.codeSize=ssx3_vk_native_patch_surface_frag_no_depth_spv_bytes;sm.pCode=ssx3_vk_native_patch_surface_frag_no_depth_spv;
  }else if(q->fragment_variant==SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA_NO_DEPTH){
   sm.codeSize=ssx3_vk_native_patch_surface_frag_no_alpha_no_depth_spv_bytes;sm.pCode=ssx3_vk_native_patch_surface_frag_no_alpha_no_depth_spv;
  }else{
   const uint32_t *programs[]={ssx3_vk_native_patch_surface_frag_spv,ssx3_vk_native_patch_surface_frag_disabled1_spv};
   const size_t sizes[]={ssx3_vk_native_patch_surface_frag_spv_bytes,ssx3_vk_native_patch_surface_frag_disabled1_spv_bytes};
   sm.codeSize=sizes[q->patch_disabled_textures];sm.pCode=programs[q->patch_disabled_textures];
  }
  break;
 }
 case SSX3_VK_FRAGMENT_PATCH_SURFACE_BLEND:{
  if(q->fragment_variant==SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA){
   sm.codeSize=ssx3_vk_native_patch_surface_blend_frag_no_alpha_spv_bytes;sm.pCode=ssx3_vk_native_patch_surface_blend_frag_no_alpha_spv;
  }else{
   const uint32_t *programs[]={ssx3_vk_native_patch_surface_blend_frag_spv,ssx3_vk_native_patch_surface_blend_frag_disabled1_spv};
   const size_t sizes[]={ssx3_vk_native_patch_surface_blend_frag_spv_bytes,ssx3_vk_native_patch_surface_blend_frag_disabled1_spv_bytes};
   sm.codeSize=sizes[q->patch_disabled_textures];sm.pCode=programs[q->patch_disabled_textures];
  }
  break;
 }
 case SSX3_VK_FRAGMENT_PATCH_DETAIL:{
  if(q->fragment_variant==SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA){
   sm.codeSize=ssx3_vk_native_patch_detail_frag_no_alpha_spv_bytes;sm.pCode=ssx3_vk_native_patch_detail_frag_no_alpha_spv;
  }else{
   const uint32_t *programs[]={ssx3_vk_native_patch_detail_frag_spv,ssx3_vk_native_patch_detail_frag_disabled1_spv,ssx3_vk_native_patch_detail_frag_disabled2_spv,ssx3_vk_native_patch_detail_frag_disabled3_spv};
   const size_t sizes[]={ssx3_vk_native_patch_detail_frag_spv_bytes,ssx3_vk_native_patch_detail_frag_disabled1_spv_bytes,ssx3_vk_native_patch_detail_frag_disabled2_spv_bytes,ssx3_vk_native_patch_detail_frag_disabled3_spv_bytes};
   sm.codeSize=sizes[q->patch_disabled_textures];sm.pCode=programs[q->patch_disabled_textures];
  }
  break;
 }
 case SSX3_VK_FRAGMENT_PATCH_REFLECTION:{
  if(q->fragment_variant==SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA){
   sm.codeSize=ssx3_vk_native_patch_reflection_frag_no_alpha_spv_bytes;sm.pCode=ssx3_vk_native_patch_reflection_frag_no_alpha_spv;
  }else{
   const uint32_t *programs[]={ssx3_vk_native_patch_reflection_frag_spv,ssx3_vk_native_patch_reflection_frag_disabled1_spv,ssx3_vk_native_patch_reflection_frag_disabled2_spv,ssx3_vk_native_patch_reflection_frag_disabled3_spv};
   const size_t sizes[]={ssx3_vk_native_patch_reflection_frag_spv_bytes,ssx3_vk_native_patch_reflection_frag_disabled1_spv_bytes,ssx3_vk_native_patch_reflection_frag_disabled2_spv_bytes,ssx3_vk_native_patch_reflection_frag_disabled3_spv_bytes};
   sm.codeSize=sizes[q->patch_disabled_textures];sm.pCode=programs[q->patch_disabled_textures];
  }
  break;
 }
 case SSX3_VK_FRAGMENT_PATCH_DETAIL_BLEND:{
  if(q->fragment_variant==SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA){
   sm.codeSize=ssx3_vk_native_patch_detail_blend_frag_no_alpha_spv_bytes;sm.pCode=ssx3_vk_native_patch_detail_blend_frag_no_alpha_spv;
  }else{
   const uint32_t *programs[]={ssx3_vk_native_patch_detail_blend_frag_spv,ssx3_vk_native_patch_detail_blend_frag_disabled1_spv,ssx3_vk_native_patch_detail_blend_frag_disabled2_spv,ssx3_vk_native_patch_detail_blend_frag_disabled3_spv};
   const size_t sizes[]={ssx3_vk_native_patch_detail_blend_frag_spv_bytes,ssx3_vk_native_patch_detail_blend_frag_disabled1_spv_bytes,ssx3_vk_native_patch_detail_blend_frag_disabled2_spv_bytes,ssx3_vk_native_patch_detail_blend_frag_disabled3_spv_bytes};
   sm.codeSize=sizes[q->patch_disabled_textures];sm.pCode=programs[q->patch_disabled_textures];
  }
  break;
 }
 case SSX3_VK_FRAGMENT_PATCH_REFLECTION_BLEND:{
  if(q->fragment_variant==SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA){
   sm.codeSize=ssx3_vk_native_patch_reflection_blend_frag_no_alpha_spv_bytes;sm.pCode=ssx3_vk_native_patch_reflection_blend_frag_no_alpha_spv;
  }else{
   const uint32_t *programs[]={ssx3_vk_native_patch_reflection_blend_frag_spv,ssx3_vk_native_patch_reflection_blend_frag_disabled1_spv,ssx3_vk_native_patch_reflection_blend_frag_disabled2_spv,ssx3_vk_native_patch_reflection_blend_frag_disabled3_spv};
   const size_t sizes[]={ssx3_vk_native_patch_reflection_blend_frag_spv_bytes,ssx3_vk_native_patch_reflection_blend_frag_disabled1_spv_bytes,ssx3_vk_native_patch_reflection_blend_frag_disabled2_spv_bytes,ssx3_vk_native_patch_reflection_blend_frag_disabled3_spv_bytes};
   sm.codeSize=sizes[q->patch_disabled_textures];sm.pCode=programs[q->patch_disabled_textures];
  }
  break;
 }
 case SSX3_VK_FRAGMENT_PATCH_SPECIAL:{
  if(q->fragment_variant==SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA){
   sm.codeSize=ssx3_vk_native_patch_special_frag_no_alpha_spv_bytes;sm.pCode=ssx3_vk_native_patch_special_frag_no_alpha_spv;
  }else if(q->fragment_variant==SSX3_VK_FRAG_VARIANT_EXACT_NO_DEPTH||q->fragment_variant==SSX3_VK_FRAG_VARIANT_BEAM_DEPTH_ALPHA){
   sm.codeSize=ssx3_vk_native_patch_special_frag_no_depth_spv_bytes;sm.pCode=ssx3_vk_native_patch_special_frag_no_depth_spv;
  }else if(q->fragment_variant==SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA_NO_DEPTH||q->fragment_variant==SSX3_VK_FRAG_VARIANT_BEAM_DEPTH_NO_ALPHA){
   sm.codeSize=ssx3_vk_native_patch_special_frag_no_alpha_no_depth_spv_bytes;sm.pCode=ssx3_vk_native_patch_special_frag_no_alpha_no_depth_spv;
  }else{
   const uint32_t *programs[]={ssx3_vk_native_patch_special_frag_spv,ssx3_vk_native_patch_special_frag_disabled1_spv};
   const size_t sizes[]={ssx3_vk_native_patch_special_frag_spv_bytes,ssx3_vk_native_patch_special_frag_disabled1_spv_bytes};
   sm.codeSize=sizes[q->patch_disabled_textures];sm.pCode=programs[q->patch_disabled_textures];
  }
  break;
 }
 case SSX3_VK_FRAGMENT_GRID_STANDARD:sm.codeSize=ssx3_vk_native_grid_standard_frag_spv_bytes;sm.pCode=ssx3_vk_native_grid_standard_frag_spv;break;
 case SSX3_VK_FRAGMENT_GRID_REFLECTED:sm.codeSize=ssx3_vk_native_grid_reflected_frag_spv_bytes;sm.pCode=ssx3_vk_native_grid_reflected_frag_spv;break;
 case SSX3_VK_FRAGMENT_GRID_PROJECTED:sm.codeSize=ssx3_vk_native_grid_projected_frag_spv_bytes;sm.pCode=ssx3_vk_native_grid_projected_frag_spv;break;
 case SSX3_VK_FRAGMENT_SPHERE_FOG:sm.codeSize=ssx3_vk_native_sphere_fog_frag_spv_bytes;sm.pCode=ssx3_vk_native_sphere_fog_frag_spv;break;
 case SSX3_VK_FRAGMENT_MESH_SECONDARY:sm.codeSize=ssx3_vk_native_mesh_secondary_frag_spv_bytes;sm.pCode=ssx3_vk_native_mesh_secondary_frag_spv;break;
 case SSX3_VK_FRAGMENT_MESH_BASIC:sm.codeSize=ssx3_vk_native_mesh_basic_frag_spv_bytes;sm.pCode=ssx3_vk_native_mesh_basic_frag_spv;break;
 case SSX3_VK_FRAGMENT_MESH_REFLECTED:sm.codeSize=ssx3_vk_native_mesh_reflected_frag_spv_bytes;sm.pCode=ssx3_vk_native_mesh_reflected_frag_spv;break;
 case SSX3_VK_FRAGMENT_LINE_FOG:sm.codeSize=ssx3_vk_native_line_fog_frag_spv_bytes;sm.pCode=ssx3_vk_native_line_fog_frag_spv;break;
 case SSX3_VK_FRAGMENT_OCCLUSION:sm.codeSize=ssx3_vk_native_occlusion_frag_spv_bytes;sm.pCode=ssx3_vk_native_occlusion_frag_spv;break;
 case SSX3_VK_FRAGMENT_SCREEN_QUAD:sm.codeSize=ssx3_vk_native_screen_quad_frag_spv_bytes;sm.pCode=ssx3_vk_native_screen_quad_frag_spv;break;
 case SSX3_VK_FRAGMENT_MESH_STRIP:sm.codeSize=ssx3_vk_native_mesh_strip_frag_spv_bytes;sm.pCode=ssx3_vk_native_mesh_strip_frag_spv;break;
 case SSX3_VK_FRAGMENT_INDEXED_STRIP:sm.codeSize=ssx3_vk_native_indexed_strip_frag_spv_bytes;sm.pCode=ssx3_vk_native_indexed_strip_frag_spv;break;
 default:break;
 }
 {enum ssx3_vk_status status=program_create(c,d->cache,&sm,&d->fs);if(status)return status;d->borrowed_fragment_program=d->cache!=NULL;}
 VkSpecializationMapEntry alpha_entry={.constantID=0,.offset=0,.size=sizeof(uint32_t)};
 VkSpecializationInfo alpha_spec={.mapEntryCount=1,.pMapEntries=&alpha_entry,.dataSize=sizeof q->alpha_discard,.pData=&q->alpha_discard};
 uint32_t billboard=q->vertex_layout==SSX3_VK_VERTEX_BILLBOARD,grid_variant=grid_layout(q->vertex_layout)?q->vertex_layout-SSX3_VK_VERTEX_GRID_STANDARD:0;
 uint32_t mesh_reflected=q->fragment_kind==SSX3_VK_FRAGMENT_MESH_REFLECTED,patch_variant=(uint32_t)q->patch_variant;
 VkSpecializationMapEntry grid_entry={.constantID=1,.offset=0,.size=sizeof grid_variant};
 VkSpecializationInfo grid_spec={.mapEntryCount=1,.pMapEntries=&grid_entry,.dataSize=sizeof grid_variant,.pData=&grid_variant};
 VkSpecializationInfo mesh_spec={.mapEntryCount=1,.pMapEntries=&grid_entry,.dataSize=sizeof mesh_reflected,.pData=&mesh_reflected};
 VkSpecializationInfo patch_spec={.mapEntryCount=1,.pMapEntries=&grid_entry,.dataSize=sizeof patch_variant,.pData=&patch_variant};
 VkSpecializationInfo vertex_spec={.mapEntryCount=1,.pMapEntries=&alpha_entry,.dataSize=sizeof billboard,.pData=&billboard};
 VkPipelineShaderStageCreateInfo stages[2]={
  {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_VERTEX_BIT,.module=d->vs,.pName="main",.pSpecializationInfo=(q->vertex_layout==SSX3_VK_VERTEX_GLYPH||q->vertex_layout==SSX3_VK_VERTEX_BILLBOARD)?&vertex_spec:grid_layout(q->vertex_layout)?&grid_spec:q->vertex_layout==SSX3_VK_VERTEX_MESH?&mesh_spec:q->vertex_layout==SSX3_VK_VERTEX_PATCH?&patch_spec:NULL},
  {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_FRAGMENT_BIT,.module=d->fs,.pName="main",.pSpecializationInfo=fragment_variant_uses_alpha_spec(q->fragment_variant)?&alpha_spec:NULL}};
 VkVertexInputBindingDescription binding={0,(uint32_t)ssx3_vk_runtime_vertex_stride(q),VK_VERTEX_INPUT_RATE_VERTEX};
 VkVertexInputAttributeDescription attrs[5]={{0,0,VK_FORMAT_R32G32B32A32_SFLOAT,0},{1,0,VK_FORMAT_R32G32B32A32_SFLOAT,16},{2,0,VK_FORMAT_R32G32B32A32_SFLOAT,32},{3,0,VK_FORMAT_R32G32B32A32_SFLOAT,48}};
 unsigned attribute_count=color_material(q)?4u:3u;
 if(native_vertex){
  attribute_count=4;
  attrs[0]=(VkVertexInputAttributeDescription){0,0,VK_FORMAT_R32G32B32_SFLOAT,0};
  attrs[1]=(VkVertexInputAttributeDescription){1,0,VK_FORMAT_R8G8B8A8_UNORM,12};
  attrs[2]=(VkVertexInputAttributeDescription){2,0,VK_FORMAT_R32G32_SFLOAT,16};
  attrs[3]=(VkVertexInputAttributeDescription){3,0,VK_FORMAT_R32G32_SFLOAT,billboard?24u:16u};
 }
 if(q->vertex_layout==SSX3_VK_VERTEX_SPHERE){
  attribute_count=2;attrs[0]=(VkVertexInputAttributeDescription){0,0,VK_FORMAT_R32G32B32_SFLOAT,0};
  attrs[1]=(VkVertexInputAttributeDescription){1,0,VK_FORMAT_R32G32_SFLOAT,12};
 }else if(q->vertex_layout==SSX3_VK_VERTEX_BLIT){
  attribute_count=2;attrs[0]=(VkVertexInputAttributeDescription){0,0,VK_FORMAT_R32G32_SFLOAT,0};
  attrs[1]=(VkVertexInputAttributeDescription){1,0,VK_FORMAT_R32G32_SFLOAT,8};
 }
 if(grid_layout(q->vertex_layout)){
  attribute_count=4;attrs[0]=(VkVertexInputAttributeDescription){0,0,VK_FORMAT_R32G32B32_SFLOAT,0};
  attrs[1]=(VkVertexInputAttributeDescription){1,0,VK_FORMAT_R32G32_SFLOAT,12};
  attrs[2]=(VkVertexInputAttributeDescription){2,0,VK_FORMAT_R32G32B32_SFLOAT,20};
  attrs[3]=(VkVertexInputAttributeDescription){3,0,VK_FORMAT_R16G16_SNORM,32};
 }
 if(q->vertex_layout==SSX3_VK_VERTEX_MESH||q->vertex_layout==SSX3_VK_VERTEX_MESH_SECONDARY){
  attribute_count=5;
  attrs[0]=(VkVertexInputAttributeDescription){0,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(struct ssx3_vk_mesh_vertex,position)};
  attrs[1]=(VkVertexInputAttributeDescription){1,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(struct ssx3_vk_mesh_vertex,normal)};
  attrs[2]=(VkVertexInputAttributeDescription){2,0,VK_FORMAT_R32G32_SFLOAT,offsetof(struct ssx3_vk_mesh_vertex,uv)};
  attrs[3]=(VkVertexInputAttributeDescription){3,0,VK_FORMAT_R32_SFLOAT,offsetof(struct ssx3_vk_mesh_vertex,palette_row)};
  attrs[4]=(VkVertexInputAttributeDescription){4,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(struct ssx3_vk_mesh_vertex,morph_delta)};
 }
 if(q->vertex_layout==SSX3_VK_VERTEX_PATCH){
  attribute_count=5;
  attrs[0]=(VkVertexInputAttributeDescription){0,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(struct ssx3_vk_patch_vertex,position)};
  attrs[1]=(VkVertexInputAttributeDescription){1,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(struct ssx3_vk_patch_vertex,normal)};
  attrs[2]=(VkVertexInputAttributeDescription){2,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(struct ssx3_vk_patch_vertex,reflection_normal)};
  attrs[3]=(VkVertexInputAttributeDescription){3,0,VK_FORMAT_R32G32B32A32_SFLOAT,offsetof(struct ssx3_vk_patch_vertex,color)};
  attrs[4]=(VkVertexInputAttributeDescription){4,0,VK_FORMAT_R32G32_SFLOAT,offsetof(struct ssx3_vk_patch_vertex,uv)};
 }
 if(q->vertex_layout==SSX3_VK_VERTEX_WRAPPED_POINTS){
  attribute_count=1;attrs[0]=(VkVertexInputAttributeDescription){0,0,VK_FORMAT_R32G32B32_SFLOAT,0};
 }
 if(q->vertex_layout==SSX3_VK_VERTEX_WEATHER){
  attribute_count=2;
  attrs[0]=(VkVertexInputAttributeDescription){0,0,VK_FORMAT_R32G32B32A32_SFLOAT,0};
  attrs[1]=(VkVertexInputAttributeDescription){1,0,VK_FORMAT_R32G32B32A32_SFLOAT,16};
 }
 if(q->vertex_layout==SSX3_VK_VERTEX_PARTICLE_TRACKS || q->vertex_layout==SSX3_VK_VERTEX_PARTICLE_COLORS || q->vertex_layout==SSX3_VK_VERTEX_ANIMATED_POINTS){
  attribute_count=4;
  attrs[0]=(VkVertexInputAttributeDescription){0,0,VK_FORMAT_R32G32B32A32_SFLOAT,0};
  attrs[1]=(VkVertexInputAttributeDescription){1,0,VK_FORMAT_R32G32B32_SFLOAT,16};
  attrs[2]=(VkVertexInputAttributeDescription){2,0,VK_FORMAT_R32G32_SFLOAT,28};
  attrs[3]=(VkVertexInputAttributeDescription){3,0,VK_FORMAT_R16_SSCALED,36};
 }
 if(q->vertex_layout==SSX3_VK_VERTEX_OCCLUSION){
  attribute_count=2;
  attrs[0]=(VkVertexInputAttributeDescription){0,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(struct ssx3_vk_occlusion_vertex,position)};
  attrs[1]=(VkVertexInputAttributeDescription){1,0,VK_FORMAT_R8G8B8A8_UNORM,offsetof(struct ssx3_vk_occlusion_vertex,color_bgra)};
 }
 if(q->vertex_layout==SSX3_VK_VERTEX_SCREEN_QUAD){
  attribute_count=3;
  attrs[0]=(VkVertexInputAttributeDescription){0,0,VK_FORMAT_R32G32B32A32_SFLOAT,offsetof(struct ssx3_vk_screen_quad_vertex,position)};
  attrs[1]=(VkVertexInputAttributeDescription){1,0,VK_FORMAT_R8G8B8A8_UNORM,offsetof(struct ssx3_vk_screen_quad_vertex,color_bgra)};
  attrs[2]=(VkVertexInputAttributeDescription){2,0,VK_FORMAT_R32G32_SFLOAT,offsetof(struct ssx3_vk_screen_quad_vertex,uv)};
 }
 if(q->vertex_layout==SSX3_VK_VERTEX_MESH_STRIP||q->vertex_layout==SSX3_VK_VERTEX_INDEXED_STRIP){
  attribute_count=3;
  attrs[0]=(VkVertexInputAttributeDescription){0,0,VK_FORMAT_R32G32B32_SFLOAT,0};
  attrs[1]=(VkVertexInputAttributeDescription){1,0,VK_FORMAT_R8G8B8A8_UNORM,12};
  attrs[2]=(VkVertexInputAttributeDescription){2,0,q->vertex_layout==SSX3_VK_VERTEX_MESH_STRIP?VK_FORMAT_R32G32_SFLOAT:VK_FORMAT_R16G16_SNORM,16};
 }
 if(prepare_only)for(unsigned i=0;i<attribute_count;i++){
  VkFormatProperties props;
  vkGetPhysicalDeviceFormatProperties(c->physical,attrs[i].format,&props);
  if(!(props.bufferFeatures&VK_FORMAT_FEATURE_VERTEX_BUFFER_BIT))return SSX3_VK_OK;
 }
 VkPipelineVertexInputStateCreateInfo vi={.sType=VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,.vertexBindingDescriptionCount=1,.pVertexBindingDescriptions=&binding,.vertexAttributeDescriptionCount=attribute_count,.pVertexAttributeDescriptions=attrs};
 VkPipelineInputAssemblyStateCreateInfo ia={.sType=VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,.topology=q->topology};
 VkPipelineViewportStateCreateInfo vp={.sType=VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,.viewportCount=1,.scissorCount=1};
 VkPipelineRasterizationStateCreateInfo rs={.sType=VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,.polygonMode=VK_POLYGON_MODE_FILL,.cullMode=q->cull_mode,.frontFace=q->front_face,.lineWidth=1};
 VkPipelineMultisampleStateCreateInfo ms={.sType=VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,.rasterizationSamples=samples};

 VkPipelineDepthStencilStateCreateInfo ds={.sType=VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,.depthTestEnable=q->depth_enable,.depthWriteEnable=q->depth_write,.depthCompareOp=q->depth_func,.stencilTestEnable=q->stencil_enable,.front=q->stencil,.back=q->stencil,.minDepthBounds=0,.maxDepthBounds=1};
 VkPipelineColorBlendAttachmentState blend={.blendEnable=q->blend_enable,.srcColorBlendFactor=q->blend_src,.dstColorBlendFactor=q->blend_dst,.colorBlendOp=q->blend_equation,
  .srcAlphaBlendFactor=q->blend_src,.dstAlphaBlendFactor=q->blend_dst,.alphaBlendOp=q->blend_equation,.colorWriteMask=q->color_mask};
 VkPipelineColorBlendStateCreateInfo cb={.sType=VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,.attachmentCount=1,.pAttachments=&blend};
 VkDynamicState states[]={VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR,VK_DYNAMIC_STATE_BLEND_CONSTANTS,
  VK_DYNAMIC_STATE_STENCIL_COMPARE_MASK,VK_DYNAMIC_STATE_STENCIL_WRITE_MASK,VK_DYNAMIC_STATE_STENCIL_REFERENCE,
  VK_DYNAMIC_STATE_CULL_MODE_EXT,VK_DYNAMIC_STATE_FRONT_FACE_EXT,VK_DYNAMIC_STATE_DEPTH_TEST_ENABLE_EXT,
  VK_DYNAMIC_STATE_DEPTH_WRITE_ENABLE_EXT,VK_DYNAMIC_STATE_DEPTH_COMPARE_OP_EXT,VK_DYNAMIC_STATE_STENCIL_TEST_ENABLE_EXT,
  VK_DYNAMIC_STATE_STENCIL_OP_EXT,VK_DYNAMIC_STATE_COLOR_BLEND_ENABLE_EXT,VK_DYNAMIC_STATE_COLOR_BLEND_EQUATION_EXT,
  VK_DYNAMIC_STATE_COLOR_WRITE_MASK_EXT};
 VkPipelineDynamicStateCreateInfo dyn={.sType=VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,.dynamicStateCount=c->dynamic_draw.CullMode?sizeof states/sizeof *states:6,.pDynamicStates=states};
 VkPipelineFragmentShadingRateStateCreateInfoKHR fsr={
  .sType=VK_STRUCTURE_TYPE_PIPELINE_FRAGMENT_SHADING_RATE_STATE_CREATE_INFO_KHR,
  .fragmentSize={
   (q->shading_rate==SSX3_VK_SHADING_RATE_2X2||q->shading_rate==SSX3_VK_SHADING_RATE_2X1)?2u:1u,
   (q->shading_rate==SSX3_VK_SHADING_RATE_2X2||q->shading_rate==SSX3_VK_SHADING_RATE_1X2)?2u:1u
  },
  .combinerOps={VK_FRAGMENT_SHADING_RATE_COMBINER_OP_KEEP_KHR,VK_FRAGMENT_SHADING_RATE_COMBINER_OP_KEEP_KHR}
 };
 VkGraphicsPipelineCreateInfo gp={.sType=VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,.pNext=q->shading_rate!=SSX3_VK_SHADING_RATE_1X1?&fsr:NULL,.stageCount=2,.pStages=stages,.pVertexInputState=&vi,.pInputAssemblyState=&ia,
  .pViewportState=&vp,.pRasterizationState=&rs,.pMultisampleState=&ms,.pDepthStencilState=&ds,.pColorBlendState=&cb,.pDynamicState=&dyn,.layout=d->layout,.renderPass=d->pass,.subpass=0};
 uint64_t started=c->profiling_enabled?pipeline_time():0;
 VkPipeline made=VK_NULL_HANDLE;VkResult vkr=vkCreateGraphicsPipelines(c->device,d->cache?d->cache->vk_pipeline_cache:VK_NULL_HANDLE,1,&gp,NULL,&made);
 if(started){
  uint64_t end=pipeline_time();
  fprintf(stderr,"NATIVE_PIPELINE_CREATE context=%llu monotonic_ns=%llu wall_ns=%llu warm=%u dynamic=%u vertex=%u fragment=%u topology=%u variant=%u samples=%u depth=%u result=%d\n",
   (unsigned long long)c->owner_cookie,(unsigned long long)end,(unsigned long long)(end>=started?end-started:0),
   prepare_only,c->dynamic_draw.CullMode!=NULL,(unsigned)key.vertex_layout,key.fragment_kind,(unsigned)key.topology,
   key.patch_variant,(unsigned)samples,has_depth,(int)vkr);
 }
 /* Vulkan pipeline output is cleanup-valid even on partial failure. */
 d->pipeline=made;enum ssx3_vk_status st=native(c,vkr,"runtime draw pipeline");if(st)return st;
 if(d->cache){
  struct pipeline_entry *target=NULL;
  for(unsigned i=set_base;i<set_base+PIPELINE_CACHE_WAYS;i++){struct pipeline_entry *e=&d->cache->entries[i];
   if(!e->live){target=e;break;}
   if(!e->refs&&(!target||e->last_used<target->last_used))target=e;
  }
  if(target){
   if(target->live){
    if(target->pipeline){vkDestroyPipeline(c->device,target->pipeline,NULL);target->pipeline=VK_NULL_HANDLE;}
    if(target->layout){vkDestroyPipelineLayout(c->device,target->layout,NULL);target->layout=VK_NULL_HANDLE;}
    if(target->descriptor_layout){vkDestroyDescriptorSetLayout(c->device,target->descriptor_layout,NULL);target->descriptor_layout=VK_NULL_HANDLE;}
    target->pass=VK_NULL_HANDLE;
   }
   target->key=key;target->hash=key_hash;target->last_used=++d->cache->lru_clock;target->refs=1;
   target->pass=d->pass;target->descriptor_layout=d->descriptor_layout;target->layout=d->layout;target->pipeline=d->pipeline;target->live=1;d->entry=target;d->cache->last_pipeline=target;
  }
 }
 return SSX3_VK_OK;
}

static enum ssx3_vk_status prepare_scene_pipelines(struct ssx3_vk_context *c,struct ssx3_vk_runtime_pipeline_cache *cache){
 if(!c->dynamic_draw.CullMode)return SSX3_VK_OK;
 static const struct {
  enum ssx3_vk_vertex_layout vertex;
  enum ssx3_vk_fragment_kind fragment;
  enum ssx3_vk_patch_vertex_variant variant;
  enum ssx3_vk_fragment_variant frag_variant;
  enum ssx3_vk_shading_rate rate;
 } programs[]={
  {SSX3_VK_VERTEX_PARTICLE_TRACKS,SSX3_VK_FRAGMENT_PARTICLE_TRACKS,0,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_PARTICLE_COLORS,SSX3_VK_FRAGMENT_PARTICLE_COLORS,0,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_ANIMATED_POINTS,SSX3_VK_FRAGMENT_PARTICLE_COLORS,0,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_WRAPPED_POINTS,SSX3_VK_FRAGMENT_PARTICLE_COLORS,0,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_WEATHER,SSX3_VK_FRAGMENT_WEATHER,0,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_INDEXED_STRIP,SSX3_VK_FRAGMENT_INDEXED_STRIP,0,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_INDEXED_STRIP,SSX3_VK_FRAGMENT_LINE_FOG,0,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_MESH_STRIP,SSX3_VK_FRAGMENT_MESH_STRIP,0,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_GLYPH,SSX3_VK_FRAGMENT_TEXTURE_MODULATE,0,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_BILLBOARD,SSX3_VK_FRAGMENT_TEXTURE_MODULATE,0,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_SPHERE,SSX3_VK_FRAGMENT_SPHERE_FOG,0,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_GRID_STANDARD,SSX3_VK_FRAGMENT_GRID_STANDARD,0,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_GRID_PROJECTED,SSX3_VK_FRAGMENT_GRID_PROJECTED,0,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_GRID_REFLECTED,SSX3_VK_FRAGMENT_GRID_REFLECTED,0,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_MESH,SSX3_VK_FRAGMENT_MESH_BASIC,0,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_MESH,SSX3_VK_FRAGMENT_MESH_REFLECTED,0,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_MESH_SECONDARY,SSX3_VK_FRAGMENT_MESH_SECONDARY,0,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_PATCH,SSX3_VK_FRAGMENT_PATCH_SURFACE,SSX3_VK_PATCH_COLOR,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_PATCH,SSX3_VK_FRAGMENT_PATCH_SURFACE,SSX3_VK_PATCH_LIT,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_PATCH,SSX3_VK_FRAGMENT_PATCH_SURFACE,SSX3_VK_PATCH_COLOR,SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_PATCH,SSX3_VK_FRAGMENT_PATCH_SURFACE,SSX3_VK_PATCH_LIT,SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_PATCH,SSX3_VK_FRAGMENT_PATCH_SURFACE,SSX3_VK_PATCH_COLOR,SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA_NO_DEPTH,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_PATCH,SSX3_VK_FRAGMENT_PATCH_SURFACE,SSX3_VK_PATCH_LIT,SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA_NO_DEPTH,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_PATCH,SSX3_VK_FRAGMENT_PATCH_DETAIL,SSX3_VK_PATCH_COLOR,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_PATCH,SSX3_VK_FRAGMENT_PATCH_DETAIL,SSX3_VK_PATCH_LIT,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_PATCH,SSX3_VK_FRAGMENT_PATCH_DETAIL,SSX3_VK_PATCH_COLOR,SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_PATCH,SSX3_VK_FRAGMENT_PATCH_DETAIL,SSX3_VK_PATCH_LIT,SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_PATCH,SSX3_VK_FRAGMENT_PATCH_DETAIL_BLEND,SSX3_VK_PATCH_COLOR,SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_PATCH,SSX3_VK_FRAGMENT_PATCH_DETAIL_BLEND,SSX3_VK_PATCH_LIT,SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_PATCH,SSX3_VK_FRAGMENT_PATCH_REFLECTION,SSX3_VK_PATCH_COLOR_REFLECTED,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_PATCH,SSX3_VK_FRAGMENT_PATCH_REFLECTION,SSX3_VK_PATCH_LIT_REFLECTED,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_PATCH,SSX3_VK_FRAGMENT_PATCH_REFLECTION,SSX3_VK_PATCH_COLOR_REFLECTED,SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_PATCH,SSX3_VK_FRAGMENT_PATCH_REFLECTION,SSX3_VK_PATCH_LIT_REFLECTED,SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_PATCH,SSX3_VK_FRAGMENT_PATCH_SPECIAL,SSX3_VK_PATCH_COLOR,SSX3_VK_FRAG_VARIANT_REFERENCE,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_PATCH,SSX3_VK_FRAGMENT_PATCH_SPECIAL,SSX3_VK_PATCH_COLOR,SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_PATCH,SSX3_VK_FRAGMENT_PATCH_SPECIAL,SSX3_VK_PATCH_COLOR,SSX3_VK_FRAG_VARIANT_BEAM_DEPTH_NO_ALPHA,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_PATCH,SSX3_VK_FRAGMENT_PATCH_SPECIAL,SSX3_VK_PATCH_COLOR,SSX3_VK_FRAG_VARIANT_BEAM_DEPTH_ALPHA,SSX3_VK_SHADING_RATE_1X1},
  {SSX3_VK_VERTEX_PATCH,SSX3_VK_FRAGMENT_PATCH_SPECIAL,SSX3_VK_PATCH_COLOR,SSX3_VK_FRAG_VARIANT_BEAM_DEPTH_NO_ALPHA,SSX3_VK_SHADING_RATE_2X2},
  {SSX3_VK_VERTEX_PATCH,SSX3_VK_FRAGMENT_PATCH_SPECIAL,SSX3_VK_PATCH_COLOR,SSX3_VK_FRAG_VARIANT_BEAM_DEPTH_ALPHA,SSX3_VK_SHADING_RATE_2X2}
 };
 for(unsigned i=0;i<sizeof programs/sizeof *programs;i++){
  unsigned points=programs[i].vertex>=SSX3_VK_VERTEX_PARTICLE_TRACKS&&programs[i].vertex<=SSX3_VK_VERTEX_ANIMATED_POINTS;
  if(points&&!c->enabled_features.largePoints)continue;
  if(programs[i].rate!=SSX3_VK_SHADING_RATE_1X1&&
     (!c->fragment_shading_rate_enabled||!(c->single_sample_shading_rate_mask&(1u<<programs[i].rate))))continue;
  struct ssx3_vk_runtime_draw d={.cache=cache,.request={
   .vertex_layout=programs[i].vertex,.fragment_kind=programs[i].fragment,.patch_variant=programs[i].variant,
   .fragment_variant=programs[i].frag_variant,.shading_rate=programs[i].rate,
   .topology=points?VK_PRIMITIVE_TOPOLOGY_POINT_LIST:
    programs[i].vertex==SSX3_VK_VERTEX_SPHERE?VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST:VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP}};
  d.sample_mask=ssx3_vk_runtime_sample_mask(&d.request);
  enum ssx3_vk_status status=create_objects(c,&d,0,1,VK_SAMPLE_COUNT_1_BIT,1);
  if(d.entry)--d.entry->refs;
  else{
   if(d.pipeline)vkDestroyPipeline(c->device,d.pipeline,NULL);
   if(d.layout)vkDestroyPipelineLayout(c->device,d.layout,NULL);
   if(d.descriptor_layout)vkDestroyDescriptorSetLayout(c->device,d.descriptor_layout,NULL);
  }
  if(status)return status;
 }
 return SSX3_VK_OK;
}

static void sampled_layouts(struct ssx3_vk_runtime_draw*d,unsigned known){
 for(unsigned i=0;i<3;i++)if(d->sample_mask&(1u<<i)){
  struct ssx3_vk_image *image=sample_image(&d->target,i);
  if(known)image->layout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
  image->layout_known=known;
 }
}
static enum ssx3_vk_status wait_draw(struct ssx3_vk_context*c,struct ssx3_vk_runtime_draw*d){
 if(!d->submitted||d->attempt!=c->attempted||d->submission!=c->submitted)return SSX3_VK_NATIVE;
 enum ssx3_vk_status st=ssx3_vk_command_wait(c,SSX3_VK_WAIT_NS);if(st)return st;
 d->target.color->layout=(d->request.source_readback&&!d->target.color->resolve)?VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;d->target.color->layout_known=1;
 if(d->target.depth){d->target.depth->layout=(d->request.source_readback&&!d->target.depth->resolve)?VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;d->target.depth->layout_known=1;}
 if(d->target.color->resolve){d->target.color->resolve->layout=d->request.source_readback?VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;d->target.color->resolve->layout_known=1;}
 if(d->target.depth&&d->target.depth->resolve){d->target.depth->resolve->layout=d->request.source_readback?VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;d->target.depth->resolve->layout_known=1;}
 sampled_layouts(d,1);
 d->active=0;d->complete=1;return SSX3_VK_OK;
}
static void record_draw_commands(struct ssx3_vk_context*c,VkCommandBuffer command,struct ssx3_vk_runtime_draw*d,const struct ssx3_vk_runtime_draw *previous){
 const struct ssx3_vk_runtime_draw_request*q=&d->request,*prior=previous?&previous->request:NULL;
 if(!previous||previous->pipeline!=d->pipeline)vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,d->pipeline);
 const struct ssx3_vk_dynamic_draw *cmd=&c->dynamic_draw;
 if(cmd->CullMode){
  if(!prior||prior->cull_mode!=q->cull_mode)cmd->CullMode(command,q->cull_mode);
  if(!prior||prior->front_face!=q->front_face)cmd->FrontFace(command,q->front_face);
  if(!prior||prior->depth_enable!=q->depth_enable)cmd->DepthTestEnable(command,q->depth_enable);
  if(!prior||prior->depth_write!=q->depth_write)cmd->DepthWriteEnable(command,q->depth_write);
  if(!prior||prior->depth_func!=q->depth_func)cmd->DepthCompareOp(command,q->depth_func);
  if(!prior||prior->stencil_enable!=q->stencil_enable)cmd->StencilTestEnable(command,q->stencil_enable);
  if(!prior||prior->stencil.failOp!=q->stencil.failOp||prior->stencil.passOp!=q->stencil.passOp||
     prior->stencil.depthFailOp!=q->stencil.depthFailOp||prior->stencil.compareOp!=q->stencil.compareOp)
   cmd->StencilOp(command,VK_STENCIL_FACE_FRONT_AND_BACK,q->stencil.failOp,q->stencil.passOp,q->stencil.depthFailOp,q->stencil.compareOp);
  if(!prior||prior->blend_enable!=q->blend_enable){
   VkBool32 enabled=q->blend_enable;cmd->ColorBlendEnable(command,0,1,&enabled);
  }
  if(!prior||prior->blend_src!=q->blend_src||prior->blend_dst!=q->blend_dst||prior->blend_equation!=q->blend_equation){
   VkColorBlendEquationEXT eq={q->blend_src,q->blend_dst,q->blend_equation,q->blend_src,q->blend_dst,q->blend_equation};
   cmd->ColorBlendEquation(command,0,1,&eq);
  }
  if(!prior||prior->color_mask!=q->color_mask){
   VkColorComponentFlags mask=q->color_mask;cmd->ColorWriteMask(command,0,1,&mask);
  }
 }
 if(!prior||memcmp(&prior->viewport,&q->viewport,sizeof q->viewport))vkCmdSetViewport(command,0,1,&q->viewport);
 if(!prior||q->scissor_x!=prior->scissor_x||q->scissor_y!=prior->scissor_y||
    q->scissor_width!=prior->scissor_width||q->scissor_height!=prior->scissor_height){
  VkRect2D scissor={{(int32_t)q->scissor_x,(int32_t)q->scissor_y},{q->scissor_width,q->scissor_height}};
  vkCmdSetScissor(command,0,1,&scissor);
 }
 if(!prior||memcmp(q->blend_constant_rgba,prior->blend_constant_rgba,4)){
  float blend_constants[4];for(unsigned i=0;i<4;i++)blend_constants[i]=(float)q->blend_constant_rgba[i]/255.0f;
  vkCmdSetBlendConstants(command,blend_constants);
 }
 if(!prior||q->stencil.compareMask!=prior->stencil.compareMask)
  vkCmdSetStencilCompareMask(command,VK_STENCIL_FACE_FRONT_AND_BACK,q->stencil.compareMask);
 if(!prior||q->stencil.writeMask!=prior->stencil.writeMask)
  vkCmdSetStencilWriteMask(command,VK_STENCIL_FACE_FRONT_AND_BACK,q->stencil.writeMask);
 if(!prior||q->stencil.reference!=prior->stencil.reference)
  vkCmdSetStencilReference(command,VK_STENCIL_FACE_FRONT_AND_BACK,q->stencil.reference);
 if(!previous||previous->vertex_buffer!=d->vertex_buffer){
  VkDeviceSize offset=0;vkCmdBindVertexBuffers(command,0,1,&d->vertex_buffer->buffer,&offset);
 }else if(c->profiling_enabled&&d->cache&&d->cache->vertex_binds_saved<UINT64_MAX)++d->cache->vertex_binds_saved;
 if(color_material(q)&&(!previous||previous->layout!=d->layout||
    memcmp(q->operands,prior->operands,sizeof q->operands)||memcmp(q->fog_color,prior->fog_color,sizeof q->fog_color))){
  struct ssx3_material_push pc={0};
  for(unsigned i=0;i<SSX3_MAT_OPERAND_COUNT;i++){pc.operands[i*3]=q->operands[i].source;pc.operands[i*3+1]=q->operands[i].alpha;pc.operands[i*3+2]=q->operands[i].mapping;}
  memcpy(pc.fog,q->fog_color,sizeof pc.fog);
  vkCmdPushConstants(command,d->layout,VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof pc,&pc);
 }
 if(d->descriptor&&(!previous||previous->layout!=d->layout||previous->descriptor!=d->descriptor||
    previous->uniform_offset!=d->uniform_offset||previous->semantic_offset!=d->semantic_offset)){
  uint32_t offsets[2]={(uint32_t)d->uniform_offset,(uint32_t)d->semantic_offset};
  vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,d->layout,0,1,&d->descriptor,d->semantic_buffer?2u:1u,offsets);
 }
 if(d->visibility_pool)vkCmdBeginQuery(command,d->visibility_pool,d->visibility_index,VK_QUERY_CONTROL_PRECISE_BIT);
 if(q->index_count){
  if(!previous||previous->index_buffer!=d->index_buffer)
   vkCmdBindIndexBuffer(command,d->index_buffer->buffer,0,VK_INDEX_TYPE_UINT16);
  else if(c->profiling_enabled&&d->cache&&d->cache->index_binds_saved<UINT64_MAX)++d->cache->index_binds_saved;
  vkCmdDrawIndexed(command,q->index_count,1,(uint32_t)(d->index_offset/sizeof(uint16_t)),(int32_t)d->first_vertex,0);
 }else vkCmdDraw(command,q->vertex_count,1,d->first_vertex,0);
 if(d->visibility_pool)vkCmdEndQuery(command,d->visibility_pool,d->visibility_index);
}
static enum ssx3_vk_status record_draw_body(struct ssx3_vk_context*c,struct ssx3_vk_runtime_draw*d,
 VkImageLayout color_before,VkImageLayout depth_before,const VkImageLayout texture_before[3]){
 const struct ssx3_vk_runtime_draw_request*q=&d->request;
 enum ssx3_vk_status st;
 for(unsigned i=0;i<3;i++)if(d->sample_mask&(1u<<i)){
  struct ssx3_vk_image *image=sample_image(&d->target,i);int duplicate=0;
  for(unsigned j=0;j<i;j++)if((d->sample_mask&(1u<<j))&&sample_image(&d->target,j)==image)duplicate=1;
  if(!duplicate&&texture_before[i]!=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL){
   st=ssx3_vk_image_barrier(c,image,texture_before[i],VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
    VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT);if(st)return st;
  }
 }

 st=ssx3_vk_image_barrier(c,d->target.color,color_before,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
  VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
  VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT,VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);if(st)return st;
 if(d->target.depth){st=ssx3_vk_image_barrier(c,d->target.depth,depth_before,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
  VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
  VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT,VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);if(st)return st;}
 if(d->target.color->resolve){
  struct ssx3_vk_image *resolved=d->target.color->resolve;
  st=ssx3_vk_image_barrier(c,resolved,resolved->layout,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);if(st)return st;
 }
 if(d->target.depth&&d->target.depth->resolve){
  struct ssx3_vk_image *resolved=d->target.depth->resolve;
  st=ssx3_vk_image_barrier(c,resolved,resolved->layout,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT,VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);if(st)return st;
 }
 VkBufferMemoryBarrier barrier={.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_HOST_WRITE_BIT,
  .dstAccessMask=VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,
  .dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.buffer=d->vertex_buffer->buffer,.size=VK_WHOLE_SIZE};
 vkCmdPipelineBarrier(c->command,VK_PIPELINE_STAGE_HOST_BIT,VK_PIPELINE_STAGE_VERTEX_INPUT_BIT,0,0,NULL,1,&barrier,0,NULL);
 if(d->index_buffer){
  VkBufferMemoryBarrier index_barrier={.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_HOST_WRITE_BIT,
   .dstAccessMask=VK_ACCESS_INDEX_READ_BIT,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,
   .buffer=d->index_buffer->buffer,.size=VK_WHOLE_SIZE};
  vkCmdPipelineBarrier(c->command,VK_PIPELINE_STAGE_HOST_BIT,VK_PIPELINE_STAGE_VERTEX_INPUT_BIT,0,0,NULL,1,&index_barrier,0,NULL);
 }
 if(d->semantic_buffer){
  VkBufferMemoryBarrier semantic_barrier={.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_HOST_WRITE_BIT,
   .dstAccessMask=VK_ACCESS_UNIFORM_READ_BIT,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,
   .buffer=d->semantic_buffer->buffer,.size=VK_WHOLE_SIZE};
  vkCmdPipelineBarrier(c->command,VK_PIPELINE_STAGE_HOST_BIT,VK_PIPELINE_STAGE_VERTEX_SHADER_BIT,0,0,NULL,1,&semantic_barrier,0,NULL);
 }
 if(d->uniform_buffer){
  VkBufferMemoryBarrier uniform_barrier={.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_HOST_WRITE_BIT,
   .dstAccessMask=VK_ACCESS_UNIFORM_READ_BIT,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,
   .buffer=d->uniform_buffer->buffer,.size=VK_WHOLE_SIZE};
  vkCmdPipelineBarrier(c->command,VK_PIPELINE_STAGE_HOST_BIT,VK_PIPELINE_STAGE_VERTEX_SHADER_BIT|VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,0,0,NULL,1,&uniform_barrier,0,NULL);
 }
 if(d->visibility_pool)vkCmdResetQueryPool(c->command,d->visibility_pool,0,1);
 VkRenderPassBeginInfo begin={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,.renderPass=d->pass,
  .framebuffer=d->framebuffer,.renderArea={{0,0},{q->width,q->height}}};
 vkCmdBeginRenderPass(c->command,&begin,VK_SUBPASS_CONTENTS_INLINE);
 record_draw_commands(c,c->command,d,NULL);
 vkCmdEndRenderPass(c->command);
 if(q->source_readback){
  struct ssx3_vk_image *read_color=ssx3_vk_image_resolved(d->target.color),*read_depth=ssx3_vk_image_resolved(d->target.depth);
  st=ssx3_vk_image_barrier(c,read_color,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
   VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT);if(st)return st;
  st=ssx3_vk_image_barrier(c,read_depth,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
   VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,
   VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT);if(st)return st;
  size_t n=d->readback_bytes;VkBufferImageCopy r={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,d->target.color_level,0,1},.imageExtent={q->width,q->height,1}};
  vkCmdCopyImageToBuffer(c->command,read_color->image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,d->readback.buffer,1,&r);
  r.bufferOffset=n;r.imageSubresource.mipLevel=0;r.imageSubresource.aspectMask=VK_IMAGE_ASPECT_DEPTH_BIT;
  vkCmdCopyImageToBuffer(c->command,read_depth->image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,d->readback.buffer,1,&r);
  r.bufferOffset=n*2;r.imageSubresource.aspectMask=VK_IMAGE_ASPECT_STENCIL_BIT;
  vkCmdCopyImageToBuffer(c->command,read_depth->image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,d->readback.buffer,1,&r);
  VkBufferMemoryBarrier rb={.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,
   .dstAccessMask=VK_ACCESS_HOST_READ_BIT,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,
   .buffer=d->readback.buffer,.size=VK_WHOLE_SIZE};
  vkCmdPipelineBarrier(c->command,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,0,NULL,1,&rb,0,NULL);
 }
 return SSX3_VK_OK;
}
static enum ssx3_vk_status record_draw(struct ssx3_vk_context*c,struct ssx3_vk_runtime_draw*d){
 enum ssx3_vk_status invalidate=ssx3_native_render_image_version_invalidate(d->target.color);if(invalidate)return invalidate;
 if(d->target.depth){invalidate=ssx3_native_render_image_version_invalidate(d->target.depth);if(invalidate)return invalidate;}
 d->active=1;enum ssx3_vk_status st=ssx3_vk_command_begin(c);if(st)return st;
 VkImageLayout textures[3];for(unsigned i=0;i<3;i++){struct ssx3_vk_image *image=sample_image(&d->target,i);textures[i]=image?image->layout:VK_IMAGE_LAYOUT_UNDEFINED;}
 st=record_draw_body(c,d,d->target.color->layout,d->target.depth?d->target.depth->layout:VK_IMAGE_LAYOUT_UNDEFINED,textures);if(st)return st;
 uint64_t before=c->attempted;st=ssx3_vk_command_submit(c,0,NULL,NULL,0,NULL);
 if(c->attempted!=before)d->attempt=c->attempted;
 if(st){if(c->submission_in_use){d->target.color->layout_known=0;if(d->target.color->resolve)d->target.color->resolve->layout_known=0;if(d->target.depth){d->target.depth->layout_known=0;if(d->target.depth->resolve)d->target.depth->resolve->layout_known=0;}sampled_layouts(d,0);}return st;}
 d->submitted=1;d->submission=c->submitted;d->target.color->layout_known=0;if(d->target.color->resolve)d->target.color->resolve->layout_known=0;if(d->target.depth){d->target.depth->layout_known=0;if(d->target.depth->resolve)d->target.depth->resolve->layout_known=0;}
 sampled_layouts(d,0);
 return wait_draw(c,d);
}
static enum ssx3_vk_status request_refuse(struct ssx3_vk_context *c,const struct ssx3_vk_runtime_draw_request *q,const char *detail)
{
 fprintf(stderr,"NATIVE_DRAW_REFUSAL reason=\"%s\" layout=%u fragment=%u samples=%u topology=%u vertices=%u indices=%u size=%ux%u viewport=%g/%g/%g/%g lod=%g/%g/%g filters=%u/%u/%u depth=%u/%u visibility=%u deferred=%u\n",
  detail,(unsigned)q->vertex_layout,(unsigned)q->fragment_kind,ssx3_vk_runtime_sample_mask(q),(unsigned)q->topology,q->vertex_count,q->index_count,q->width,q->height,
  q->viewport.x,q->viewport.y,q->viewport.width,q->viewport.height,q->min_lod,q->max_lod,q->lod_bias,
  (unsigned)q->min_filter,(unsigned)q->mag_filter,(unsigned)q->mip_filter,q->depth_enable,q->depth_write,q->measure_visibility,q->defer_submit);
 return profile_refuse(c,detail);
}
static enum ssx3_vk_status draw_write(struct ssx3_vk_context *c,struct ssx3_vk_buffer *buffer,
 VkDeviceSize offset,const void *data,size_t bytes,unsigned recording_tail)
{
 if(!recording_tail)return ssx3_vk_buffer_write(c,buffer,offset,data,bytes);
 if(buffer->owner!=c||buffer->owner_cookie!=c->owner_cookie||buffer->original_self!=buffer||!buffer->mapped||
    !(buffer->properties&VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)||bytes>buffer->size||offset>buffer->size-bytes)
  return SSX3_VK_ARGUMENT;
 memcpy((unsigned char *)buffer->mapped+offset,data,bytes);
 return SSX3_VK_OK;
}
static enum ssx3_vk_status upload_geometry(struct ssx3_vk_context *c,struct ssx3_vk_runtime_pipeline_cache *p,
 const void *data,size_t bytes,size_t alignment,VkDeviceSize *offset,unsigned *in_arena,unsigned recording_tail){
 int hit;
 struct ssx3_geometry_entry *entry=ssx3_geometry_lookup(recording_tail?NULL:p->geometry,data,bytes,alignment,&hit);
 if(entry){
  if(hit){p->geometry_hits++;p->geometry_saved+=bytes;}
  else{
   enum ssx3_vk_status st=ssx3_vk_buffer_write(c,&p->batch_geom_arena,entry->offset,data,bytes);
   if(st){entry->key=0;return st;}
   p->geometry_stored+=bytes;
  }
  *offset=entry->offset;*in_arena=1;return SSX3_VK_OK;
 }
 VkDeviceSize pos=align_up_vk(p->batch_geom_used,alignment);
 if(bytes>p->batch_geom_arena.size||pos>p->batch_geom_arena.size-bytes){
  p->batch_geom_grow=1;return SSX3_VK_OK;
 }
 enum ssx3_vk_status st=draw_write(c,&p->batch_geom_arena,pos,data,bytes,recording_tail);if(st)return st;
 p->geometry_transient+=bytes;p->batch_geom_used=pos+bytes;*offset=pos;*in_arena=1;
 return SSX3_VK_OK;
}
static enum ssx3_vk_status runtime_draw_prepare(struct ssx3_vk_context*c,
 struct ssx3_vk_runtime_pipeline_cache **cache_slot,struct ssx3_vk_runtime_draw**out,const struct ssx3_vk_runtime_draw_target*t,
 const struct ssx3_vk_runtime_draw_request*q,VkFramebuffer shared_fb,
 struct ssx3_vk_runtime_draw *prealloc_draw,unsigned use_batch_pool,unsigned recording_tail){
 unsigned sample_mask;
 if(!c||c->original_self!=c||!c->owner_cookie||!c->device||!out||*out||!t||!request_valid(q,&sample_mask))return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 if(c->device_lost)return SSX3_VK_DEVICE_LOST;
 if(c->closing||(!recording_tail&&(c->command_state!=SSX3_VK_IDLE||c->submission_in_use)))return SSX3_VK_BUSY;
 if(q->measure_visibility&&!c->enabled_features.occlusionQueryPrecise)return request_refuse(c,q,"precise occlusion queries unavailable");
 struct ssx3_vk_runtime_pipeline_cache *cached_props=(cache_slot&&*cache_slot&&pipeline_cache_owner(c,*cache_slot))?*cache_slot:NULL;
 if(cached_props&&!cached_props->format_checks_ready){
  VkFormatProperties fp;
  vkGetPhysicalDeviceFormatProperties(c->physical,VK_FORMAT_R16_SSCALED,&fp);
  cached_props->r16_sscaled_ok=(fp.bufferFeatures&VK_FORMAT_FEATURE_VERTEX_BUFFER_BIT)!=0;
  vkGetPhysicalDeviceFormatProperties(c->physical,VK_FORMAT_R8G8B8A8_UNORM,&fp);
  cached_props->rgba8_linear_ok=(fp.optimalTilingFeatures&VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT)!=0;
  cached_props->format_checks_ready=1;
 }
 if(q->topology==VK_PRIMITIVE_TOPOLOGY_POINT_LIST&&!c->enabled_features.largePoints)
  return request_refuse(c,q,"large points unavailable");
 if(q->vertex_layout==SSX3_VK_VERTEX_PARTICLE_TRACKS || q->vertex_layout==SSX3_VK_VERTEX_PARTICLE_COLORS || q->vertex_layout==SSX3_VK_VERTEX_ANIMATED_POINTS){
  unsigned ok=cached_props?cached_props->r16_sscaled_ok:0;
  if(!cached_props){VkFormatProperties sequence_format;vkGetPhysicalDeviceFormatProperties(c->physical,VK_FORMAT_R16_SSCALED,&sequence_format);ok=(sequence_format.bufferFeatures&VK_FORMAT_FEATURE_VERTEX_BUFFER_BIT)!=0;}
  if(!ok)return request_refuse(c,q,"R16_SSCALED vertex buffers unavailable");
 }
 const VkPhysicalDeviceLimits*limits=&c->properties.limits;
 if(q->texture_anisotropy>0.0f&&(!c->enabled_features.samplerAnisotropy||q->texture_anisotropy>limits->maxSamplerAnisotropy))return request_refuse(c,q,"requested sampler anisotropy unavailable");
 if(semantic_uniform_size(q)>limits->maxUniformBufferRange)return request_refuse(c,q,"uniform payload exceeds device range");
 if(q->viewport.width>limits->maxViewportDimensions[0]||q->viewport.height>limits->maxViewportDimensions[1]||
    q->viewport.x<limits->viewportBoundsRange[0]||q->viewport.y<limits->viewportBoundsRange[0]||
    (double)q->viewport.x+q->viewport.width>limits->viewportBoundsRange[1]||
    (double)q->viewport.y+q->viewport.height>limits->viewportBoundsRange[1])return request_refuse(c,q,"viewport exceeds device bounds");
 int color_valid=draw_image_valid(c,t->color,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,recording_tail);
 int depth_valid=!t->depth||(color_valid&&draw_image_valid(c,t->depth,VK_FORMAT_D32_SFLOAT_S8_UINT,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,recording_tail));
 if(color_valid&&t->color->samples!=VK_SAMPLE_COUNT_1_BIT){
  uint32_t mask=0;enum ssx3_vk_status ms=ssx3_vk_msaa_capabilities(c,&mask);
  if(ms)return ms;
  unsigned count=t->color->samples==VK_SAMPLE_COUNT_2_BIT?2u:t->color->samples==VK_SAMPLE_COUNT_4_BIT?4u:0u;
  if(!count||!(mask&(1u<<count))||!t->color->resolve||!draw_image_valid(c,t->color->resolve,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,recording_tail)||t->color->resolve->samples!=VK_SAMPLE_COUNT_1_BIT||t->color->resolve->width!=q->width||t->color->resolve->height!=q->height||t->color_level||(t->color_view&&t->color_view!=t->color->view)||
   (t->depth&&(!t->depth->resolve||t->depth->samples!=t->color->samples||!draw_image_valid(c,t->depth->resolve,VK_FORMAT_D32_SFLOAT_S8_UINT,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,recording_tail)||t->depth->resolve->samples!=VK_SAMPLE_COUNT_1_BIT||t->depth->resolve->width!=q->width||t->depth->resolve->height!=q->height)))return request_refuse(c,q,"multisample attachments or resolve unsupported");
 }else if(t->depth&&t->depth->samples!=VK_SAMPLE_COUNT_1_BIT)return request_refuse(c,q,"attachment sample counts differ");
 if(!color_valid||
    (t->depth&&(!depth_valid||t->depth->levels!=1))||
    t->color==t->depth||t->color_level>=t->color->levels||
    (!t->color_view&&t->color->levels!=1)||
    level_extent(t->color->width,t->color_level)!=q->width||level_extent(t->color->height,t->color_level)!=q->height||
    (t->depth&&(t->depth->width!=q->width||t->depth->height!=q->height))){
  fprintf(stderr,"NATIVE_DRAW_ATTACHMENTS color_valid=%d color_format=%u color_size=%u/%u color_levels=%u selected_level=%u selected_view=%u depth_present=%u depth_valid=%d depth_format=%u depth_size=%u/%u depth_levels=%u same=%u\n",
   color_valid,color_valid?(unsigned)t->color->format:0,color_valid?t->color->width:0,color_valid?t->color->height:0,color_valid?t->color->levels:0,t->color_level,t->color_view!=VK_NULL_HANDLE,
   t->depth!=NULL,depth_valid,t->depth&&depth_valid?(unsigned)t->depth->format:0,t->depth&&depth_valid?t->depth->width:0,t->depth&&depth_valid?t->depth->height:0,t->depth&&depth_valid?t->depth->levels:0,t->color==t->depth);
  return request_refuse(c,q,"attachment format, level or dimensions do not match draw");
 }
 if((q->fragment_variant==SSX3_VK_FRAG_VARIANT_BEAM_DEPTH_NO_ALPHA||q->fragment_variant==SSX3_VK_FRAG_VARIANT_BEAM_DEPTH_ALPHA)&&
    (!t->depth||t->color->samples!=VK_SAMPLE_COUNT_1_BIT||t->depth->samples!=VK_SAMPLE_COUNT_1_BIT||t->color_level!=0u))
  return request_refuse(c,q,"beam depth variant requires single-sample depth target");
 if(q->shading_rate!=SSX3_VK_SHADING_RATE_1X1&&
    (!c->fragment_shading_rate_enabled||!(c->single_sample_shading_rate_mask&(1u<<q->shading_rate))))
  return request_refuse(c,q,"requested fragment shading rate unavailable");
 for(unsigned i=0;i<3;i++)if(sample_mask&(1u<<i)){
  struct ssx3_vk_image *image=sample_image(t,i);
  if(!draw_image_valid(c,image,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_USAGE_SAMPLED_BIT,recording_tail)||image==t->color||image==t->depth||image==t->color->resolve||(t->depth&&image==t->depth->resolve)){
   char detail[256];snprintf(detail,sizeof detail,
    "sample invalid layout=%u stage=%u exists=%d same_color=%d same_depth=%d format=%u usage=%u known=%u value=%u registered=%u",
    (unsigned)q->vertex_layout,i,image!=NULL,image==t->color,image==t->depth,image?(unsigned)image->format:0,
    image?(unsigned)image->usage:0,image?image->layout_known:0,image?(unsigned)image->layout:0,image?image->registered:0);
   return request_refuse(c,q,detail);
  }
  struct ssx3_vk_draw_sampler sampler=sample_state(q,i);
  if(fabsf(sampler.lod_bias)>limits->maxSamplerLodBias)return request_refuse(c,q,"sampler LOD bias exceeds device limit");
  sampler=effective_sample_state(q,i,limits);
  if(image->format==VK_FORMAT_R8G8B8A8_UNORM&&(sampler.min_filter==VK_FILTER_LINEAR||sampler.mag_filter==VK_FILTER_LINEAR)){
   unsigned linear_ok=cached_props?cached_props->rgba8_linear_ok:0;
   if(!cached_props){
    VkFormatProperties props;vkGetPhysicalDeviceFormatProperties(c->physical,image->format,&props);
    linear_ok=(props.optimalTilingFeatures&VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT)!=0;
   }
   if(!linear_ok)return request_refuse(c,q,"linear sampling unsupported for image format");
  }
 }
 if(q->vertex_layout==SSX3_VK_VERTEX_PRETRANSFORMED)for(uint32_t i=0;i<q->vertex_count;i++){
  const float*v=(const float*)q->vertices+(color_material(q)?16u:12u)*i;
  for(unsigned j=4;j<8;j++)if(v[j]<0||v[j]>1){char detail[128];snprintf(detail,sizeof detail,"pretransformed primary vertex=%u component=%u value=%a",i,j,(double)v[j]);return request_refuse(c,q,detail);}
  if(color_material(q)){for(unsigned j=12;j<16;j++)if(v[j]<0||v[j]>1){char detail[128];snprintf(detail,sizeof detail,"pretransformed secondary vertex=%u component=%u value=%a",i,j,(double)v[j]);return request_refuse(c,q,detail);}}
  else if(v[11]!=1.0f){char detail[128];snprintf(detail,sizeof detail,"pretransformed texture W vertex=%u component=11 value=%a",i,(double)v[11]);return request_refuse(c,q,detail);}
 }
 struct ssx3_vk_runtime_draw*d;
 if(prealloc_draw){d=prealloc_draw;d->from_batch_struct_pool=1;}
 else{d=calloc(1,sizeof *d);if(!d)return SSX3_VK_NOMEM;}
 d->sample_mask=sample_mask;
 d->slot=out;d->context=c;d->cookie=c->owner_cookie;d->target=*t;d->request=*q;d->request.vertices=NULL;d->request.indices=NULL;d->request.glyph_uniforms=NULL;d->request.sphere_uniforms=NULL;d->request.grid_uniforms=NULL;d->request.mesh_uniforms=NULL;d->request.mesh_secondary_uniforms=NULL;d->request.patch_uniforms=NULL;d->request.particle_track_uniforms=NULL;d->request.weather_uniforms=NULL;d->request.particle_color_uniforms=NULL;d->request.wrapped_point_uniforms=NULL;d->request.animated_point_uniforms=NULL;d->request.mesh_strip_uniforms=NULL;d->request.indexed_strip_uniforms=NULL;d->request.shader_viewport=NULL;*out=d;
 enum ssx3_vk_status st;
 if(!recording_tail){st=ssx3_vk_child_open(c);if(st)return st;d->registered=1;}
 st=pipeline_cache_get(c,cache_slot,&d->cache);if(st)return st;
 if(q->measure_visibility||(q->scenery_id&&q->vertex_layout==SSX3_VK_VERTEX_PATCH&&c->profiling_enabled&&
    use_batch_pool&&d->cache&&!recording_tail&&c->enabled_features.occlusionQueryPrecise)){
  VkQueryPoolCreateInfo query={.sType=VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
   .queryType=VK_QUERY_TYPE_OCCLUSION,.queryCount=1};
  if(use_batch_pool&&d->cache){
   if(d->cache->batch_query_count>=SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT)return SSX3_VK_LIMIT;
   query.queryCount=SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT;
   if(!d->cache->batch_queries)NEW_VK(VkQueryPool,d->cache->batch_queries,vkCreateQueryPool(c->device,&query,NULL,&made),"batch visibility queries");
   d->visibility_pool=d->cache->batch_queries;d->pooled_visibility=1;d->visibility_index=d->cache->batch_query_count;
  }else NEW_VK(VkQueryPool,d->visibility_pool,vkCreateQueryPool(c->device,&query,NULL,&made),"runtime visibility query");
 }
 size_t stride=ssx3_vk_runtime_vertex_stride(q);
 size_t bytes=(size_t)q->vertex_count*stride;
 d->vertex_bytes=bytes;
 if(use_batch_pool&&d->cache&&d->cache->batch_geom_arena.mapped){
  st=upload_geometry(c,d->cache,q->vertices,bytes,stride,&d->vertex_offset,&d->vertex_from_arena,recording_tail);if(st)return st;
  if(d->vertex_from_arena){d->vertex_buffer=&d->cache->batch_geom_arena;d->first_vertex=(uint32_t)(d->vertex_offset/stride);}
 }
 if(!d->vertex_from_arena){
   if(recording_tail)return SSX3_VK_BUSY;
  if(use_batch_pool&&c->geometry_arena_fallbacks<UINT64_MAX)c->geometry_arena_fallbacks++;
  d->vertex_buffer=&d->vertices;
  if(d->cache&&bytes<=VERTEX_POOL_MAX_BUFFER){
   struct vertex_pool_slot *empty=NULL,*chosen=NULL,*grow=NULL;
   for(unsigned i=0;i<VERTEX_POOL_LIMIT;i++){struct vertex_pool_slot *v=&d->cache->vertex_slots[i];
    if(v->leased)continue;
    if(v->ready&&v->buffer.size>=bytes){if(!chosen||v->buffer.size<chosen->buffer.size)chosen=v;}
    else if(v->ready&&v->buffer.size<bytes){if(!grow||v->buffer.size>grow->buffer.size)grow=v;}
    else if(!v->ready&&!v->buffer.original_self&&!empty)empty=v;
   }
   if(!chosen)chosen=empty?empty:grow;
   if(chosen){chosen->leased=1;d->vertex_slot=chosen;d->vertex_buffer=&chosen->buffer;
    if(chosen==grow){chosen->ready=0;st=ssx3_vk_buffer_close(c,d->vertex_buffer);if(st)return st;}
   }
  }
  if(!d->vertex_slot||!d->vertex_slot->ready){
   st=ssx3_vk_buffer_open(c,d->vertex_buffer,bytes,VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
    VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);if(st)return st;
   if(d->vertex_slot)d->vertex_slot->ready=1;
  }
  st=ssx3_vk_buffer_write(c,d->vertex_buffer,d->vertex_offset,q->vertices,bytes);if(st)return st;
 }
 if(q->index_count){
  size_t index_bytes=(size_t)q->index_count*sizeof(uint16_t);
  d->index_bytes=index_bytes;
  if(use_batch_pool&&d->cache&&d->cache->batch_geom_arena.mapped){
   st=upload_geometry(c,d->cache,q->indices,index_bytes,4,&d->index_offset,&d->index_from_arena,recording_tail);if(st)return st;
   if(d->index_from_arena)d->index_buffer=&d->cache->batch_geom_arena;
  }
  if(!d->index_from_arena){
   if(recording_tail)return SSX3_VK_BUSY;
   if(use_batch_pool&&c->geometry_arena_fallbacks<UINT64_MAX)c->geometry_arena_fallbacks++;
   d->index_buffer=&d->indices;
   if(d->cache&&index_bytes<=VERTEX_POOL_MAX_BUFFER){
    struct vertex_pool_slot *empty=NULL,*chosen=NULL,*grow=NULL;
    for(unsigned i=0;i<VERTEX_POOL_LIMIT;i++){
     struct vertex_pool_slot *v=&d->cache->index_slots[i];if(v->leased)continue;
     if(v->ready&&v->buffer.size>=index_bytes){if(!chosen||v->buffer.size<chosen->buffer.size)chosen=v;}
     else if(v->ready&&v->buffer.size<index_bytes){if(!grow||v->buffer.size>grow->buffer.size)grow=v;}
     else if(!v->ready&&!v->buffer.original_self&&!empty)empty=v;
    }
    if(!chosen)chosen=empty?empty:grow;
    if(chosen){chosen->leased=1;d->index_slot=chosen;d->index_buffer=&chosen->buffer;
     if(chosen==grow){chosen->ready=0;st=ssx3_vk_buffer_close(c,d->index_buffer);if(st)return st;}
    }
   }
   if(!d->index_slot||!d->index_slot->ready){
    st=ssx3_vk_buffer_open(c,d->index_buffer,index_bytes,VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
     VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);if(st)return st;
    if(d->index_slot)d->index_slot->ready=1;
   }
   st=ssx3_vk_buffer_write(c,d->index_buffer,d->index_offset,q->indices,index_bytes);if(st)return st;
  }
 }
 {
  struct native_uniform_block snapshot={.target_extent={(float)(q->logical_width?q->logical_width:q->width),(float)(q->logical_height?q->logical_height:q->height),q->logical_width?((uint64_t)q->width*q->logical_height==(uint64_t)q->height*q->logical_width?(float)q->width/(float)q->logical_width:(float)q->height/(float)q->logical_height):1.0f,q->canvas_x_scale?q->canvas_x_scale:q->projection_x_scale?q->projection_x_scale:1.0f},
   .alpha_test={q->alpha_test,(uint32_t)q->alpha_compare,q->alpha_reference,0},
   .fog_parameters={q->fog_bias,q->fog_slope,0,0},.fog_control={q->fog_enabled,(uint32_t)q->fog_curve,0,0}};
  memcpy(snapshot.fog_color,q->fog_color,sizeof snapshot.fog_color);
  if(q->vertex_layout==SSX3_VK_VERTEX_GLYPH||q->vertex_layout==SSX3_VK_VERTEX_BILLBOARD)snapshot.transform.glyph=*q->glyph_uniforms;
  else if(q->vertex_layout==SSX3_VK_VERTEX_SPHERE)snapshot.transform.sphere=*q->sphere_uniforms;
  else if(grid_layout(q->vertex_layout))snapshot.transform.grid=*q->grid_uniforms;
  else if(q->vertex_layout==SSX3_VK_VERTEX_MESH_STRIP||q->vertex_layout==SSX3_VK_VERTEX_INDEXED_STRIP||q->vertex_layout==SSX3_VK_VERTEX_PATCH){
   memcpy(snapshot.transform.glyph.viewport_scale,q->shader_viewport->scale,sizeof q->shader_viewport->scale);
   memcpy(snapshot.transform.glyph.viewport_bias,q->shader_viewport->bias,sizeof q->shader_viewport->bias);
  }
  if(sample_mask){
   unsigned first=0;while(!(sample_mask&(1u<<first)))++first;
   const struct ssx3_vk_image *image=sample_image(t,first);
   snapshot.texture_extent[0]=(float)image->width;snapshot.texture_extent[1]=(float)image->height;
  }
  int reuse=use_batch_pool&&d->cache&&d->cache->batch_uniform_valid&&
   !memcmp(&snapshot,&d->cache->batch_uniform_snapshot,sizeof snapshot);
  if(reuse){
   d->uniform_buffer=&d->cache->batch_uniform_arena;d->uniform_offset=d->cache->batch_uniform_offset;d->uniform_from_arena=1;
   if(c->profile_lighting){d->cache->uniform_hits++;d->cache->uniform_bytes_saved+=sizeof snapshot;}
  }else if(use_batch_pool&&d->cache&&d->cache->batch_uniform_arena.mapped){
   VkDeviceSize ualign=c->properties.limits.minUniformBufferOffsetAlignment;if(ualign<16u)ualign=16u;
   VkDeviceSize uoff=align_up_vk(d->cache->batch_uniform_used,ualign);
   if(sizeof snapshot<=d->cache->batch_uniform_arena.size&&uoff<=d->cache->batch_uniform_arena.size-sizeof snapshot){
    d->uniform_buffer=&d->cache->batch_uniform_arena;d->uniform_offset=uoff;d->uniform_from_arena=1;
    d->cache->batch_uniform_used=uoff+sizeof snapshot;
   }else d->cache->batch_uniform_grow=1;
  }
  if(!d->uniform_from_arena){
   if(recording_tail)return SSX3_VK_BUSY;
   if(use_batch_pool&&c->uniform_arena_fallbacks<UINT64_MAX)c->uniform_arena_fallbacks++;
   d->uniform_buffer=&d->uniforms;
   if(d->cache)for(unsigned i=0;i<VERTEX_POOL_LIMIT;i++){
    struct vertex_pool_slot*v=&d->cache->uniform_slots[i];
    if(!v->leased){v->leased=1;d->uniform_slot=v;d->uniform_buffer=&v->buffer;break;}
   }
   if(!d->uniform_slot||!d->uniform_slot->ready){
    st=ssx3_vk_buffer_open(c,d->uniform_buffer,sizeof snapshot,VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
     VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);if(st)return st;
    if(d->uniform_slot)d->uniform_slot->ready=1;
   }
  }
  if(!reuse){
   d->uniform_bytes=sizeof snapshot;
   st=draw_write(c,d->uniform_buffer,d->uniform_offset,&snapshot,sizeof snapshot,recording_tail);if(st)return st;
   if(d->uniform_from_arena){
    memcpy(&d->cache->batch_uniform_snapshot,&snapshot,sizeof snapshot);
    d->cache->batch_uniform_offset=d->uniform_offset;d->cache->batch_uniform_valid=1;
   }
  }
 }
 if(semantic_uniform_size(q)){
  size_t size=semantic_uniform_size(q);
  const void *data=semantic_uniform_data(q);
  struct batch_semantic_snapshot *slot=NULL;
  int arena=use_batch_pool&&d->cache&&d->cache->batch_uniform_arena.mapped;
  if(arena&&size<=sizeof slot->bytes)slot=&d->cache->batch_semantics[(unsigned)q->vertex_layout%4u];
  int reuse=slot&&slot->size==size&&!memcmp(slot->bytes,data,size);
  if(reuse){
   d->semantic_buffer=&d->cache->batch_uniform_arena;d->semantic_offset=slot->offset;d->semantic_from_arena=1;
   d->cache->semantic_hits++;d->cache->semantic_bytes_saved+=size;
  }else if(arena){
   VkDeviceSize ualign=c->properties.limits.minUniformBufferOffsetAlignment;if(ualign<16u)ualign=16u;
   VkDeviceSize soff=align_up_vk(d->cache->batch_uniform_used,ualign);
   if(size<=d->cache->batch_uniform_arena.size&&soff<=d->cache->batch_uniform_arena.size-size){
    d->semantic_buffer=&d->cache->batch_uniform_arena;d->semantic_offset=soff;d->semantic_from_arena=1;
    d->cache->batch_uniform_used=soff+size;
   }else d->cache->batch_uniform_grow=1;
  }
  if(!d->semantic_from_arena){
   if(recording_tail)return SSX3_VK_BUSY;
   if(use_batch_pool&&c->uniform_arena_fallbacks<UINT64_MAX)c->uniform_arena_fallbacks++;
   d->semantic_buffer=&d->semantic_uniforms;
   if(d->cache)for(unsigned i=0;i<VERTEX_POOL_LIMIT;i++){
    struct vertex_pool_slot*v=&d->cache->semantic_slots[i];
    if(!v->leased){v->leased=1;d->semantic_slot=v;d->semantic_buffer=&v->buffer;break;}
   }
   if(d->semantic_slot&&d->semantic_slot->ready&&d->semantic_buffer->size<size){
    d->semantic_slot->ready=0;st=ssx3_vk_buffer_close(c,d->semantic_buffer);if(st)return st;
   }
   if(!d->semantic_slot||!d->semantic_slot->ready){
    st=ssx3_vk_buffer_open(c,d->semantic_buffer,size,VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
     VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);if(st)return st;
    if(d->semantic_slot)d->semantic_slot->ready=1;
   }
  }
  if(!reuse){
   d->semantic_bytes=size;
   st=draw_write(c,d->semantic_buffer,d->semantic_offset,data,size,recording_tail);if(st)return st;
   if(slot&&d->semantic_from_arena){
    memcpy(slot->bytes,data,size);slot->offset=d->semantic_offset;slot->size=size;
   }
  }
  if(c->profile_lighting&&use_batch_pool&&d->cache&&q->vertex_layout==SSX3_VK_VERTEX_PATCH&&q->patch_uniforms){
   if(!d->cache->patch_lighting){
    d->cache->patch_lighting=calloc(1,sizeof *d->cache->patch_lighting);
    if(d->cache->patch_lighting)d->cache->patch_lighting->stamp=1;
   }
   struct patch_lighting_table *lt=d->cache->patch_lighting;
   if(lt){
    const unsigned char *bytes=(const unsigned char *)q->patch_uniforms->lighting_constant;
    uint64_t h=UINT64_C(14695981039346656037);
    for(unsigned i=0;i<PATCH_LIGHTING_BYTES;i++){h^=bytes[i];h*=UINT64_C(1099511628211);}
    ++d->cache->patch_lighting_draws;
    if(lt->last_valid&&!memcmp(lt->last,bytes,PATCH_LIGHTING_BYTES)){
     ++d->cache->patch_lighting_same_prev;
     if(!reuse)++d->cache->patch_lighting_same_prev_diff_xform;
    }
    memcpy(lt->last,bytes,PATCH_LIGHTING_BYTES);lt->last_valid=1;
    unsigned pos=(unsigned)h&(PATCH_LIGHTING_SLOTS-1u);
    int found=0;
    while(lt->slots[pos].stamp==lt->stamp){
     if(lt->slots[pos].hash==h&&!memcmp(lt->unique[lt->slots[pos].index],bytes,PATCH_LIGHTING_BYTES)){found=1;break;}
     pos=(pos+1u)&(PATCH_LIGHTING_SLOTS-1u);
    }
    if(found){
     ++d->cache->patch_lighting_repeat;
     if(!reuse)++d->cache->patch_lighting_repeat_diff_xform;
    }else if(lt->count<SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT){
     memcpy(lt->unique[lt->count],bytes,PATCH_LIGHTING_BYTES);
     lt->slots[pos].stamp=lt->stamp;lt->slots[pos].index=lt->count;lt->slots[pos].hash=h;
     ++lt->count;++d->cache->patch_lighting_unique_total;
    }
   }
  }
 }
 if(q->source_readback){
  d->capture_setup_failed=1;
  if(q->source_readback!=1||!d->target.depth||!(d->target.color->usage&VK_IMAGE_USAGE_TRANSFER_SRC_BIT)||
     !(d->target.depth->usage&VK_IMAGE_USAGE_TRANSFER_SRC_BIT)||
     d->target.depth->depth_encoding!=SSX3_VK_DEPTH_LOGICAL_D24S8_FROM_F32)return SSX3_VK_PROFILE;
  size_t pixels=(size_t)q->width*q->height;
  if(pixels>SIZE_MAX/9u)return SSX3_VK_LIMIT;
  d->readback_bytes=pixels*4u;d->readback_copy=malloc(pixels*9u);if(!d->readback_copy)return SSX3_VK_NOMEM;
  st=ssx3_vk_buffer_open(c,&d->readback,pixels*9u,VK_BUFFER_USAGE_TRANSFER_DST_BIT,
   VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT|VK_MEMORY_PROPERTY_HOST_CACHED_BIT);if(st)return st;
  d->capture_setup_failed=0;
 }
 if(shared_fb!=VK_NULL_HANDLE){d->framebuffer=shared_fb;d->borrowed_framebuffer=1;}
 if(d->uniform_offset>UINT32_MAX||d->semantic_offset>UINT32_MAX)return SSX3_VK_LIMIT;
 st=create_objects(c,d,use_batch_pool,d->target.depth!=NULL,d->target.color->samples,0);if(st)return st;
 return SSX3_VK_OK;
}
static enum ssx3_vk_status runtime_draw_begin(struct ssx3_vk_context*c,struct ssx3_vk_runtime_pipeline_cache**cache,
 struct ssx3_vk_runtime_draw**out,const struct ssx3_vk_runtime_draw_target*t,const struct ssx3_vk_runtime_draw_request*q){
 if(q&&q->defer_submit)return SSX3_VK_PROFILE;
 enum ssx3_vk_status st=runtime_draw_prepare(c,cache,out,t,q,VK_NULL_HANDLE,NULL,0,0);
 return st?st:record_draw(c,*out);
}
enum ssx3_vk_status ssx3_vk_runtime_draw_begin(struct ssx3_vk_context*c,struct ssx3_vk_runtime_draw**out,
 const struct ssx3_vk_runtime_draw_target*t,const struct ssx3_vk_runtime_draw_request*q){
 return runtime_draw_begin(c,NULL,out,t,q);
}
enum ssx3_vk_status ssx3_vk_runtime_draw_begin_cached(struct ssx3_vk_context*c,
 struct ssx3_vk_runtime_pipeline_cache**cache,struct ssx3_vk_runtime_draw**out,
 const struct ssx3_vk_runtime_draw_target*t,const struct ssx3_vk_runtime_draw_request*q){
 if(!cache)return SSX3_VK_ARGUMENT;return runtime_draw_begin(c,cache,out,t,q);
}
enum ssx3_vk_status ssx3_vk_runtime_draw_resume(struct ssx3_vk_context*c,struct ssx3_vk_runtime_draw*d){
 if(!vk_owner(c,d))return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 if(d->complete)return SSX3_VK_OK;
 if(c->device_lost)return SSX3_VK_DEVICE_LOST;
 return wait_draw(c,d);
}
static enum ssx3_vk_status draw_visibility(struct ssx3_vk_context*c,
 struct ssx3_vk_runtime_draw*d,uint64_t *samples,unsigned *available,unsigned profile){
 if(!samples||!available)return SSX3_VK_ARGUMENT;
 *available=0;
 if(!vk_owner(c,d))return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 if(!d->visibility_pool||(!profile&&!d->request.measure_visibility))return SSX3_VK_OK;
 if(c->device_lost)return SSX3_VK_DEVICE_LOST;
 if(!d->complete)return SSX3_VK_NOT_READY;
 if(d->pooled_visibility){
  struct ssx3_vk_runtime_pipeline_cache *p=d->cache;
  if(!p||!p->batch_pool_owner||d->visibility_index>=p->batch_query_count||p->batch_queries!=d->visibility_pool)return SSX3_VK_ARGUMENT;
  if(!p->batch_results_valid){
   VkResult result=vkGetQueryPoolResults(c->device,p->batch_queries,0,p->batch_query_count,
    p->batch_query_count*sizeof p->batch_results[0],p->batch_results,sizeof p->batch_results[0],VK_QUERY_RESULT_64_BIT);
   if(result==VK_NOT_READY)return SSX3_VK_NOT_READY;
   enum ssx3_vk_status status=native(c,result,"batch visibility results");if(status)return status;
   p->batch_results_valid=1;
  }
  *samples=p->batch_results[d->visibility_index];*available=1;return SSX3_VK_OK;
 }
 uint64_t actual=0;
 VkResult result=vkGetQueryPoolResults(c->device,d->visibility_pool,0,1,
  sizeof actual,&actual,sizeof actual,VK_QUERY_RESULT_64_BIT);
 if(result==VK_NOT_READY)return SSX3_VK_NOT_READY;
 enum ssx3_vk_status status=native(c,result,"runtime visibility result");
 if(status)return status;
 *samples=actual;*available=1;return SSX3_VK_OK;
}
static enum ssx3_vk_status draw_readback_refuse(struct ssx3_vk_context*c,enum ssx3_vk_status status,const char*detail){
 if(c&&!c->error.status){c->error.status=status;c->error.result=VK_SUCCESS;c->error.has_result=0;
  snprintf(c->error.operation,sizeof c->error.operation,"images_readback");
  snprintf(c->error.detail,sizeof c->error.detail,"%s",detail);}
 return status;
}
enum ssx3_vk_status ssx3_vk_runtime_draw_readback(struct ssx3_vk_context*c,struct ssx3_vk_runtime_draw*d,void*rgba,void*depth,size_t bytes){
 if(!vk_owner(c,d)||!d->complete||!d->request.source_readback||!rgba||!depth||bytes!=d->readback_bytes||
    (uintptr_t)rgba>UINTPTR_MAX-bytes||(uintptr_t)depth>UINTPTR_MAX-bytes||
    ((uintptr_t)rgba<(uintptr_t)depth+bytes&&(uintptr_t)depth<(uintptr_t)rgba+bytes))return SSX3_VK_ARGUMENT;
 int nearest=fegetround()==FE_TONEAREST;
#if defined(__x86_64__) || defined(__i386__)
 nearest=nearest&&((_mm_getcsr()&_MM_ROUND_MASK)==_MM_ROUND_NEAREST);
#endif
 if(!nearest)return draw_readback_refuse(c,SSX3_VK_PROFILE,"FE/MXCSR rounding must be nearest");
 size_t pixels=bytes/4,total=bytes*2+pixels;
 enum ssx3_vk_status st=ssx3_vk_buffer_read(c,&d->readback,0,d->readback_copy,total);if(st)return st;
 for(size_t p=0;p<pixels;p++){float v;memcpy(&v,d->readback_copy+bytes+p*4,4);
  if(!isfinite(v)||v<0||v>1)return draw_readback_refuse(c,SSX3_VK_PIXELS,"actual copied depth nonfinite/outside0..1");
 }
 nearest=fegetround()==FE_TONEAREST;
#if defined(__x86_64__) || defined(__i386__)
 nearest=nearest&&((_mm_getcsr()&_MM_ROUND_MASK)==_MM_ROUND_NEAREST);
#endif
 if(!nearest)return draw_readback_refuse(c,SSX3_VK_PROFILE,"FE/MXCSR rounding must remain nearest");
 ssx3_gpu_depth_logical_pack(d->readback_copy+bytes,d->readback_copy+bytes*2,pixels);
 memcpy(rgba,d->readback_copy,bytes);memcpy(depth,d->readback_copy+bytes,bytes);return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_runtime_draw_visibility(struct ssx3_vk_context*c,
 struct ssx3_vk_runtime_draw*d,uint64_t *samples,unsigned *available)
{
 return draw_visibility(c,d,samples,available,0);
}
enum ssx3_vk_status ssx3_vk_runtime_draw_close(struct ssx3_vk_context*c,struct ssx3_vk_runtime_draw**slot){
 if(!c||!slot)return SSX3_VK_ARGUMENT;if(!*slot)return SSX3_VK_OK;
 struct ssx3_vk_runtime_draw*d=*slot;if(!vk_owner(c,d)||d->slot!=slot)return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 if(!d->active&&!c->device_lost&&c->command_state!=SSX3_VK_IDLE)return SSX3_VK_BUSY;
 if(c->submission_in_use&&!(d->active&&d->attempt&&d->attempt==c->attempted))return SSX3_VK_BUSY;
 enum ssx3_vk_status st=ssx3_vk_retire_for_cleanup(c);if(st)return st;
 if(d->active&&!c->device_lost){st=ssx3_vk_command_discard(c);if(st)return st;}d->active=0;
 if(d->visibility_pool){
  if(!d->pooled_visibility)vkDestroyQueryPool(c->device,d->visibility_pool,NULL);
  d->visibility_pool=VK_NULL_HANDLE;
 }
 if(d->fb_slot){
  if(!d->fb_slot->refs||d->fb_slot->fb!=d->framebuffer)return SSX3_VK_ARGUMENT;
  --d->fb_slot->refs;d->fb_slot=NULL;d->framebuffer=VK_NULL_HANDLE;d->borrowed_framebuffer=0;
 }else if(d->framebuffer){if(!d->borrowed_framebuffer)vkDestroyFramebuffer(c->device,d->framebuffer,NULL);d->framebuffer=VK_NULL_HANDLE;d->borrowed_framebuffer=0;}
 if(d->from_batch_descriptor_pool){
  d->from_batch_descriptor_pool=0;d->descriptor_pool=VK_NULL_HANDLE;d->descriptor=VK_NULL_HANDLE;
 }else if(d->descriptor_slot){
  if(!d->descriptor_slot->leased||d->descriptor_slot->pool!=d->descriptor_pool)return SSX3_VK_ARGUMENT;
  if(d->descriptor_pool){
   if(c->device_lost){vkDestroyDescriptorPool(c->device,d->descriptor_pool,NULL);d->descriptor_slot->pool=VK_NULL_HANDLE;}
   else{st=native(c,vkResetDescriptorPool(c->device,d->descriptor_pool,0),"runtime draw descriptor reset");if(st)return st;}
  }
  d->descriptor_slot->leased=0;d->descriptor_slot=NULL;d->descriptor_pool=VK_NULL_HANDLE;d->descriptor=VK_NULL_HANDLE;
 }else if(d->descriptor_pool){vkDestroyDescriptorPool(c->device,d->descriptor_pool,NULL);d->descriptor_pool=VK_NULL_HANDLE;}
 if(!d->entry&&d->pipeline){vkDestroyPipeline(c->device,d->pipeline,NULL);d->pipeline=VK_NULL_HANDLE;}
 if(d->vs){if(!d->borrowed_vertex_program)vkDestroyShaderModule(c->device,d->vs,NULL);d->vs=VK_NULL_HANDLE;}if(d->fs){if(!d->borrowed_fragment_program)vkDestroyShaderModule(c->device,d->fs,NULL);d->fs=VK_NULL_HANDLE;}
 for(unsigned i=0;i<3;i++){
  if(d->sampler_slots[i]){if(!d->sampler_slots[i]->refs||d->sampler_slots[i]->sampler!=d->samplers[i])return SSX3_VK_ARGUMENT;
   --d->sampler_slots[i]->refs;d->sampler_slots[i]=NULL;d->samplers[i]=VK_NULL_HANDLE;
  }else if(d->samplers[i]){vkDestroySampler(c->device,d->samplers[i],NULL);d->samplers[i]=VK_NULL_HANDLE;}
 }

 if(d->readback.original_self){st=ssx3_vk_buffer_close(c,&d->readback);if(st)return st;}
 if(d->vertex_from_arena){d->vertex_from_arena=0;d->vertex_buffer=NULL;}
 else if(d->vertex_slot){
  if(!d->vertex_slot->leased)return SSX3_VK_ARGUMENT;
  if(!d->vertex_slot->ready){st=ssx3_vk_buffer_close(c,&d->vertex_slot->buffer);if(st)return st;}
  d->vertex_slot->leased=0;d->vertex_slot=NULL;d->vertex_buffer=NULL;
 }else if(d->vertices.original_self){st=ssx3_vk_buffer_close(c,&d->vertices);if(st)return st;}
 if(d->uniform_from_arena){d->uniform_from_arena=0;d->uniform_buffer=NULL;}
 else if(d->uniform_slot){
  if(!d->uniform_slot->leased)return SSX3_VK_ARGUMENT;
  if(!d->uniform_slot->ready){st=ssx3_vk_buffer_close(c,&d->uniform_slot->buffer);if(st)return st;}
  d->uniform_slot->leased=0;d->uniform_slot=NULL;d->uniform_buffer=NULL;
 }else if(d->uniforms.original_self){st=ssx3_vk_buffer_close(c,&d->uniforms);if(st)return st;}
 if(d->semantic_from_arena){d->semantic_from_arena=0;d->semantic_buffer=NULL;}
 else if(d->semantic_slot){
  if(!d->semantic_slot->leased)return SSX3_VK_ARGUMENT;
  if(!d->semantic_slot->ready){st=ssx3_vk_buffer_close(c,&d->semantic_slot->buffer);if(st)return st;}
  d->semantic_slot->leased=0;d->semantic_slot=NULL;d->semantic_buffer=NULL;
 }else if(d->semantic_uniforms.original_self){st=ssx3_vk_buffer_close(c,&d->semantic_uniforms);if(st)return st;}
 if(d->index_from_arena){d->index_from_arena=0;d->index_buffer=NULL;}
 else if(d->index_slot){
  if(!d->index_slot->leased)return SSX3_VK_ARGUMENT;
  if(!d->index_slot->ready){st=ssx3_vk_buffer_close(c,&d->index_slot->buffer);if(st)return st;}
  d->index_slot->leased=0;d->index_slot=NULL;d->index_buffer=NULL;
 }else if(d->indices.original_self){st=ssx3_vk_buffer_close(c,&d->indices);if(st)return st;}
 free(d->readback_copy);d->readback_copy=NULL;
 if(!d->entry&&d->layout){vkDestroyPipelineLayout(c->device,d->layout,NULL);d->layout=VK_NULL_HANDLE;}
 if(!d->entry&&d->descriptor_layout){vkDestroyDescriptorSetLayout(c->device,d->descriptor_layout,NULL);d->descriptor_layout=VK_NULL_HANDLE;}
 if(!d->entry&&!d->borrowed_pass&&d->pass){vkDestroyRenderPass(c->device,d->pass,NULL);d->pass=VK_NULL_HANDLE;}
 if(d->registered){st=ssx3_vk_child_close(c);if(st)return st;d->registered=0;}
 if(d->entry){if(!d->entry->refs)return SSX3_VK_ARGUMENT;--d->entry->refs;d->entry=NULL;}
 if(d->from_batch_struct_pool){memset(d,0,offsetof(struct ssx3_vk_runtime_draw,request));}else{free(d);}
 *slot=NULL;return SSX3_VK_OK;
}

int ssx3_vk_runtime_draw_capture_setup_failed(const struct ssx3_vk_runtime_draw*d){return d&&d->capture_setup_failed&&!d->attempt;}

void ssx3_vk_runtime_draw_info(const struct ssx3_vk_runtime_draw*d,uint64_t*attempt,uint64_t*submission,size_t*bytes,unsigned*framebuffers){
 if(attempt)*attempt=d?d->attempt:0;if(submission)*submission=d?d->submission:0;
 if(bytes)*bytes=d?
  (d->vertex_from_arena?d->vertex_bytes:(size_t)(d->vertex_buffer?d->vertex_buffer->allocation_size:d->vertices.allocation_size))+
  (size_t)d->readback.allocation_size+
  (d->uniform_from_arena?d->uniform_bytes:(size_t)(d->uniform_buffer?d->uniform_buffer->allocation_size:d->uniforms.allocation_size))+
  (d->index_from_arena?d->index_bytes:(size_t)(d->index_buffer?d->index_buffer->allocation_size:d->indices.allocation_size))+
  (d->semantic_from_arena?d->semantic_bytes:(size_t)(d->semantic_buffer?d->semantic_buffer->allocation_size:d->semantic_uniforms.allocation_size)):0;
 if(framebuffers)*framebuffers=d&&d->framebuffer?1:0;
}

/* A batch owns stable draw slots; Source/texture owners must retain the
 * exact images until retirement. No prepared draw is called GPU-complete. */
struct shadow_pass {
 struct ssx3_vk_image *color;
 VkImage image;
 VkImageView view;
 VkClearColorValue clear;
 unsigned first;
};
struct batch_lighting_snapshot {
 uint64_t desc_alloc,desc_reuse,desc_shared,desc_adjacent;
 uint64_t uniform_hits,uniform_bytes_saved;
 uint64_t semantic_hits,semantic_bytes_saved;
 uint64_t patch_draws,patch_unique,patch_repeat,patch_repeat_diff,patch_same_prev,patch_same_prev_diff;
};
struct ssx3_vk_runtime_draw_batch {
 struct ssx3_vk_runtime_draw_batch **slot;
 struct ssx3_vk_context *context;uintptr_t cookie;
 struct ssx3_vk_runtime_pipeline_cache **cache_slot;
 struct ssx3_vk_runtime_pipeline_cache *cache;
 struct ssx3_vk_runtime_draw_target target;
 VkImage color_image,depth_image,texture_images[3];
 VkImageView color_view,depth_view,texture_views[3];
 struct ssx3_vk_runtime_draw *draw[SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT];
 struct batch_samples *samples;
 VkQueryPool stat_queries;
 struct fragment_stat_range *stat_ranges;
 unsigned count,registered,state,command_owned,texture_used,owns_batch_pool;
 unsigned clear_color,shadow_count,scene_first,tail_count,tail_ready,tail_active,tail_fault;
 unsigned stamps,tail_stamps,scenery;
 unsigned stat_active,stat_skipped_secondary,stat_count,stat_total_ranges,stat_truncated_draws,light_end_captured;
 unsigned last_stat_ranges,last_stat_total_ranges,last_stat_truncated_draws,last_stat_missing,last_stat_skipped_secondary;
 uint64_t last_stat_invocations;
 struct batch_lighting_snapshot light_start,light_end,tail_light_start;
 struct shadow_pass shadows[SSX3_VK_SHADOW_PASS_LIMIT];
 VkClearColorValue clear_value;
 uint64_t attempt,submission;
};
enum { BATCH_PREPARED=0,BATCH_RECORDED=1,BATCH_SUBMITTED=2,BATCH_COMPLETE=3,BATCH_FAULT=4 };
static int batch_owner(struct ssx3_vk_context*c,struct ssx3_vk_runtime_draw_batch*b){
 return c&&c->original_self==c&&b&&b->slot&&*b->slot==b&&b->context==c&&b->cookie==c->owner_cookie;
}
static int batch_images(const struct ssx3_vk_runtime_draw_batch*b){
 if(!b->target.color||b->target.color->image!=b->color_image||color_view(&b->target)!=b->color_view||
  (b->target.depth&&(b->target.depth->image!=b->depth_image||b->target.depth->view!=b->depth_view)))return 0;
 for(unsigned i=0;i<3;i++){
  struct ssx3_vk_image *image=sample_image(&b->target,i);
  if(image&&(image->image!=b->texture_images[i]||image->view!=b->texture_views[i]))return 0;
 }
 return 1;
}
static enum ssx3_vk_status collect_batch_samples(struct ssx3_vk_context *c,struct ssx3_vk_runtime_draw_batch *b){
 if(!b->texture_used)return SSX3_VK_OK;
 struct batch_samples **store=b->owns_batch_pool?&b->cache->batch_samples:&b->samples;
 if(!*store)*store=calloc(1,sizeof **store);
 if(!*store)return SSX3_VK_NOMEM;
 struct batch_samples *s=*store;b->samples=s;
 s->count=0;
 if(!++s->stamp){memset(s->slots,0,sizeof s->slots);s->stamp=1;}
 for(unsigned i=b->scene_first;i<b->count;i++){
  const struct ssx3_vk_runtime_draw *d=b->draw[i];
  for(unsigned j=0;j<3;j++)if(d->sample_mask&(1u<<j)){
   struct ssx3_vk_image *image=sample_image(&d->target,j);
   if(!image||image->image_id!=d->sample_ids[j]||image->view!=d->sample_views[j])
    return profile_refuse(c,"batch sampled image no longer valid at submission");
   uint64_t h=(uint64_t)(uintptr_t)image;h^=h>>16;h*=UINT64_C(0x9e3779b97f4a7c15);h^=h>>32;
   unsigned slot=(unsigned)h&(BATCH_SEEN_IMAGE_SLOTS-1u);
   while(s->slots[slot].stamp==s->stamp&&s->images[s->slots[slot].index]!=image)
    slot=(slot+1u)&(BATCH_SEEN_IMAGE_SLOTS-1u);
   if(s->slots[slot].stamp==s->stamp)continue;
   if(!image_valid(c,image,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_USAGE_SAMPLED_BIT))
    return profile_refuse(c,"batch sampled image no longer valid at submission");
   s->slots[slot].stamp=s->stamp;s->slots[slot].index=s->count;
   s->images[s->count++]=image;
  }
 }
 return SSX3_VK_OK;
}
static void batch_sampled_layouts(struct ssx3_vk_runtime_draw_batch*b,unsigned known){
 const struct batch_samples *s=b->samples;
 if(!s)return;
 for(unsigned i=0;i<s->count;i++){
  struct ssx3_vk_image *image=s->images[i];
  if(known)image->layout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
  image->layout_known=known;
 }
}

static struct batch_lighting_snapshot capture_lighting_snapshot(const struct ssx3_vk_runtime_pipeline_cache *p)
{
 struct batch_lighting_snapshot s={0};
 if(!p)return s;
 s.desc_alloc=p->descriptor_allocations;
 s.desc_reuse=p->descriptor_reuses;
 s.desc_shared=p->descriptor_hits;
 s.desc_adjacent=p->adjacent_hits;
 s.uniform_hits=p->uniform_hits;
 s.uniform_bytes_saved=p->uniform_bytes_saved;
 s.semantic_hits=p->semantic_hits;
 s.semantic_bytes_saved=p->semantic_bytes_saved;
 s.patch_draws=p->patch_lighting_draws;
 s.patch_unique=p->patch_lighting_unique_total;
 s.patch_repeat=p->patch_lighting_repeat;
 s.patch_repeat_diff=p->patch_lighting_repeat_diff_xform;
 s.patch_same_prev=p->patch_lighting_same_prev;
 s.patch_same_prev_diff=p->patch_lighting_same_prev_diff_xform;
 return s;
}
static void reset_patch_lighting_table(struct ssx3_vk_runtime_pipeline_cache *p)
{
 if(!p||!p->patch_lighting)return;
 struct patch_lighting_table *lt=p->patch_lighting;
 lt->count=0;lt->last_valid=0;
 if(!++lt->stamp){memset(lt->slots,0,sizeof lt->slots);lt->stamp=1;}
}
static void set_batch_target(struct ssx3_vk_runtime_draw_batch *b,const struct ssx3_vk_runtime_draw_target *t)
{
 b->target=*t;
 b->color_image=t->color->image;b->color_view=color_view(t);
 if(t->depth){b->depth_image=t->depth->image;b->depth_view=t->depth->view;}
 for(unsigned i=0;i<3;i++){struct ssx3_vk_image *image=sample_image(t,i);if(image){b->texture_images[i]=image->image;b->texture_views[i]=image->view;}}
}
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_open(struct ssx3_vk_context*c,
 struct ssx3_vk_runtime_pipeline_cache **cache_slot,struct ssx3_vk_runtime_draw_batch**out,const struct ssx3_vk_runtime_draw_target*t){
 if(!c||c->original_self!=c||!c->owner_cookie||!out||*out||!t||!t->color)return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 if(c->device_lost)return SSX3_VK_DEVICE_LOST;
 if(c->closing||c->command_state!=SSX3_VK_IDLE||c->submission_in_use)return SSX3_VK_BUSY;
 struct ssx3_vk_runtime_draw_batch*b=calloc(1,sizeof *b);if(!b)return SSX3_VK_NOMEM;
 enum ssx3_vk_status st=ssx3_vk_child_open(c);if(st){free(b);return st;}
 b->slot=out;b->context=c;b->cookie=c->owner_cookie;b->cache_slot=cache_slot;b->registered=1;set_batch_target(b,t);
 st=pipeline_cache_get(c,cache_slot,&b->cache);
 if(st){(void)ssx3_vk_child_close(c);free(b);return st;}
 if(b->cache&&!b->cache->batch_pool_owner){
  struct ssx3_vk_runtime_pipeline_cache *p=b->cache;
  if(!p->batch_descriptor_pool){
   VkDescriptorPoolSize ps[2]={
    {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,BATCH_DESCRIPTOR_CAPACITY*3u},
    {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,BATCH_DESCRIPTOR_CAPACITY*2u}};
   VkDescriptorPoolCreateInfo pi={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
    .maxSets=BATCH_DESCRIPTOR_CAPACITY,.poolSizeCount=2,.pPoolSizes=ps};
   VkDescriptorPool made=VK_NULL_HANDLE;
   VkResult vkr=vkCreateDescriptorPool(c->device,&pi,NULL,&made);
   if(vkr==VK_SUCCESS)p->batch_descriptor_pool=made;
  }
  if(!p->batch_draw_slots)p->batch_draw_slots=calloc(SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT,sizeof *p->batch_draw_slots);
  VkDeviceSize avail=c->memory_budget_bytes>c->memory_reserved_bytes?c->memory_budget_bytes-c->memory_reserved_bytes:0;
  if(!p->batch_geom_arena.original_self&&avail>=p->batch_geom_target_size*2u){
   st=ssx3_vk_buffer_open(c,&p->batch_geom_arena,p->batch_geom_target_size,
    VK_BUFFER_USAGE_VERTEX_BUFFER_BIT|VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
    VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
   if(st){(void)ssx3_vk_child_close(c);free(b);return st;}
   if(p->reuse_geometry&&p->batch_geom_target_size<BATCH_ARENA_MAX_BYTES){
    p->geometry=calloc(1,sizeof *p->geometry);
    p->geometry_local=!!(p->batch_geom_arena.properties&VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
   }
   avail=c->memory_budget_bytes>c->memory_reserved_bytes?c->memory_budget_bytes-c->memory_reserved_bytes:0;
  }
  if(!p->batch_uniform_arena.original_self&&avail>=p->batch_uniform_target_size*2u){
   st=ssx3_vk_buffer_open(c,&p->batch_uniform_arena,p->batch_uniform_target_size,
    VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
    VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
   if(st){(void)ssx3_vk_child_close(c);free(b);return st;}
  }
  p->batch_query_count=p->batch_results_valid=p->batch_uniform_valid=0;
  for(unsigned i=0;i<4;i++)p->batch_semantics[i].size=0;
  p->batch_pool_owner=b;
  for(unsigned i=0;i<BATCH_DESCRIPTOR_KINDS;i++)p->batch_layouts[i].available=p->batch_layouts[i].head;
  ssx3_geometry_retire(p->geometry);
  p->batch_geom_used=p->geometry?SSX3_GEOMETRY_BYTES:0;
  p->batch_uniform_used=0;
  b->owns_batch_pool=1;
  if(c->profile_lighting){
   reset_patch_lighting_table(p);
   b->light_start=capture_lighting_snapshot(p);
  }
 }
 *out=b;return SSX3_VK_OK;
}
enum batch_part { DRAW_PASS, SHADOW_PASS, SCENE_AFTER_SHADOWS };
static enum ssx3_vk_status batch_append_draw(struct ssx3_vk_context*c,
 struct ssx3_vk_runtime_draw_batch*b,const struct ssx3_vk_runtime_draw_target*t,const struct ssx3_vk_runtime_draw_request*q,enum batch_part part,const uint8_t *clear){
 if(!batch_owner(c,b)||!t||!q)return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 if(b->state!=BATCH_PREPARED||b->tail_active||!batch_images(b))return SSX3_VK_BUSY;
 unsigned first=b->scene_first;
 if(part==SCENE_AFTER_SHADOWS){
  if(!b->shadow_count||first||!t->color||!t->depth||t->color_level||clear)return SSX3_VK_ARGUMENT;
  for(unsigned j=0;j<b->shadow_count;j++)if(b->shadows[j].image==t->color->image)return SSX3_VK_ARGUMENT;
  first=b->count;
 }else if(part==SHADOW_PASS){
  if(!t->color||t->depth||t->color_level||t->color->resolve||t->color->samples!=VK_SAMPLE_COUNT_1_BIT||
     t->texture||t->lightmap||t->reflection||q->measure_visibility||q->vertex_layout!=SSX3_VK_VERTEX_MESH_SECONDARY||
     q->fragment_kind!=SSX3_VK_FRAGMENT_MESH_SECONDARY||ssx3_vk_runtime_sample_mask(q)||
     b->clear_color||b->scene_first||b->target.depth||b->target.color_level)return SSX3_VK_ARGUMENT;
  if(clear){
   if(b->shadow_count>=SSX3_VK_SHADOW_PASS_LIMIT)return SSX3_VK_LIMIT;
   if(!b->shadow_count&&(b->count||t->color!=b->target.color||color_view(t)!=b->color_view))return SSX3_VK_ARGUMENT;
   for(unsigned j=0;j<b->shadow_count;j++)if(b->shadows[j].image==t->color->image)return SSX3_VK_ARGUMENT;
   first=b->count;
  }else{
   if(!b->shadow_count)return SSX3_VK_ARGUMENT;
   const struct shadow_pass *pass=&b->shadows[b->shadow_count-1];
   if(pass->color!=t->color||pass->view!=color_view(t))return SSX3_VK_ARGUMENT;
   first=pass->first;
  }
 }else if((b->shadow_count&&!b->scene_first)||t->color!=b->target.color||t->depth!=b->target.depth||color_view(t)!=b->color_view||t->color_level!=b->target.color_level)return SSX3_VK_ARGUMENT;
 if(b->count>=SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT)return SSX3_VK_LIMIT;
 if(q->source_readback||q->defer_submit!=1u)return profile_refuse(c,"batched draw requires deferred submission without source readback");
 unsigned i=b->count;
 VkFramebuffer shared_fb=i>first?b->draw[first]->framebuffer:VK_NULL_HANDLE;
 struct ssx3_vk_runtime_draw *prealloc=(b->owns_batch_pool&&b->cache&&b->cache->batch_draw_slots)?&b->cache->batch_draw_slots[i]:NULL;
 enum ssx3_vk_status st=runtime_draw_prepare(c,b->cache_slot,&b->draw[i],t,q,shared_fb,prealloc,b->owns_batch_pool,0);
 if(st){
  if(b->draw[i]){
   enum ssx3_vk_status cleanup=ssx3_vk_runtime_draw_close(c,&b->draw[i]);
   if(cleanup){++b->count;b->state=BATCH_FAULT;return cleanup;}
  }
  return st;
 }
 if(b->owns_batch_pool){
  if(b->draw[i]->pooled_visibility)++b->cache->batch_query_count;
  if(q->scenery_id&&q->vertex_layout==SSX3_VK_VERTEX_PATCH)b->scenery=1;
  struct ssx3_vk_runtime_draw *d=b->draw[i];
  if(d->from_batch_descriptor_pool&&d->uniform_from_arena&&d->entry)
   b->cache->last_descriptor=b->cache->batch_descriptors[d->descriptor_bucket]=d;
 }
 if(part==SCENE_AFTER_SHADOWS){set_batch_target(b,t);b->scene_first=first;}
 if(clear){
  struct shadow_pass *pass=&b->shadows[b->shadow_count++];
  pass->first=i;pass->color=t->color;pass->image=t->color->image;pass->view=color_view(t);
  for(unsigned j=0;j<4;j++)pass->clear.float32[j]=clear[j]/255.0f;
 }
 ++b->count;b->texture_used|=b->draw[i]->sample_mask;return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_append_shadow(struct ssx3_vk_context*c,
 struct ssx3_vk_runtime_draw_batch*b,const struct ssx3_vk_runtime_draw_target*t,const struct ssx3_vk_runtime_draw_request*q,const uint8_t clear[4]){
 return batch_append_draw(c,b,t,q,SHADOW_PASS,clear);
}
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_append_scene(struct ssx3_vk_context*c,
 struct ssx3_vk_runtime_draw_batch*b,const struct ssx3_vk_runtime_draw_target*t,const struct ssx3_vk_runtime_draw_request*q){
 return batch_append_draw(c,b,t,q,SCENE_AFTER_SHADOWS,NULL);
}
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_append_target(struct ssx3_vk_context*c,
 struct ssx3_vk_runtime_draw_batch*b,const struct ssx3_vk_runtime_draw_target*t,const struct ssx3_vk_runtime_draw_request*q){
 return batch_append_draw(c,b,t,q,DRAW_PASS,NULL);
}
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_append(struct ssx3_vk_context*c,
 struct ssx3_vk_runtime_draw_batch*b,const struct ssx3_vk_runtime_draw_request*q){
 if(!batch_owner(c,b))return SSX3_VK_ARGUMENT;
 return ssx3_vk_runtime_draw_batch_append_target(c,b,&b->target,q);
}
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_clear_color(struct ssx3_vk_context*c,
 struct ssx3_vk_runtime_draw_batch*b,const uint8_t rgba[4]){
 if(!batch_owner(c,b)||!rgba)return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 if(b->state!=BATCH_PREPARED||b->count||b->clear_color||!batch_images(b))return SSX3_VK_BUSY;
 if(b->target.depth||b->target.color_level||b->target.color->resolve||
    b->target.color->samples!=VK_SAMPLE_COUNT_1_BIT)return SSX3_VK_ARGUMENT;
 for(unsigned i=0;i<4;i++)b->clear_value.float32[i]=rgba[i]/255.0f;
 b->clear_color=1;return SSX3_VK_OK;
}
static unsigned draw_stamps_begin(struct ssx3_vk_context *c,unsigned count)
{
 return c->profile_draw_groups&&c->timing.pool&&count>=64&&++c->draw_group_sequence%13==0;
}
static int same_draw_group(const struct ssx3_vk_runtime_draw_batch *b,unsigned i,unsigned end)
{
 if(i+1>=end)return 0;
 const struct ssx3_vk_runtime_draw_request *a=&b->draw[i]->request,*next=&b->draw[i+1]->request;
 return a->vertex_layout==next->vertex_layout&&a->fragment_kind==next->fragment_kind;
}
static void draw_stamp(struct ssx3_vk_context *c,VkCommandBuffer command,
 const struct ssx3_vk_runtime_draw_batch *b,unsigned i,unsigned end,unsigned *count)
{
 if(*count>=SSX3_VK_DRAW_STAMPS)return;
 if(same_draw_group(b,i,end))return;
 vkCmdWriteTimestamp(command,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,c->timing.pool,2+(*count)++);
}
static enum ssx3_vk_status report_draw_stamps(struct ssx3_vk_context *c,struct ssx3_vk_runtime_draw_batch *b)
{
 if(b->stamps<2)return SSX3_VK_OK;
 uint64_t times[SSX3_VK_DRAW_STAMPS];
 VkResult result=vkGetQueryPoolResults(c->device,c->timing.pool,2,b->stamps,sizeof times,times,sizeof *times,VK_QUERY_RESULT_64_BIT);
 if(result==VK_NOT_READY)return SSX3_VK_OK;
 if(result!=VK_SUCCESS)return native(c,result,"vkGetQueryPoolResults/draw groups");
 uint64_t mask=UINT64_MAX>>(64-c->timing.valid_bits);
 unsigned first=b->tail_active?b->scene_first:0,j=1;
 uint64_t now=ssx3_vk_timing_clock(&c->timing);
 for(unsigned i=first;i<b->count&&j<b->stamps;i++){
  unsigned layout=b->draw[i]->request.vertex_layout;
  if(same_draw_group(b,i,b->count))continue;
  ssx3_frame_profile_write("NATIVE_GPU_GROUP monotonic_ns=%llu submission=%llu secondary=%u layout=%u fragment=%u first=%u draws=%u total=%u ticks=%llu period_f32_bits=%08x\n",
   (unsigned long long)now,(unsigned long long)b->submission,b->tail_active,layout,(unsigned)b->draw[i]->request.fragment_kind,first,i-first+1,b->count,
   (unsigned long long)((times[j]-times[j-1])&mask),c->timing.period_bits);
  first=i+1;++j;
 }
 return SSX3_VK_OK;
}
static enum ssx3_vk_status record_tail(struct ssx3_vk_context *c,struct ssx3_vk_runtime_draw_batch *b)
{
 struct ssx3_vk_runtime_pipeline_cache *cache=b->cache;
 if(!cache->tail_commands){
  VkCommandBufferAllocateInfo alloc={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
   .commandPool=c->command_pool,.level=VK_COMMAND_BUFFER_LEVEL_SECONDARY,.commandBufferCount=1};
  VkCommandBuffer command=VK_NULL_HANDLE;
  VkResult v=vkAllocateCommandBuffers(c->device,&alloc,&command);
  if(v!=VK_SUCCESS)return native(c,v,"vkAllocateCommandBuffers/tail");
  cache->tail_commands=command;
 }
 VkCommandBuffer command=cache->tail_commands;
 struct ssx3_vk_runtime_draw *first=b->draw[b->count];
 VkCommandBufferInheritanceInfo inherit={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_INHERITANCE_INFO,
  .renderPass=first->pass,.framebuffer=first->framebuffer};
 VkCommandBufferBeginInfo begin={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
  .flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT|VK_COMMAND_BUFFER_USAGE_RENDER_PASS_CONTINUE_BIT,
  .pInheritanceInfo=&inherit};
 VkResult v=vkBeginCommandBuffer(command,&begin);
 if(v!=VK_SUCCESS)return native(c,v,"vkBeginCommandBuffer/tail");
 b->tail_stamps=draw_stamps_begin(c,b->tail_count);
 for(unsigned i=b->count;i<b->count+b->tail_count;i++){
  record_draw_commands(c,command,b->draw[i],i>b->count?b->draw[i-1]:NULL);
  if(b->tail_stamps)draw_stamp(c,command,b,i,b->count+b->tail_count,&b->tail_stamps);
 }
 v=vkEndCommandBuffer(command);
 if(v!=VK_SUCCESS)return native(c,v,"vkEndCommandBuffer/tail");
 b->tail_ready=1;
 return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_stage_tail(struct ssx3_vk_context *c,
 struct ssx3_vk_runtime_draw_batch *b,const struct ssx3_vk_runtime_draw_target *t,
 const struct ssx3_vk_runtime_draw_request *q,unsigned last)
{
 if(!batch_owner(c,b)||!t||!q||last>1)return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 if(c->device_lost)return SSX3_VK_DEVICE_LOST;
 struct ssx3_vk_runtime_pipeline_cache *p=b->cache;
 if(c->closing||b->state!=BATCH_SUBMITTED||b->tail_ready||b->tail_active||b->tail_fault||
    c->command_state!=SSX3_VK_PENDING||!c->submission_in_use||b->attempt!=c->attempted||
    b->submission!=c->submitted||!b->owns_batch_pool||!p||p->batch_pool_owner!=b||
    !p->batch_draw_slots||!p->batch_geom_arena.mapped||!p->batch_uniform_arena.mapped||
    !(p->batch_geom_arena.properties&p->batch_uniform_arena.properties&VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)||
    q->measure_visibility||q->source_readback||q->defer_submit!=1||!batch_images(b)||
    t->color!=b->target.color||t->depth!=b->target.depth||color_view(t)!=b->color_view||
    t->color_level!=b->target.color_level||t->color->samples!=VK_SAMPLE_COUNT_1_BIT||
    b->count+b->tail_count>=SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT)return SSX3_VK_BUSY;
 unsigned i=b->count+b->tail_count;
 if(c->profile_lighting&&!b->tail_count){
  reset_patch_lighting_table(p);
  b->tail_light_start=capture_lighting_snapshot(p);
 }
 enum ssx3_vk_status st=runtime_draw_prepare(c,b->cache_slot,&b->draw[i],t,q,
  b->draw[b->scene_first]->framebuffer,&p->batch_draw_slots[i],1,1);
 if(b->draw[i])++b->tail_count;
 if(st){b->tail_fault=1;return st;}
 struct ssx3_vk_runtime_draw *d=b->draw[i];
 if(d->from_batch_descriptor_pool&&d->uniform_from_arena&&d->entry)
  p->last_descriptor=p->batch_descriptors[d->descriptor_bucket]=d;
 if(!last)return SSX3_VK_OK;
 st=record_tail(c,b);
 if(st)b->tail_fault=1;
 return st;
}
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_select_tail(struct ssx3_vk_context *c,
 struct ssx3_vk_runtime_draw_batch *b)
{
 if(!batch_owner(c,b))return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 if(b->state!=BATCH_COMPLETE||!b->tail_ready||!b->tail_count||!batch_images(b)||
    c->command_state!=SSX3_VK_IDLE||c->submission_in_use)return SSX3_VK_BUSY;
 b->texture_used=0;
 for(unsigned i=b->count;i<b->count+b->tail_count;i++)b->texture_used|=b->draw[i]->sample_mask;
 b->scene_first=b->count;b->count+=b->tail_count;b->tail_count=0;
 b->tail_active=1;b->tail_ready=0;b->shadow_count=0;b->clear_color=0;
 b->samples=NULL;b->cache->batch_query_count=0;
 b->stat_active=b->stat_skipped_secondary=b->stat_count=b->stat_total_ranges=b->stat_truncated_draws=b->light_end_captured=0;
 b->last_stat_ranges=b->last_stat_total_ranges=b->last_stat_truncated_draws=b->last_stat_missing=b->last_stat_skipped_secondary=0;
 b->last_stat_invocations=0;
 if(c->profile_lighting)b->light_start=b->tail_light_start;
 b->attempt=b->submission=0;b->state=BATCH_PREPARED;
 return SSX3_VK_OK;
}
static uint32_t normalized_f32_bits(float value)
{
 uint32_t bits;memcpy(&bits,&value,sizeof bits);
 return bits==0x80000000u?0u:bits;
}
static enum fragment_stat_category classify_fragment_category(const struct ssx3_vk_runtime_draw_request *q,unsigned shadow)
{
 if(shadow||q->fragment_kind==SSX3_VK_FRAGMENT_MESH_SECONDARY)return FRAG_CAT_SHADOW;
 if(q->profile_sky)return FRAG_CAT_SKY;
 int alpha_on=q->alpha_test!=0||q->alpha_discard!=0;
 int blended=q->blend_enable!=0&&
  !(q->blend_src==VK_BLEND_FACTOR_ONE&&q->blend_dst==VK_BLEND_FACTOR_ZERO&&q->blend_equation==VK_BLEND_OP_ADD);
 int cutout=alpha_on&&(!blended||(q->depth_write&&q->alpha_reference>0));
 switch(q->fragment_kind){
 case SSX3_VK_FRAGMENT_GRID_STANDARD:
 case SSX3_VK_FRAGMENT_GRID_REFLECTED:return FRAG_CAT_TERRAIN_BASE;
 case SSX3_VK_FRAGMENT_GRID_PROJECTED:return FRAG_CAT_TERRAIN_PROJECTED;
 case SSX3_VK_FRAGMENT_PATCH_SPECIAL:return alpha_on?FRAG_CAT_BEAM_ALPHA_ON:FRAG_CAT_BEAM_ALPHA_OFF;
 case SSX3_VK_FRAGMENT_PATCH_SURFACE:
  return cutout?FRAG_CAT_SURFACE_CUTOUT:blended?FRAG_CAT_SURFACE_BLENDED:FRAG_CAT_SURFACE_OPAQUE;
 case SSX3_VK_FRAGMENT_PATCH_SURFACE_BLEND:return FRAG_CAT_SURFACE_BLENDED;
 case SSX3_VK_FRAGMENT_PATCH_DETAIL:
 case SSX3_VK_FRAGMENT_PATCH_REFLECTION:
  return cutout?FRAG_CAT_DETAIL_CUTOUT:blended?FRAG_CAT_DETAIL_BLENDED:FRAG_CAT_DETAIL_OPAQUE;
 case SSX3_VK_FRAGMENT_PATCH_DETAIL_BLEND:
 case SSX3_VK_FRAGMENT_PATCH_REFLECTION_BLEND:return FRAG_CAT_DETAIL_BLENDED;
 case SSX3_VK_FRAGMENT_MESH_BASIC:
 case SSX3_VK_FRAGMENT_MESH_REFLECTED:
 case SSX3_VK_FRAGMENT_MESH_STRIP:
 case SSX3_VK_FRAGMENT_INDEXED_STRIP:
  return cutout?FRAG_CAT_MESH_CUTOUT:blended?FRAG_CAT_MESH_BLENDED:FRAG_CAT_MESH_OPAQUE;
 case SSX3_VK_FRAGMENT_PARTICLE_TRACKS:
 case SSX3_VK_FRAGMENT_WEATHER:
 case SSX3_VK_FRAGMENT_PARTICLE_COLORS:
 case SSX3_VK_FRAGMENT_SPHERE_FOG:
 case SSX3_VK_FRAGMENT_LINE_FOG:return FRAG_CAT_EFFECTS;
 case SSX3_VK_FRAGMENT_OCCLUSION:return FRAG_CAT_OCCLUSION;
 default:return FRAG_CAT_OTHER;
 }
}
static const char *fragment_stat_category_name(enum fragment_stat_category cat)
{
 switch(cat){
 case FRAG_CAT_SHADOW:return "shadow";
 case FRAG_CAT_SKY:return "sky";
 case FRAG_CAT_TERRAIN_BASE:return "terrain_base";
 case FRAG_CAT_TERRAIN_PROJECTED:return "terrain_projected";
 case FRAG_CAT_SURFACE_OPAQUE:return "surface_opaque";
 case FRAG_CAT_SURFACE_CUTOUT:return "surface_cutout";
 case FRAG_CAT_SURFACE_BLENDED:return "surface_blended";
 case FRAG_CAT_DETAIL_OPAQUE:return "detail_opaque";
 case FRAG_CAT_DETAIL_CUTOUT:return "detail_cutout";
 case FRAG_CAT_DETAIL_BLENDED:return "detail_blended";
 case FRAG_CAT_BEAM_ALPHA_OFF:return "beam_alpha_off";
 case FRAG_CAT_BEAM_ALPHA_ON:return "beam_alpha_on";
 case FRAG_CAT_MESH_OPAQUE:return "mesh_opaque";
 case FRAG_CAT_MESH_CUTOUT:return "mesh_cutout";
 case FRAG_CAT_MESH_BLENDED:return "mesh_blended";
 case FRAG_CAT_EFFECTS:return "effects";
 case FRAG_CAT_OCCLUSION:return "occlusion";
 default:return "other";
 }
}
static struct fragment_stat_key build_fragment_stat_key(const struct ssx3_vk_context *c,
 const struct ssx3_vk_runtime_draw *d,unsigned shadow)
{
 const struct ssx3_vk_runtime_draw_request *q=&d->request;
 struct fragment_stat_key k={0};
 k.view=q->profile_view;
 k.shadow=shadow;
 k.category=classify_fragment_category(q,shadow);
 k.vertex_layout=q->vertex_layout;
 k.fragment_kind=q->fragment_kind;
 k.patch_variant=q->vertex_layout==SSX3_VK_VERTEX_PATCH?(uint32_t)q->patch_variant:0u;
 k.patch_disabled_textures=q->vertex_layout==SSX3_VK_VERTEX_PATCH?q->patch_disabled_textures:0u;
 k.fragment_variant=(uint32_t)q->fragment_variant;
 k.shading_rate=(uint32_t)q->shading_rate;
 k.alpha_discard=q->alpha_discard;
 k.alpha_test=q->alpha_test;
 if(q->alpha_test){k.alpha_compare=(uint32_t)q->alpha_compare;k.alpha_reference=q->alpha_reference;}
 k.depth_enable=q->depth_enable;
 if(q->depth_enable){k.depth_write=q->depth_write;k.depth_func=(uint32_t)q->depth_func;}
 k.stencil_enable=q->stencil_enable;
 k.blend_enable=q->blend_enable;
 if(q->blend_enable){
  k.blend_src=(uint32_t)q->blend_src;
  k.blend_dst=(uint32_t)q->blend_dst;
  k.blend_equation=(uint32_t)q->blend_equation;
 }
 k.sample_mask=d->sample_mask;
 float aniso=d->sample_mask?(q->texture_anisotropy>0.0f?q->texture_anisotropy:1.0f):0.0f;
 k.anisotropy_bits=normalized_f32_bits(aniso);
 for(unsigned s=0;s<3;s++)if(d->sample_mask&(1u<<s)){
  struct ssx3_vk_draw_sampler es=effective_sample_state(q,s,&c->properties.limits);
  k.samplers[s]=(struct fragment_stat_sampler){
   .min_filter=(uint32_t)es.min_filter,.mag_filter=(uint32_t)es.mag_filter,
   .mip_filter=(uint32_t)es.mip_filter,.address_u=(uint32_t)es.address_u,.address_v=(uint32_t)es.address_v,
   .min_lod_bits=normalized_f32_bits(es.min_lod),.max_lod_bits=normalized_f32_bits(es.max_lod),
   .lod_bias_bits=normalized_f32_bits(es.lod_bias)
  };
 }
 k.width=q->width;
 k.height=q->height;
 k.samples=(uint32_t)d->target.color->samples;
 return k;
}
static VkQueryPool *batch_stat_pool_slot(struct ssx3_vk_runtime_draw_batch *b)
{return (b->owns_batch_pool&&b->cache)?&b->cache->batch_stat_queries:&b->stat_queries;}
static struct fragment_stat_range **batch_stat_ranges_slot(struct ssx3_vk_runtime_draw_batch *b)
{return (b->owns_batch_pool&&b->cache)?&b->cache->batch_stat_ranges:&b->stat_ranges;}
static enum ssx3_vk_status prepare_fragment_stats(struct ssx3_vk_context *c,
 struct ssx3_vk_runtime_draw_batch *b,unsigned passes)
{
 b->stat_active=b->stat_skipped_secondary=b->stat_count=b->stat_total_ranges=b->stat_truncated_draws=0;
 if(!c->profile_fragments)return SSX3_VK_OK;
 if(!c->enabled_features.pipelineStatisticsQuery){
  if(!c->fragment_stat_unavailable_logged){
   c->fragment_stat_unavailable_logged=1;
   ssx3_frame_profile_write("NATIVE_FRAGMENT_STATS_UNAVAILABLE reason=feature\n");
  }
  return SSX3_VK_OK;
 }
 if(b->tail_active){
  b->stat_skipped_secondary=1;
  return SSX3_VK_OK;
 }
 unsigned seq=++c->fragment_stat_sequence;
 if(c->profile_fragment_stride>1u&&seq%c->profile_fragment_stride!=0u)return SSX3_VK_OK;
 VkQueryPool *pool_slot=batch_stat_pool_slot(b);
 if(!*pool_slot){
  VkQueryPoolCreateInfo qi={.sType=VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
   .queryType=VK_QUERY_TYPE_PIPELINE_STATISTICS,.queryCount=SSX3_VK_FRAGMENT_STAT_SLOTS,
   .pipelineStatistics=VK_QUERY_PIPELINE_STATISTIC_FRAGMENT_SHADER_INVOCATIONS_BIT};
  NEW_VK(VkQueryPool,*pool_slot,vkCreateQueryPool(c->device,&qi,NULL,&made),"fragment statistics queries");
 }
 struct fragment_stat_range **ranges_slot=batch_stat_ranges_slot(b);
 if(!*ranges_slot){
  *ranges_slot=calloc(SSX3_VK_FRAGMENT_STAT_SLOTS,sizeof **ranges_slot);
  if(!*ranges_slot)return SSX3_VK_NOMEM;
 }
 struct fragment_stat_range *ranges=*ranges_slot;
 for(unsigned pass=0;pass<passes;pass++){
  unsigned shadow=pass<b->shadow_count;
  unsigned first=shadow?b->shadows[pass].first:b->scene_first;
  unsigned end=pass+1<b->shadow_count?b->shadows[pass+1].first:shadow&&b->scene_first?b->scene_first:b->count;
  unsigned i=first;
  while(i<end){
   struct fragment_stat_key key=build_fragment_stat_key(c,b->draw[i],shadow);
   uint64_t vertices=b->draw[i]->request.vertex_count;
   uint64_t indices=b->draw[i]->request.index_count;
   unsigned j=i+1;
   while(j<end){
    struct fragment_stat_key next=build_fragment_stat_key(c,b->draw[j],shadow);
    if(memcmp(&key,&next,sizeof key))break;
    vertices+=b->draw[j]->request.vertex_count;
    indices+=b->draw[j]->request.index_count;
    ++j;
   }
   ++b->stat_total_ranges;
   if(b->stat_count<SSX3_VK_FRAGMENT_STAT_SLOTS){
    ranges[b->stat_count++]=(struct fragment_stat_range){
     .pass=pass,.first=i,.count=j-i,.vertices=vertices,.indices=indices,.key=key
    };
   }else{
    b->stat_truncated_draws+=j-i;
   }
   i=j;
  }
 }
 b->stat_active=1;
 return SSX3_VK_OK;
}
static enum ssx3_vk_status report_fragment_stats(struct ssx3_vk_context *c,struct ssx3_vk_runtime_draw_batch *b)
{
 b->last_stat_ranges=b->last_stat_total_ranges=b->last_stat_truncated_draws=b->last_stat_missing=b->last_stat_skipped_secondary=0;
 b->last_stat_invocations=0;
 if(b->stat_skipped_secondary){
  uint64_t now=ssx3_frame_profile_clock(CLOCK_MONOTONIC);
  unsigned first=b->scene_first;
  unsigned draws=b->count>=first?b->count-first:0u;
  ssx3_frame_profile_write("NATIVE_FRAGMENT_STATS_SKIPPED monotonic_ns=%llu submission=%llu reason=secondary first=%u draws=%u total=%u\n",
   (unsigned long long)now,(unsigned long long)b->submission,first,draws,b->count);
  b->last_stat_skipped_secondary=1;
  b->stat_skipped_secondary=0;
  return SSX3_VK_OK;
 }
 if(!b->stat_active||!b->stat_count)return SSX3_VK_OK;
 VkQueryPool pool=*batch_stat_pool_slot(b);
 const struct fragment_stat_range *ranges=*batch_stat_ranges_slot(b);
 unsigned count=b->stat_count,total_ranges=b->stat_total_ranges,truncated_draws=b->stat_truncated_draws;
 b->stat_active=b->stat_count=b->stat_total_ranges=b->stat_truncated_draws=0;
 if(!pool||!ranges)return SSX3_VK_OK;
 uint64_t values[SSX3_VK_FRAGMENT_STAT_SLOTS*2u];
 memset(values,0,count*2u*sizeof values[0]);
 VkResult result=vkGetQueryPoolResults(c->device,pool,0,count,
  count*2u*sizeof values[0],values,2u*sizeof values[0],
  VK_QUERY_RESULT_64_BIT|VK_QUERY_RESULT_WITH_AVAILABILITY_BIT);
 if(result!=VK_SUCCESS&&result!=VK_NOT_READY)return native(c,result,"vkGetQueryPoolResults/fragment stats");
 uint64_t now=ssx3_frame_profile_clock(CLOCK_MONOTONIC);
 unsigned missing=0;
 uint64_t total_invocations=0;
 for(unsigned k=0;k<count;k++){
  const struct fragment_stat_range *r=&ranges[k];
  const struct fragment_stat_key *key=&r->key;
  unsigned avail=values[k*2u+1u]!=0u;
  uint64_t inv=avail?values[k*2u]:0u;
  if(!avail)++missing;
  else total_invocations=UINT64_MAX-total_invocations<inv?UINT64_MAX:total_invocations+inv;
  unsigned primary_stage=0;
  if(key->sample_mask){while(!(key->sample_mask&(1u<<primary_stage)))++primary_stage;}
  float aniso=0.0f,lod_bias=0.0f;
  memcpy(&aniso,&key->anisotropy_bits,sizeof aniso);
  if(key->sample_mask)memcpy(&lod_bias,&key->samplers[primary_stage].lod_bias_bits,sizeof lod_bias);
  ssx3_frame_profile_write("NATIVE_FRAGMENT_STAT monotonic_ns=%llu submission=%llu pass=%u shadow=%u view=%u category=%s first=%u draws=%u total=%u vertices=%llu indices=%llu layout=%u fragment=%u patch_variant=%u disabled_tex=%u variant=%u rate=%u alpha=%u,%u,%u,%u depth=%u,%u,%u stencil=%u blend=%u,%u,%u,%u sample_mask=%u filter=%u,%u,%u addr=%u,%u aniso=%.9g lod_bias=%.9g extent=%ux%u samples=%u available=%u invocations=%llu\n",
   (unsigned long long)now,(unsigned long long)b->submission,r->pass,key->shadow,key->view,
   fragment_stat_category_name(key->category),r->first,r->count,b->count,
   (unsigned long long)r->vertices,(unsigned long long)r->indices,
   (unsigned)key->vertex_layout,(unsigned)key->fragment_kind,key->patch_variant,key->patch_disabled_textures,
   key->fragment_variant,key->shading_rate,
   key->alpha_discard,key->alpha_test,key->alpha_compare,key->alpha_reference,
   key->depth_enable,key->depth_write,key->depth_func,key->stencil_enable,
   key->blend_enable,key->blend_src,key->blend_dst,key->blend_equation,
   key->sample_mask,
   key->sample_mask?key->samplers[primary_stage].min_filter:0u,
   key->sample_mask?key->samplers[primary_stage].mag_filter:0u,
   key->sample_mask?key->samplers[primary_stage].mip_filter:0u,
   key->sample_mask?key->samplers[primary_stage].address_u:0u,
   key->sample_mask?key->samplers[primary_stage].address_v:0u,
   aniso,lod_bias,key->width,key->height,key->samples,avail,(unsigned long long)inv);
 }
 ssx3_frame_profile_write("NATIVE_FRAGMENT_STATS_BATCH monotonic_ns=%llu submission=%llu ranges=%u total_ranges=%u truncated=%u truncated_draws=%u missing=%u result=%d draws=%u invocations=%llu\n",
  (unsigned long long)now,(unsigned long long)b->submission,count,total_ranges,
  total_ranges>count?1u:0u,truncated_draws,missing,(int)result,b->count,(unsigned long long)total_invocations);
 b->last_stat_ranges=count;
 b->last_stat_total_ranges=total_ranges;
 b->last_stat_truncated_draws=truncated_draws;
 b->last_stat_missing=missing;
 b->last_stat_invocations=total_invocations;
 return SSX3_VK_OK;
}
static void report_batch_lighting(struct ssx3_vk_context *c,const struct ssx3_vk_runtime_draw_batch *b)
{
 if(!c->profile_lighting)return;
 uint64_t uniform_bytes=0,semantic_bytes=0;
 unsigned first=b->tail_active?b->scene_first:0u;
 for(unsigned i=first;i<b->count;i++){
  uniform_bytes+=b->draw[i]->uniform_bytes;
  semantic_bytes+=b->draw[i]->semantic_bytes;
 }
 const struct batch_lighting_snapshot *s=&b->light_start,*e=&b->light_end;
 uint64_t now=ssx3_frame_profile_clock(CLOCK_MONOTONIC);
 ssx3_frame_profile_write("NATIVE_BATCH_LIGHTING_UNIFORMS monotonic_ns=%llu submission=%llu secondary=%u draws=%u uniform_bytes=%llu uniform_hits=%llu uniform_saved=%llu semantic_bytes=%llu semantic_hits=%llu semantic_saved=%llu desc_alloc=%llu desc_reuse=%llu desc_shared=%llu desc_adjacent=%llu patch_draws=%llu patch_unique=%llu patch_repeat=%llu patch_repeat_diff_xform=%llu patch_same_prev=%llu patch_same_prev_diff_xform=%llu\n",
  (unsigned long long)now,(unsigned long long)b->submission,b->tail_active,b->count-first,
  (unsigned long long)uniform_bytes,
  (unsigned long long)(e->uniform_hits-s->uniform_hits),
  (unsigned long long)(e->uniform_bytes_saved-s->uniform_bytes_saved),
  (unsigned long long)semantic_bytes,
  (unsigned long long)(e->semantic_hits-s->semantic_hits),
  (unsigned long long)(e->semantic_bytes_saved-s->semantic_bytes_saved),
  (unsigned long long)(e->desc_alloc-s->desc_alloc),
  (unsigned long long)(e->desc_reuse-s->desc_reuse),
  (unsigned long long)(e->desc_shared-s->desc_shared),
  (unsigned long long)(e->desc_adjacent-s->desc_adjacent),
  (unsigned long long)(e->patch_draws-s->patch_draws),
  (unsigned long long)(e->patch_unique-s->patch_unique),
  (unsigned long long)(e->patch_repeat-s->patch_repeat),
  (unsigned long long)(e->patch_repeat_diff-s->patch_repeat_diff),
  (unsigned long long)(e->patch_same_prev-s->patch_same_prev),
  (unsigned long long)(e->patch_same_prev_diff-s->patch_same_prev_diff));
}
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_submit(struct ssx3_vk_context*c,
 struct ssx3_vk_runtime_draw_batch*b){
 if(!batch_owner(c,b))return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 if(b->state!=BATCH_PREPARED||!b->count||!batch_images(b))return SSX3_VK_ARGUMENT;
 if(b->owns_batch_pool&&(!b->cache||b->cache->batch_pool_owner!=b))return SSX3_VK_ARGUMENT;
 if(c->command_state!=SSX3_VK_IDLE||c->submission_in_use)return SSX3_VK_BUSY;
 if(!image_valid(c,b->target.color,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT)||
    (b->target.depth&&!image_valid(c,b->target.depth,VK_FORMAT_D32_SFLOAT_S8_UINT,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT)))return profile_refuse(c,"batch attachment no longer valid at submission");
 for(unsigned i=0;i<b->shadow_count;i++){
  const struct shadow_pass *pass=&b->shadows[i];
  if(pass->color->image!=pass->image||pass->color->view!=pass->view||
     !image_valid(c,pass->color,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT))return SSX3_VK_ARGUMENT;
 }
 enum ssx3_vk_status st=collect_batch_samples(c,b);if(st)return st;
 unsigned passes=b->shadow_count+(!b->shadow_count||b->scene_first);
 st=prepare_fragment_stats(c,b,passes);if(st)return st;
 if(c->profile_lighting&&b->owns_batch_pool&&b->cache&&!b->light_end_captured){
  b->light_end=capture_lighting_snapshot(b->cache);b->light_end_captured=1;
 }
 enum ssx3_vk_status invalidate=ssx3_native_render_image_version_invalidate(b->target.color);if(invalidate)return invalidate;
 if(b->target.depth){invalidate=ssx3_native_render_image_version_invalidate(b->target.depth);if(invalidate)return invalidate;}
 for(unsigned i=b->scene_first?0:1;i<b->shadow_count;i++){
  invalidate=ssx3_native_render_image_version_invalidate(b->shadows[i].color);if(invalidate)return invalidate;
 }
 VkImageLayout depth=b->target.depth?b->target.depth->layout:VK_IMAGE_LAYOUT_UNDEFINED;
 b->command_owned=1;
 st=ssx3_vk_command_begin(c);
 if(st){b->state=BATCH_FAULT;return st;}
 b->state=BATCH_RECORDED;
 unsigned shadow_reads=0;
 if(b->samples)for(unsigned i=0;i<b->samples->count;i++){
  struct ssx3_vk_image *image=b->samples->images[i];
  unsigned j=0;
  while(j<b->shadow_count&&b->shadows[j].color!=image)++j;
  if(j<b->shadow_count){shadow_reads|=1u<<j;continue;}
  if(image->layout!=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL){
   st=ssx3_vk_image_barrier(c,image,image->layout,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
    VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT);
   if(st){b->state=BATCH_FAULT;return st;}
  }
 }
 for(unsigned i=0;i<passes;i++){
  struct ssx3_vk_image *color=i<b->shadow_count?b->shadows[i].color:b->target.color;
  st=ssx3_vk_image_barrier(c,color,color->layout,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
   VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
   VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT,VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
  if(st){b->state=BATCH_FAULT;return st;}
 }
 if(b->target.depth){
  st=ssx3_vk_image_barrier(c,b->target.depth,depth,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
   VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
   VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT,VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
  if(st){b->state=BATCH_FAULT;return st;}
 }
 if(b->target.color->resolve){struct ssx3_vk_image *r=b->target.color->resolve;st=ssx3_vk_image_barrier(c,r,r->layout,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);if(st){b->state=BATCH_FAULT;return st;}}
 if(b->target.depth&&b->target.depth->resolve){struct ssx3_vk_image *r=b->target.depth->resolve;st=ssx3_vk_image_barrier(c,r,r->layout,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT,VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);if(st){b->state=BATCH_FAULT;return st;}}
 {
  VkMemoryBarrier host_barrier={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_HOST_WRITE_BIT,
   .dstAccessMask=VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT|VK_ACCESS_INDEX_READ_BIT|VK_ACCESS_UNIFORM_READ_BIT};
  vkCmdPipelineBarrier(c->command,VK_PIPELINE_STAGE_HOST_BIT,
   VK_PIPELINE_STAGE_VERTEX_INPUT_BIT|VK_PIPELINE_STAGE_VERTEX_SHADER_BIT|VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
   0,1,&host_barrier,0,NULL,0,NULL);
 }
 if(b->owns_batch_pool){
  b->cache->batch_results_valid=0;
  if(b->cache->batch_query_count)vkCmdResetQueryPool(c->command,b->cache->batch_queries,0,b->cache->batch_query_count);
 }else for(unsigned i=0;i<b->count;i++)if(b->draw[i]->visibility_pool)vkCmdResetQueryPool(c->command,b->draw[i]->visibility_pool,0,1);
 b->stamps=b->tail_active?b->tail_stamps:draw_stamps_begin(c,b->count);
 if(b->stamps){
  vkCmdResetQueryPool(c->command,c->timing.pool,2,SSX3_VK_DRAW_STAMPS);
  vkCmdWriteTimestamp(c->command,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,c->timing.pool,2);
 }
 VkQueryPool stat_pool=b->stat_active?*batch_stat_pool_slot(b):VK_NULL_HANDLE;
 const struct fragment_stat_range *stat_ranges=b->stat_active?*batch_stat_ranges_slot(b):NULL;
 if(b->stat_active&&b->stat_count&&stat_pool)vkCmdResetQueryPool(c->command,stat_pool,0,b->stat_count);
 unsigned stat_cursor=0;
 for(unsigned pass=0;pass<passes;pass++){
  int shadow=pass<b->shadow_count;
  unsigned first=shadow?b->shadows[pass].first:b->scene_first;
  unsigned end=pass+1<b->shadow_count?b->shadows[pass+1].first:shadow&&b->scene_first?b->scene_first:b->count;
  if(!shadow&&shadow_reads)for(unsigned i=0;i<b->shadow_count;i++)if(shadow_reads&(1u<<i)){
   st=ssx3_vk_image_barrier(c,b->shadows[i].color,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
    VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT);
   if(st){b->state=BATCH_FAULT;return st;}
  }
  const struct ssx3_vk_runtime_draw_request *q0=&b->draw[first]->request;
  VkRenderPassBeginInfo begin={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,.renderPass=b->draw[first]->pass,
   .framebuffer=b->draw[first]->framebuffer,.renderArea={{0,0},{q0->width,q0->height}}};
  vkCmdBeginRenderPass(c->command,&begin,b->tail_active?VK_SUBPASS_CONTENTS_SECONDARY_COMMAND_BUFFERS:VK_SUBPASS_CONTENTS_INLINE);
  if(b->clear_color||shadow){
   VkClearAttachment attachment={.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT,.colorAttachment=0,
    .clearValue.color=shadow?b->shadows[pass].clear:b->clear_value};
   VkClearRect rect={.rect=begin.renderArea,.baseArrayLayer=0,.layerCount=1};
   vkCmdClearAttachments(c->command,1,&attachment,1,&rect);
  }
  if(b->tail_active)vkCmdExecuteCommands(c->command,1,&b->cache->tail_commands);
  for(unsigned i=first;i<end;i++){
   b->draw[i]->active=1;
   if(!b->tail_active){
    if(b->stat_active&&stat_cursor<b->stat_count&&stat_ranges[stat_cursor].pass==pass&&stat_ranges[stat_cursor].first==i)
     vkCmdBeginQuery(c->command,stat_pool,stat_cursor,0);
    record_draw_commands(c,c->command,b->draw[i],i>first?b->draw[i-1]:NULL);
    if(b->stat_active&&stat_cursor<b->stat_count&&stat_ranges[stat_cursor].pass==pass&&
       i+1==stat_ranges[stat_cursor].first+stat_ranges[stat_cursor].count){
     vkCmdEndQuery(c->command,stat_pool,stat_cursor);
     ++stat_cursor;
    }
    if(b->stamps)draw_stamp(c,c->command,b,i,b->count,&b->stamps);
   }
  }
  vkCmdEndRenderPass(c->command);
 }
 uint64_t before=c->attempted;st=ssx3_vk_submit_draw_batch(c);
 if(!st||c->submission_in_use)for(unsigned i=b->scene_first?0:1;i<b->shadow_count;i++)b->shadows[i].color->layout_known=0;
 if(c->attempted!=before){b->attempt=c->attempted;
  for(unsigned i=b->tail_active?b->scene_first:0;i<b->count;i++)b->draw[i]->attempt=b->attempt;}
 if(st){
  if(c->submission_in_use){b->target.color->layout_known=0;if(b->target.color->resolve)b->target.color->resolve->layout_known=0;if(b->target.depth){b->target.depth->layout_known=0;if(b->target.depth->resolve)b->target.depth->resolve->layout_known=0;}batch_sampled_layouts(b,0);}
  b->state=BATCH_FAULT;return st;
 }
 b->submission=c->submitted;b->state=BATCH_SUBMITTED;
 for(unsigned i=b->tail_active?b->scene_first:0;i<b->count;i++){b->draw[i]->submitted=1;b->draw[i]->submission=b->submission;}
 b->target.color->layout_known=0;if(b->target.color->resolve)b->target.color->resolve->layout_known=0;if(b->target.depth){b->target.depth->layout_known=0;if(b->target.depth->resolve)b->target.depth->resolve->layout_known=0;}
 batch_sampled_layouts(b,0);
 return SSX3_VK_OK;
}
static enum ssx3_vk_status report_scenery(struct ssx3_vk_context *c,struct ssx3_vk_runtime_draw_batch *b)
{
 uint64_t now=0;
 for(unsigned i=b->scene_first;i<b->count;i++){
  struct ssx3_vk_runtime_draw *d=b->draw[i];
  const struct ssx3_vk_runtime_draw_request *q=&d->request;
  if(!q->scenery_id||q->vertex_layout!=SSX3_VK_VERTEX_PATCH)continue;
  if(!now)now=ssx3_vk_timing_clock(&c->timing);
  uint64_t samples=0;unsigned available=0;
  enum ssx3_vk_status st=draw_visibility(c,d,&samples,&available,1);
  if(st&&st!=SSX3_VK_NOT_READY)return st;
  ssx3_frame_profile_write("NATIVE_SCENERY_DRAW id=%u monotonic_ns=%llu submission=%llu draw=%u total=%u fragment=%u indices=%u available=%u samples=%llu size=%u,%u logical=%u,%u xscale=%.9g viewport=%.9g,%.9g,%.9g,%.9g scissor=%u,%u,%u,%u cull=%u front=%u depth=%u,%u,%u alpha=%u stencil=%u blend=%u,%u,%u fog=%u\n",
   q->scenery_id,(unsigned long long)now,(unsigned long long)b->submission,i,b->count,(unsigned)q->fragment_kind,q->index_count,
   available,(unsigned long long)samples,q->width,q->height,q->logical_width,q->logical_height,
   q->canvas_x_scale?q->canvas_x_scale:q->projection_x_scale?q->projection_x_scale:1.0f,
   q->viewport.x,q->viewport.y,q->viewport.width,q->viewport.height,
   q->scissor_x,q->scissor_y,q->scissor_width,q->scissor_height,q->cull_mode,(unsigned)q->front_face,
   q->depth_enable,q->depth_write,(unsigned)q->depth_func,q->alpha_test,q->stencil_enable,q->blend_enable,
   (unsigned)q->blend_src,(unsigned)q->blend_dst,q->fog_enabled);
 }
 return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_wait(struct ssx3_vk_context*c,
 struct ssx3_vk_runtime_draw_batch*b){
 if(!batch_owner(c,b))return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 if(b->state==BATCH_COMPLETE)return SSX3_VK_OK;
 if(b->state!=BATCH_SUBMITTED||b->attempt!=c->attempted||b->submission!=c->submitted)
  return SSX3_VK_ARGUMENT;
 enum ssx3_vk_status st=ssx3_vk_command_wait(c,SSX3_VK_WAIT_NS);if(st)return st;
 b->target.color->layout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;b->target.color->layout_known=1;
 for(unsigned i=b->scene_first?0:1;i<b->shadow_count;i++){
  b->shadows[i].color->layout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;b->shadows[i].color->layout_known=1;
 }
 if(b->target.depth){b->target.depth->layout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;b->target.depth->layout_known=1;}
 if(b->target.color->resolve){b->target.color->resolve->layout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;b->target.color->resolve->layout_known=1;}
 if(b->target.depth&&b->target.depth->resolve){b->target.depth->resolve->layout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;b->target.depth->resolve->layout_known=1;}
 batch_sampled_layouts(b,1);
 for(unsigned i=b->tail_active?b->scene_first:0;i<b->count;i++){b->draw[i]->active=0;b->draw[i]->complete=1;}
 b->command_owned=0;b->state=BATCH_COMPLETE;
 if(b->scenery&&c->profiling_enabled){st=report_scenery(c,b);if(st)return st;}
 if(c->profile_fragments){st=report_fragment_stats(c,b);if(st)return st;}
 if(c->profile_lighting)report_batch_lighting(c,b);
 return report_draw_stamps(c,b);
}
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_rearm(struct ssx3_vk_context*c,
 struct ssx3_vk_runtime_draw_batch*b){
 if(!batch_owner(c,b))return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 if(c->device_lost)return SSX3_VK_DEVICE_LOST;
 if(b->state!=BATCH_COMPLETE||b->tail_active||b->tail_count||!batch_images(b))return SSX3_VK_ARGUMENT;
 if(c->closing||c->submission_in_use||c->command_state!=SSX3_VK_IDLE)return SSX3_VK_BUSY;
 for(unsigned i=0;i<b->count;i++){
  b->draw[i]->complete=0;b->draw[i]->submitted=0;
  b->draw[i]->attempt=0;b->draw[i]->submission=0;
 }
 b->stat_active=b->stat_skipped_secondary=b->stat_count=b->stat_total_ranges=b->stat_truncated_draws=0;
 b->last_stat_ranges=b->last_stat_total_ranges=b->last_stat_truncated_draws=b->last_stat_missing=b->last_stat_skipped_secondary=0;
 b->last_stat_invocations=0;
 b->attempt=0;b->submission=0;b->state=BATCH_PREPARED;return SSX3_VK_OK;
}
void ssx3_vk_runtime_draw_batch_info(const struct ssx3_vk_runtime_draw_batch*b,uint64_t*attempt,uint64_t*submission,unsigned*count,size_t*bytes,unsigned*framebuffers){
 if(attempt)*attempt=b?b->attempt:0;if(submission)*submission=b?b->submission:0;if(count)*count=b?b->count:0;
 size_t total=0;unsigned fb=0;if(b)for(unsigned i=0;i<b->count;i++){size_t n=0;unsigned f=0;
  ssx3_vk_runtime_draw_info(b->draw[i],NULL,NULL,&n,&f);total+=n;fb+=f;}
 if(bytes)*bytes=total;if(framebuffers)*framebuffers=fb;
}
void ssx3_vk_runtime_draw_batch_fragment_stats_info(const struct ssx3_vk_runtime_draw_batch *b,
 unsigned *ranges,unsigned *total_ranges,unsigned *truncated_draws,unsigned *missing,unsigned *skipped_secondary,uint64_t *invocations){
 if(ranges)*ranges=b?b->last_stat_ranges:0u;
 if(total_ranges)*total_ranges=b?b->last_stat_total_ranges:0u;
 if(truncated_draws)*truncated_draws=b?b->last_stat_truncated_draws:0u;
 if(missing)*missing=b?b->last_stat_missing:0u;
 if(skipped_secondary)*skipped_secondary=b?b->last_stat_skipped_secondary:0u;
 if(invocations)*invocations=b?b->last_stat_invocations:0u;
}
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_visibility(struct ssx3_vk_context*c,
 struct ssx3_vk_runtime_draw_batch*b,unsigned index,uint64_t *samples,unsigned *available){
 if(!batch_owner(c,b)||index>=b->count-b->scene_first)return SSX3_VK_ARGUMENT;
 return ssx3_vk_runtime_draw_visibility(c,b->draw[b->scene_first+index],samples,available);
}
enum ssx3_vk_status ssx3_vk_runtime_draw_batch_close(struct ssx3_vk_context*c,
 struct ssx3_vk_runtime_draw_batch**slot){
 if(!c||!slot)return SSX3_VK_ARGUMENT;if(!*slot)return SSX3_VK_OK;
 struct ssx3_vk_runtime_draw_batch*b=*slot;
 if(!batch_owner(c,b)||b->slot!=slot)return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 /* Never wait on an unrelated attempt. Prepared objects have issued no GPU
  * commands; a fault with unknown ownership stays quarantined. */
 if(c->submission_in_use&&(!b->attempt||b->attempt!=c->attempted))return SSX3_VK_BUSY;
 if(!b->command_owned&&(c->submission_in_use||c->command_state!=SSX3_VK_IDLE))return SSX3_VK_BUSY;
 enum ssx3_vk_status st=ssx3_vk_retire_for_cleanup(c);if(st)return st;
 if(b->owns_batch_pool&&b->cache){
  b->cache->last_descriptor=NULL;
  memset(b->cache->batch_descriptors,0,sizeof b->cache->batch_descriptors);
 }
 for(unsigned i=b->count+b->tail_count;i-->0;)if(b->draw[i]){
  st=ssx3_vk_runtime_draw_close(c,&b->draw[i]);if(st)return st;
 }
 if(b->owns_batch_pool&&b->cache){
  struct ssx3_vk_runtime_pipeline_cache *p=b->cache;
  if(p->batch_descriptor_pool&&(c->device_lost||p->batch_allocated>SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT)){
   if(c->device_lost){vkDestroyDescriptorPool(c->device,p->batch_descriptor_pool,NULL);p->batch_descriptor_pool=VK_NULL_HANDLE;}
   else{st=native(c,vkResetDescriptorPool(c->device,p->batch_descriptor_pool,0),"runtime batch descriptor reset");if(st)return st;}
   p->batch_allocated=0;
   for(unsigned i=0;i<BATCH_DESCRIPTOR_KINDS;i++)p->batch_layouts[i].head=p->batch_layouts[i].available=NULL;
  }
  p->batch_geom_used=0;
  p->batch_uniform_used=0;
  if(p->batch_geom_grow&&!c->device_lost){
   st=ssx3_vk_buffer_close(c,&p->batch_geom_arena);if(st)return st;
   if(p->geometry){p->geometry_evictions+=p->geometry->evictions;p->geometry_resets++;}
   free(p->geometry);p->geometry=NULL;
   if(p->batch_geom_target_size<BATCH_ARENA_MAX_BYTES)p->batch_geom_target_size*=2u;
   p->batch_geom_grow=0;
  }
  if(p->batch_uniform_grow&&!c->device_lost){
   st=ssx3_vk_buffer_close(c,&p->batch_uniform_arena);if(st)return st;
   if(p->batch_uniform_target_size<BATCH_ARENA_MAX_BYTES)p->batch_uniform_target_size*=2u;
   p->batch_uniform_grow=0;
  }
  p->batch_query_count=p->batch_results_valid=p->batch_uniform_valid=0;
  for(unsigned i=0;i<4;i++)p->batch_semantics[i].size=0;
  p->batch_pool_owner=NULL;
  b->owns_batch_pool=0;
 }else free(b->samples);
 if(b->stat_queries){vkDestroyQueryPool(c->device,b->stat_queries,NULL);b->stat_queries=VK_NULL_HANDLE;}
 free(b->stat_ranges);b->stat_ranges=NULL;
 b->samples=NULL;
 if(b->registered){st=ssx3_vk_child_close(c);if(st)return st;b->registered=0;}
 free(b);*slot=NULL;return SSX3_VK_OK;
}
