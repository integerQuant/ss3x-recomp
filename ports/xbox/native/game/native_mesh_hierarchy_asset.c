#include "native_mesh_hierarchy_asset.h"
#include <stdlib.h>
#include <string.h>

static uint16_t read_u16(const unsigned char *p)
{
    return (uint16_t)((uint16_t)p[0] | (uint16_t)((uint16_t)p[1] << 8));
}
static int16_t read_i16(const unsigned char *p)
{
    uint16_t u = read_u16(p);
    int16_t result;
    memcpy(&result, &u, sizeof result);
    return result;
}
static float read_float(const unsigned char *p)
{
    uint32_t u = (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
        ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    float result;
    memcpy(&result, &u, sizeof result);
    return result;
}
void ssx3_mesh_hierarchy_close(struct ssx3_mesh_hierarchy_asset *asset)
{
    if (!asset) return;
    free(asset->nodes);
    asset->nodes = NULL;
    asset->count = 0;
    asset->source_base = NULL;
    asset->source_offset = 0;
}
enum ssx3_mesh_hierarchy_result ssx3_mesh_hierarchy_decode(
    struct ssx3_mesh_hierarchy_asset *out, const void *base, size_t bytes,
    size_t offset, int16_t count)
{
    if (!out || out->nodes || out->count || out->source_base || !base || count < 0 ||
        offset > bytes || (size_t)count > (bytes - offset) / 80)
        return SSX3_MESH_HIERARCHY_INVALID;
    size_t n = (size_t)count;
    struct ssx3_mesh_hierarchy_node *nodes = n ? malloc(n * sizeof *nodes) : NULL;
    if (n && !nodes) return SSX3_MESH_HIERARCHY_NOMEM;
    const unsigned char *source = base;
    for (size_t i = 0; i < n; ++i) {
        const unsigned char *p = source + offset + i * 80;
        const unsigned char *end=memchr(p,0,16);
        if(!end){free(nodes);return SSX3_MESH_HIERARCHY_INVALID;}
        size_t name_bytes=(size_t)(end-p)+1;
        memcpy(nodes[i].name,p,name_bytes);
        nodes[i].source_group = read_i16(p + 0x10);
        nodes[i].parent = read_i16(p + 0x12);
        nodes[i].flags = read_u16(p + 0x14);
        nodes[i].animation_relative_node = read_i16(p + 0x16);
        memcpy(nodes[i].rotation_mapping,p + 0x18,4);
        for (size_t j = 0; j < 4; ++j)
            nodes[i].animation_scale[j] = read_float(p + 0x40 + j * 4);
        for (size_t j = 0; j < 8; ++j)
            nodes[i].transform_inputs[j / 4][j % 4] = read_float(p + 0x20 + j * 4);
    }
    out->nodes = nodes;
    out->count = n;
    out->source_base = base;
    out->source_offset = offset;
    return SSX3_MESH_HIERARCHY_OK;
}
enum ssx3_mesh_hierarchy_result ssx3_mesh_hierarchy_rebase(
    struct ssx3_mesh_hierarchy_asset *asset,const uint32_t *offsets,size_t count)
{
    if(!asset || !asset->source_base || (asset->count && !asset->nodes))
        return SSX3_MESH_HIERARCHY_INVALID;
    for(size_t i=0;i<asset->count;i++) {
        struct ssx3_mesh_hierarchy_node *node=&asset->nodes[i];
        if(node->parent>=0 && (node->source_group<0 || !offsets ||
                              (size_t)node->source_group>=count))
            return SSX3_MESH_HIERARCHY_INVALID;
    }
    for(size_t i=0;i<asset->count;i++) {
        struct ssx3_mesh_hierarchy_node *node=&asset->nodes[i];
        if(node->parent>=0) {
            uint16_t parent=(uint16_t)((uint16_t)node->parent+
                                      (uint16_t)offsets[node->source_group]);
            memcpy(&node->parent,&parent,sizeof parent);
        }
    }
    return SSX3_MESH_HIERARCHY_OK;
}
enum ssx3_mesh_hierarchy_result ssx3_mesh_hierarchy_open(
    struct ssx3_mesh_hierarchy_asset *out,const void *base,size_t bytes,size_t offset,
    int16_t count,const uint32_t *offsets,size_t offset_count)
{
    enum ssx3_mesh_hierarchy_result r=ssx3_mesh_hierarchy_decode(out,base,bytes,offset,count);
    if(r!=SSX3_MESH_HIERARCHY_OK)return r;
    r=ssx3_mesh_hierarchy_rebase(out,offsets,offset_count);
    if(r!=SSX3_MESH_HIERARCHY_OK)ssx3_mesh_hierarchy_close(out);
    return r;
}

int32_t ssx3_mesh_hierarchy_find_name(const struct ssx3_mesh_hierarchy_asset *asset,const char *name)
{
    if(!asset||!name||asset->count>INT32_MAX)return -1;
    for(size_t i=0;i<asset->count;i++)
        if(strcmp(asset->nodes[i].name,name)==0)return (int32_t)i;
    return -1;
}
