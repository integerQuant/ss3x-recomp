#ifndef SSX3_NATIVE_MESH_PALETTE_ASSET_H
#define SSX3_NATIVE_MESH_PALETTE_ASSET_H
#include "native_mesh_hierarchy_asset.h"
#include <stddef.h>
/* 1E400: quaternion and translation to a native pose matrix. */
void ssx3_native_mesh_local_transform(float matrix[16],const float translation[4],const float rotation[4]);
#include <stdint.h>
struct ssx3_mesh_palette_group {
    const struct ssx3_mesh_hierarchy_asset *hierarchy;
    size_t first_matrix;
};
struct ssx3_mesh_palette_asset {
    float (*inverse_bind)[16];
    size_t count;
};
enum ssx3_mesh_palette_result {
    SSX3_MESH_PALETTE_OK,
    SSX3_MESH_PALETTE_INVALID,
    SSX3_MESH_PALETTE_NOMEM
};
/* 20A980–20AAF6. Groups and their decoded nodes are admitted by the scene
 * owner and retained for this operation. Parent matrices must already have
 * been published in source order; uninitialized references are not invented. */
enum ssx3_mesh_palette_result ssx3_mesh_palette_build(
    struct ssx3_mesh_palette_asset *, const struct ssx3_mesh_palette_group *,
    size_t group_count, size_t matrix_count, const float zero_vector[4]);
void ssx3_mesh_palette_close(struct ssx3_mesh_palette_asset *);
#endif
