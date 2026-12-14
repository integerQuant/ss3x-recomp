#ifndef SSX3_NATIVE_MENU_MESH_SCENE_H
#define SSX3_NATIVE_MENU_MESH_SCENE_H
#include "frontend/scenes/mesh_owner.h"
#include "scene/mesh/palette_asset.h"
#include "services/io/scene_backing.h"
#include "player/presentation/menu_physics_pose.h"
/* Each call is a real mesh/header pair and its scene-owned weight span. */
struct ssx3_menu_mesh_call {
    struct ssx3_scene_asset_entry *asset;
    size_t header;
    struct ssx3_scene_backing *backing; /* owned by the scene */
    struct ssx3_menu_mesh_owner mesh;
    struct ssx3_mesh_hierarchy_asset *hierarchy_ref;
    struct ssx3_mesh_influence_view *local_influences;
    size_t local_count;
};
struct ssx3_menu_mesh_scene_group {
    int32_t sort_key;
    unsigned char draw_enabled[4];
    size_t selected_variant;
    size_t first_matrix,first_weight;
    int32_t morph_weight_count,weight_group;
    uint32_t *animation_scalar_map;
    size_t animation_scalar_count;
    uint32_t animation_scalar_max;
    uint64_t matrix_mask;
    struct ssx3_menu_mesh_call *passes[4];
    size_t pass_count[4];
    /* The actual group hierarchy is retained independently of mesh variants. */
    struct ssx3_mesh_hierarchy_asset *hierarchy;
    struct ssx3_scene_backing *canonical_backing;
};
struct ssx3_menu_hierarchy_lease;
struct ssx3_menu_pose_snapshot;
struct ssx3_menu_pose_origin;
struct ssx3_menu_mesh_scene {
    struct ssx3_menu_mesh_scene_group *groups;
    size_t group_count,group_capacity,group_initial_weight_capacity;
    /* 209530 initializes this live scene scale; pose and particle consumers share it. */
    float scale[4];
    int separate_variants;
    uint32_t material_selector;
    size_t variant_count;
    const struct ssx3_texture_asset_collection *const *collections;
    size_t collection_count;
    struct ssx3_mesh_influence_view *shared_influences[4];
    size_t shared_count[4];
    struct ssx3_mesh_palette_asset inverse_bind;
    float (*pose_current)[16],(*scaled_pose)[16];
    float (*bone_transforms)[8],(*bone_positions)[4],(*bone_rotations)[4];
    uint32_t *bone_channel_offsets;
    size_t pose_count;
    struct ssx3_menu_pose_snapshot *pose_snapshot,*previous_pose_snapshot;
    struct ssx3_menu_physics_history physics_history;
    struct ssx3_menu_pose_origin *pose_origin;
    uint64_t pose_generation,matrix_generation;
    int pose_error;
    unsigned pose_pending;
    float *weights;
    unsigned char *weight_initialized;
    size_t weight_count;
    uint64_t matrix_mask;
    /* 209C70 mask for the original optional animation filter. */
    uint64_t animation_update_mask;
    struct ssx3_texture_registry_entry *saved_texture_cache;
    size_t saved_texture_count;
    struct ssx3_menu_hierarchy_lease *hierarchies;
    size_t hierarchy_count,hierarchy_capacity;
    struct ssx3_scene_backing **mesh_backings;
    size_t mesh_backing_count,mesh_backing_capacity;
    int ready;
};
/* The original 20E690 allocation consists of a copied header followed by
 * decompressed data; all offsets in that header address the latter. */
static inline int ssx3_menu_mesh_call_span(const struct ssx3_menu_mesh_call *call,
 const unsigned char **header,unsigned char **data,size_t *size)
{
 if(call->backing) {
  size_t n=ssx3_scene_backing_size(call->backing);
  unsigned char *p=ssx3_scene_backing_data(call->backing);
  if(!p||n<0x1c0)return 0;
  *header=p;*data=p+0x1c0;*size=n-0x1c0;return 1;
 }
 if(!call->asset||call->asset->state!=1||!call->asset->bytes||
    call->header>call->asset->allocation_size||
    call->asset->allocation_size-call->header<0x1be)return 0;
 *header=call->asset->bytes+call->header;*data=call->asset->bytes;
 *size=call->asset->allocation_size;return 1;
}
/* 209530 constructs a real empty scene, before group/asset loading. */
int ssx3_menu_mesh_scene_construct(struct ssx3_menu_mesh_scene **);
/* 2097E0 prepares 100 actual group owners with initial weight capacity 15. */
int ssx3_menu_mesh_scene_initialize_groups(struct ssx3_menu_mesh_scene *);
int ssx3_menu_mesh_scene_initialize_groups_capacity(struct ssx3_menu_mesh_scene *,size_t,size_t);
enum ssx3_menu_mesh_scene_result { SSX3_MENU_SCENE_OK,SSX3_MENU_SCENE_INVALID,
    SSX3_MENU_SCENE_NOMEM,SSX3_MENU_SCENE_MESH_FAILED,SSX3_MENU_SCENE_PALETTE_FAILED };
/* 20A200's four passes. The scene actor supplies real groups, group offsets,
 * entry backings and weights; it serializes this operation with eviction,
 * draw submission and renderer state. Its admitted groups must have unique
 * keys whose subtraction cannot overflow (the original qsort comparator is
 * signed 32-bit subtraction). Failure preserves all actual partial owners. */
enum ssx3_menu_mesh_scene_result ssx3_menu_mesh_scene_load(
    struct ssx3_menu_mesh_scene *,struct ssx3_renderer *,
    struct ssx3_texture_registry *,const int32_t environment[10],
    const float zero_vector[4],
    struct ssx3_texture_load_outcome *,int32_t *partial_texture);
/* Only after original actor joins and the bank's queued CPU readers retire. */
void ssx3_menu_mesh_scene_close(struct ssx3_menu_mesh_scene *);
#endif
