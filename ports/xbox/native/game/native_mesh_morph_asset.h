#ifndef SSX3_NATIVE_MESH_MORPH_ASSET_H
#define SSX3_NATIVE_MESH_MORPH_ASSET_H
#include "native_mesh_owner.h"
/* Real decoded sparse morph backings, shared when source target spans alias.
 * The scene owner retains them until the mesh's queued consumers retire. */
struct ssx3_mesh_morph_range;
struct ssx3_mesh_morph_asset {
 struct ssx3_mesh_morph_range *ranges;
 size_t range_count;
 struct ssx3_native_mesh *mesh;
};
enum ssx3_mesh_morph_asset_result { SSX3_MORPH_ASSET_OK,SSX3_MORPH_ASSET_INVALID,
 SSX3_MORPH_ASSET_NOMEM,SSX3_MORPH_ASSET_OVERLAP_UNSUPPORTED };
/* 1C2390 target table at base+mesh.offset2C. Mesh counts and external weights
 * are actual actor-owned values; the actor excludes overlapping weight owners. */
enum ssx3_mesh_morph_asset_result ssx3_mesh_morph_asset_open(
 struct ssx3_mesh_morph_asset *,struct ssx3_native_mesh *,const void *base,size_t bytes,
 size_t target_offset,float *weights,size_t weight_count);
void ssx3_mesh_morph_asset_close(struct ssx3_mesh_morph_asset *);
#endif
