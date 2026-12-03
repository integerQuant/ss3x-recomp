#ifndef SSX3_NATIVE_MESH_PARTS_ASSET_H
#define SSX3_NATIVE_MESH_PARTS_ASSET_H
#include "native_mesh_material_load.h"
#include "native_mesh_influence_asset.h"
struct ssx3_mesh_index_range;
struct ssx3_mesh_parts_asset {
 struct ssx3_native_mesh *mesh;
 struct ssx3_mesh_part *parts;
 char (*names)[5][4];
 const unsigned char **auxiliary;
 struct ssx3_mesh_index_range *ranges;
 size_t part_count,range_count;
};
enum ssx3_mesh_parts_result { SSX3_MESH_PARTS_OK,SSX3_MESH_PARTS_INVALID,
 SSX3_MESH_PARTS_NOMEM,SSX3_MESH_PARTS_OVERLAP_UNSUPPORTED,SSX3_MESH_PARTS_EFFECT_FAILED };
/* Admission for base+mesh.offset38: retain one native backing for each
 * overlapping aligned source index range. The scene owns it through queued
 * consumers. Auxiliary references retain the actual scene backing; their
 * consumer must establish each accessed range at its operation admission. */
enum ssx3_mesh_parts_result ssx3_mesh_parts_decode(struct ssx3_mesh_parts_asset *,
 struct ssx3_native_mesh *,const void *base,size_t bytes,size_t table,int16_t part_count);
/* 1C2582–1C2656: resolve each live material then remap that part's prefix.
 * Earlier real texture and palette mutations remain owned on failure. */
enum ssx3_mesh_parts_result ssx3_mesh_parts_apply(struct ssx3_mesh_parts_asset *,
 struct ssx3_renderer *,struct ssx3_texture_registry *,
 const struct ssx3_mesh_influence_asset *,const int32_t environment[10],
 struct ssx3_texture_load_outcome *,int32_t *partial_texture);
/* Only after actual bank readers/copies have retired. */
void ssx3_mesh_parts_close(struct ssx3_mesh_parts_asset *);
#endif
