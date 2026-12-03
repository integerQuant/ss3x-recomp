#ifndef SSX3_NATIVE_MENU_MESH_OWNER_H
#define SSX3_NATIVE_MENU_MESH_OWNER_H
#include "native_mesh_owner.h"
#include "native_mesh_hierarchy_asset.h"
#include "native_mesh_influence_asset.h"
#include "native_mesh_morph_asset.h"
#include "native_mesh_parts_asset.h"
#include "native_scene_asset_owner.h"
/* The scene actor owns this object. Source bytes are borrowed from a real
 * asset backing or from the scene's extracted mesh backing; local influence
 * descriptors and queued readers must retire before either owner closes. */
struct ssx3_menu_mesh_owner {
    struct ssx3_scene_asset_entry *asset;
    struct ssx3_native_mesh mesh;
    struct ssx3_native_stream first_stream;
    struct ssx3_mesh_hierarchy_asset hierarchy;
    struct ssx3_mesh_hierarchy_asset *hierarchy_ref;
    struct ssx3_mesh_influence_asset influences;
    struct ssx3_mesh_morph_asset morph;
    struct ssx3_mesh_parts_asset parts;
    int started,ready;
};
enum ssx3_menu_mesh_result {
    SSX3_MENU_MESH_OK, SSX3_MENU_MESH_INVALID,
    SSX3_MENU_MESH_HIERARCHY_FAILED, SSX3_MENU_MESH_INFLUENCE_FAILED,
    SSX3_MENU_MESH_MORPH_FAILED, SSX3_MENU_MESH_PARTS_FAILED,
    SSX3_MENU_MESH_STREAM_FAILED
};
/* 1C2390 called from 20A200. Asset bytes, native group offsets, weights and
 * local influence storage belong to the same scene actor. The actor admits the
 * actual non-aliasing serialized spans before this operation and holds their
 * backing through all mesh consumers. Once admitted, failure retains partial
 * owners/effects and requires close before a new open. */
enum ssx3_menu_mesh_result ssx3_menu_mesh_open(
    struct ssx3_menu_mesh_owner *,struct ssx3_scene_asset_entry *,size_t header,
    struct ssx3_mesh_hierarchy_asset *shared_hierarchy,
    const uint32_t *group_offsets,size_t group_count,float *weights,size_t weight_count,
    struct ssx3_mesh_local_influences *,
    struct ssx3_renderer *,struct ssx3_texture_registry *,const int32_t environment[10],
    struct ssx3_texture_load_outcome *,int32_t *partial_texture);
/* The header and payload can be separate spans of one scene-owned allocation. */
enum ssx3_menu_mesh_result ssx3_menu_mesh_open_span(
    struct ssx3_menu_mesh_owner *,const unsigned char *header,
    unsigned char *data,size_t size,
    struct ssx3_mesh_hierarchy_asset *shared_hierarchy,
    const uint32_t *group_offsets,size_t group_count,float *weights,size_t weight_count,
    struct ssx3_mesh_local_influences *,
    struct ssx3_renderer *,struct ssx3_texture_registry *,const int32_t environment[10],
    struct ssx3_texture_load_outcome *,int32_t *partial_texture);
/* Caller joins the actual scene actor and retires queued CPU readers first. */
void ssx3_menu_mesh_close(struct ssx3_menu_mesh_owner *);
#endif
