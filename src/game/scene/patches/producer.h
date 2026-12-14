struct ssx3_grid_crowd3d;
#ifndef SSX3_NATIVE_PATCH_PRODUCER_H
#define SSX3_NATIVE_PATCH_PRODUCER_H
struct ssx3_grid_texture_attachment;
#include "scene/spatial/patch.h"
#include "scene/patches/lighting.h"
#include "scene/patches/warp.h"
#include "scene/lighting/pipeline.h"
#include <stddef.h>
#include <stdint.h>
/* All pointers below are genuine scene/renderer owners. The scene loader
 * admits group, strip, binding and optional matrix spans and keeps them live
 * across the queued bank and its eventual Vulkan copy. */
struct ssx3_patch_strip_source {
 struct ssx3_patch_strip draw;
 uint16_t flags;
 int16_t metric_count;
};
struct ssx3_patch_source_group {
 struct ssx3_patch_group draw;
 float minimum[3],maximum[3];
 /* Authored group+18 flags; collision bit0 selects two-sided triangles. */
 uint32_t flags;
};
struct ssx3_patch_model;
struct ssx3_grid_object;
struct ssx3_avalanche_owner;
struct ssx3_patch_source_object {
 struct ssx3_scene_light_subject lighting_subject;
 const struct ssx3_patch_model *model;
 const struct ssx3_patch_tile_key *secondary_tile;
 uint8_t transform_flags;
 float scale;
 int32_t variant;
 const struct ssx3_patch_tint_source *tint;
 const struct ssx3_grid_object *grid_owner;
};
struct ssx3_patch_source_descriptor {
 const struct ssx3_patch_tile_key *primary_tile;
 uint32_t first_vertex,flags;
 float scale[3];
};
struct ssx3_patch_source_world {
 int32_t disabled,disable_reflection;
 const struct ssx3_patch_source_group *special_group;
 int32_t special_divisor;
 int32_t *special_divisor_owner;
 int warp_enabled;
 struct ssx3_patch_warp *warp;
 float tint_fallback_argb[4],tint_scale;
 struct ssx3_avalanche_owner *avalanche;
 struct ssx3_scene_light_cache *light_cache;
 struct ssx3_scene_light_regions *light_regions;
 struct ssx3_scene_setting_world *setting_world;
 struct ssx3_scene_setting_query *setting_query;
 int32_t frame;
};
struct ssx3_patch_source_request {
 const struct ssx3_patch_source_object *object;
 const struct ssx3_patch_source_descriptor *descriptor;
 const struct ssx3_patch_source_group *const *groups;
 size_t group_index;
 struct ssx3_patch_binding **bindings;
 size_t binding_count;
 struct ssx3_grid_texture_attachment *binding_owner;struct ssx3_grid_crowd3d *crowd_owner;
 const float *matrix;
 const float (*extra_matrices)[16];
 float blend;
 const float *uv_offset;
 uint32_t flags;
};
/* 1CEEE0: the native scene actor owns every input and state-stack/pool
 * admission for the operation; returns 0 only for real native failure. */
int ssx3_renderer_produce_patch(struct ssx3_renderer *,
 struct ssx3_patch_source_world *,const struct ssx3_patch_source_request *);
#endif
