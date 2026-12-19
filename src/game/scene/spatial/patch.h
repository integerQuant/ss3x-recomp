#ifndef SSX3_NATIVE_PATCH_H
#define SSX3_NATIVE_PATCH_H
struct ssx3_grid_texture_attachment;
#include "rendering/renderer/internal.h"

/* Native scene geometry. The loader decodes the original S1 position,
 * CMP normal, D3DCOLOR and S1 coordinates once into these actual owners.
 * The game can choose either interpretation of the shared normal/color
 * source. No serialized tile key or resource-header address survives here. */
struct ssx3_patch_tile_key;
struct ssx3_patch_position { float xyz[3]; };
struct ssx3_patch_normal_color { float normal[3],rgba[4]; };
struct ssx3_patch_texcoord { float uv[2]; };
struct ssx3_patch_tile {
 /* Actual decoded backing. Logical key identity is held separately by
  * ssx3_patch_tile_key, so different keys may reference this same backing. */
 const struct ssx3_patch_position *positions;
 const struct ssx3_patch_normal_color *normal_colors;
 const struct ssx3_patch_texcoord *texcoords;
 size_t position_count,normal_color_count,texcoord_count;
 uint64_t generation;
};
struct ssx3_patch_stream_selection {
 const struct ssx3_patch_tile *primary,*normal_color;
};
struct ssx3_patch_strip {
 int16_t binding;
 uint16_t index_count;
 const uint16_t *indices;
 size_t admitted_index_count;
 const uint16_t *render_indices;
 uint16_t min_index,max_index;
 uint8_t beam_topology,beam_shell_sides,beam_checked,beam_classified;
 uint64_t beam_model_generation,beam_primary_generation,beam_normal_generation;
 uint32_t beam_first_vertex,beam_normal_first_vertex;
};
struct ssx3_patch_group {
 struct ssx3_patch_strip **strips;
 int32_t count;
 size_t admitted_count;
};
struct ssx3_patch_binding { int16_t texture[2];uint32_t flags; };
enum ssx3_patch_vertex_material {
 SSX3_PATCH_LIT,SSX3_PATCH_LIT_DETAIL,SSX3_PATCH_COLOR,
 SSX3_PATCH_COLOR_REFLECTED,SSX3_PATCH_SHADOW
};
enum ssx3_patch_fragment_material {
 SSX3_PATCH_SURFACE,SSX3_PATCH_DETAIL,SSX3_PATCH_REFLECTION,
 SSX3_PATCH_SURFACE_BLEND,SSX3_PATCH_DETAIL_BLEND,SSX3_PATCH_REFLECTION_BLEND,
 SSX3_PATCH_SPECIAL
};
struct ssx3_patch_model_asset;
struct ssx3_patch_command {
 struct ssx3_command base;
 struct ssx3_patch_model_asset *model_owner;
 struct ssx3_patch_command *next;
 const struct ssx3_patch_tile_key *tile,*secondary_tile;
 int32_t variant;
 uint32_t first_vertex,part;
 uint32_t object_key,group_index,sort_mode;
 float blend;
 struct ssx3_patch_group *group;
 struct ssx3_patch_binding **bindings;
 size_t binding_count;
 struct ssx3_patch_binding override_values[8];
 struct ssx3_patch_binding *override_pointers[8];
 /* The producer consumes one strip per command; capture only that strip. */
 struct ssx3_patch_binding captured_binding;
 int32_t captured_index;
 unsigned binding_captured,is_sky,warped;
 float uv_offset[4],world_rows[4][4],clip_rows[4][4];
 enum ssx3_patch_vertex_material vertex_material;
 enum ssx3_patch_fragment_material fragment_material;
 struct ssx3_quadratic_lighting lighting;
};
extern const struct ssx3_command_ops ssx3_patch_command_ops;
struct ssx3_command_banks;
int ssx3_renderer_queue_patch(struct ssx3_renderer *,struct ssx3_command_banks *,struct ssx3_patch_command *);
int ssx3_renderer_patch_pools_open(struct ssx3_renderer *);
void ssx3_renderer_patch_pools_close(struct ssx3_renderer *);
/* A real draw snapshots these native geometry/material owners into Vulkan.
 * The head lighting is read at the source's per-command upload point. */
int ssx3_renderer_submit_patch(struct ssx3_renderer *,const struct ssx3_patch_command *,
 const struct ssx3_patch_strip *,const struct ssx3_quadratic_lighting *head_lighting,
 const float blend_parameters[4],const struct ssx3_patch_stream_selection *,int prepass);
#endif
