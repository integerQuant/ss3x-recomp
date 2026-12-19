#ifndef SSX3_NATIVE_PATCH_MODEL_ASSET_H
#define SSX3_NATIVE_PATCH_MODEL_ASSET_H
#include "scene/patches/model_submit.h"
#include "scene/patches/group_asset.h"
#include "scene/patches/tile_registry.h"
#include "scene/assets/world_resource_slots.h"
struct ssx3_patch_material;struct ssx3_renderer_owner;
/* The live world actor owns these actual section collections. Model material
 * references are resolved exactly once at type-2 publication from kind 0. */
struct ssx3_patch_world_sections {
 struct ssx3_world_resource_collection *section[256];
};
struct ssx3_patch_model_asset {
 struct ssx3_patch_model model;
 struct ssx3_patch_model_part *parts;
 float (*matrices)[16];
 const struct ssx3_patch_source_group **groups;
 struct ssx3_patch_group_asset *owned_groups;
 struct ssx3_patch_binding **bindings;
 size_t binding_count,owned_group_count,queued_readers,dependent_readers;
 struct ssx3_patch_material **material_owners;size_t material_owner_count;
 struct ssx3_renderer_owner *crowd2d_binding_owner; /* one actual model loan */
 uint32_t source_key; /*1D8150: original model word +0. */
 uint64_t model_generation;
};
enum ssx3_patch_model_decode_result { SSX3_PATCH_MODEL_OK,SSX3_PATCH_MODEL_INVALID,
 SSX3_PATCH_MODEL_NOMEM,SSX3_PATCH_MODEL_SECONDARY_UNSUPPORTED,
 SSX3_PATCH_MODEL_MATERIAL_UNSUPPORTED };
/* Source bytes are the actual type-2 section allocation, not an Xbox address.
 * World publication retains each resolved kind-0 material with this model;
 * direct component decoding borrows it from the supplied collections. The
 * renderer registry owns the logical key. Command roots retain published model
 * backing; close requires all queued readers to have retired. */
enum ssx3_patch_model_decode_result ssx3_patch_model_decode(
 struct ssx3_patch_model_asset *,const void *,size_t,
 const struct ssx3_patch_world_sections *,struct ssx3_patch_tile_registry *,
 const float identity[16]);
/* A published owner must join queued_readers before close; a live loan leaves
 * this owner intact so its caller can retry after actual bank retirement. */
int ssx3_patch_model_crowd_binding_ready(const struct ssx3_patch_model_asset *);
int ssx3_patch_strip_admit_beam_topology(struct ssx3_patch_strip *);
int ssx3_patch_strip_classify_beam(struct ssx3_patch_strip *,uint64_t model_generation,
 const struct ssx3_patch_tile *primary,const struct ssx3_patch_tile *normal_color,
 uint32_t first_vertex,uint32_t normal_first_vertex);
void ssx3_patch_model_close(struct ssx3_patch_model_asset *);
#endif
