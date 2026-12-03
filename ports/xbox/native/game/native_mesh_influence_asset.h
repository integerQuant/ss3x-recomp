#ifndef SSX3_NATIVE_MESH_INFLUENCE_ASSET_H
#define SSX3_NATIVE_MESH_INFLUENCE_ASSET_H
#include "native_mesh_influence.h"
struct ssx3_mesh_influence_descriptor {
 struct ssx3_mesh_influence_view view;
 uint32_t mapped_index;
};
struct ssx3_mesh_influence_range;
struct ssx3_mesh_influence_asset {
 struct ssx3_mesh_influence_descriptor *descriptors;size_t count;
 struct ssx3_mesh_influence_range *ranges;size_t range_count;
};
struct ssx3_mesh_local_influences {
 struct ssx3_mesh_influence_view *entries;size_t count,capacity;
};
enum ssx3_mesh_influence_asset_result { SSX3_INFLUENCE_ASSET_OK,
 SSX3_INFLUENCE_ASSET_INVALID,SSX3_INFLUENCE_ASSET_NOMEM,
 SSX3_INFLUENCE_ASSET_OVERLAP_UNSUPPORTED,SSX3_INFLUENCE_ASSET_TAIL_UNSUPPORTED };
/* Decode shared authored lanes into scene-owned native storage. Packed cache
 * bytes remain immutable; the scene retains native lanes through every consumer. */
enum ssx3_mesh_influence_asset_result ssx3_mesh_influence_asset_decode(
 struct ssx3_mesh_influence_asset *,const void *base,size_t bytes,size_t table,int16_t count);
void ssx3_mesh_influence_asset_close(struct ssx3_mesh_influence_asset *);
/* Rebase the admitted palette bytes and deduplicate exact authored lanes.
 * Earlier mutations remain owned on failure; no lossy Xbox cache is used. */
enum ssx3_mesh_influence_asset_result ssx3_mesh_influence_asset_apply(
 struct ssx3_mesh_influence_asset *,struct ssx3_mesh_local_influences *,const uint32_t *bone_offsets,size_t offset_count);
#endif
