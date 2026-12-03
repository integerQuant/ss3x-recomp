#ifndef SSX3_NATIVE_MESH_HIERARCHY_ASSET_H
#define SSX3_NATIVE_MESH_HIERARCHY_ASSET_H
#include <stddef.h>
#include <stdint.h>
/* The scene's 20A200 matrix-palette construction reads these two source
 * vectors and the rebased parent. Other node consumers remain unconverted. */
struct ssx3_mesh_hierarchy_node {
    /* The source lookup compares the live node name with an admitted C string. */
    char name[16];
    int16_t source_group;
    int16_t parent;
    uint16_t flags;
    int16_t animation_relative_node;
    uint8_t rotation_mapping[4];
    float animation_scale[4];
    float transform_inputs[2][4];
};
struct ssx3_mesh_hierarchy_asset {
    struct ssx3_mesh_hierarchy_node *nodes;
    size_t count;
    const void *source_base;
    size_t source_offset;
};
enum ssx3_mesh_hierarchy_result {
    SSX3_MESH_HIERARCHY_OK,
    SSX3_MESH_HIERARCHY_INVALID,
    SSX3_MESH_HIERARCHY_NOMEM
};
/* Decode once per actual source range, then share this owner with every
 * mesh and group that refers to the same nodes. */
enum ssx3_mesh_hierarchy_result ssx3_mesh_hierarchy_decode(
    struct ssx3_mesh_hierarchy_asset *,const void *,size_t,size_t,int16_t);
enum ssx3_mesh_hierarchy_result ssx3_mesh_hierarchy_rebase(
    struct ssx3_mesh_hierarchy_asset *,const uint32_t *,size_t);
/* Decode the 80-byte nodes at base+mesh.offset24. Apply the actual 16-bit
 * parent rebasing from 1C242A, using the scene actor's admitted group offsets.
 * The actor must establish that node bytes do not alias any live mutation. */
enum ssx3_mesh_hierarchy_result ssx3_mesh_hierarchy_open(
    struct ssx3_mesh_hierarchy_asset *, const void *base, size_t bytes,
    size_t offset, int16_t count, const uint32_t *group_offsets,
    size_t group_count);
/* 209CB0 within the already selected group: source returns -1 on a miss. */
int32_t ssx3_mesh_hierarchy_find_name(const struct ssx3_mesh_hierarchy_asset *,const char *);
void ssx3_mesh_hierarchy_close(struct ssx3_mesh_hierarchy_asset *);
#endif
