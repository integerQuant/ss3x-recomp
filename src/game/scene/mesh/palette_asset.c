#include "scene/mesh/palette_asset.h"
#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include <stdlib.h>
#include <string.h>

/* 1E400: every named intermediate below corresponds to its own F32 store. */
void ssx3_native_mesh_local_transform(float m[16], const float translation[4],
                            const float rotation[4])
{
    float x=rotation[0], y=rotation[1], z=rotation[2], w=rotation[3];
    float x2=ssx3_native_original_add_f32(x,x);
    float y2=ssx3_native_original_add_f32(y,y);
    float z2=ssx3_native_original_add_f32(z,z);
    float xx=ssx3_native_original_mul_f32(x2,x);
    float xy=ssx3_native_original_mul_f32(y2,x);
    float xz=ssx3_native_original_mul_f32(z2,x);
    float yy=ssx3_native_original_mul_f32(y2,y);
    float yz=ssx3_native_original_mul_f32(z2,y);
    float zz=ssx3_native_original_mul_f32(z2,z);
    float wx=ssx3_native_original_mul_f32(x2,w);
    float wy=ssx3_native_original_mul_f32(y2,w);
    float wz=ssx3_native_original_mul_f32(z2,w);
    m[3]=0.0f;m[7]=0.0f;m[11]=0.0f;
    m[0]=ssx3_native_original_sub_sub_f32(1.0f,yy,zz);
    m[1]=ssx3_native_original_add_f32(wz,xy);
    m[2]=ssx3_native_original_sub_f32(xz,wy);
    m[4]=ssx3_native_original_sub_f32(xy,wz);
    float diagonal=ssx3_native_original_sub_f32(1.0f,xx);
    m[5]=ssx3_native_original_sub_f32(diagonal,zz);
    m[6]=ssx3_native_original_add_f32(wx,yz);
    m[8]=ssx3_native_original_add_f32(wy,xz);
    m[9]=ssx3_native_original_sub_f32(yz,wx);
    m[10]=ssx3_native_original_sub_f32(diagonal,yy);
    memcpy(m+12,translation,3*sizeof(float));m[15]=1.0f;
}
void ssx3_mesh_palette_close(struct ssx3_mesh_palette_asset *asset)
{
    if(!asset)return;
    free(asset->inverse_bind);asset->inverse_bind=NULL;asset->count=0;
}
enum ssx3_mesh_palette_result ssx3_mesh_palette_build(
    struct ssx3_mesh_palette_asset *out, const struct ssx3_mesh_palette_group *groups,
    size_t group_count, size_t matrix_count, const float zero_vector[4])
{
    if(!out || out->inverse_bind || out->count || !zero_vector ||
       (group_count && !groups) || matrix_count>SIZE_MAX/sizeof *out->inverse_bind)
        return SSX3_MESH_PALETTE_INVALID;
    float (*matrices)[16]=matrix_count?malloc(matrix_count*sizeof *matrices):NULL;
    unsigned char *ready=matrix_count?calloc(matrix_count,1):NULL;
    if(matrix_count && (!matrices || !ready)) {
        free(matrices);free(ready);return SSX3_MESH_PALETTE_NOMEM;
    }
    /* Admission validates actual source-order parents and destination spans
     * before any FP work or output publication. */
    for(size_t g=0;g<group_count;g++) {
        const struct ssx3_mesh_hierarchy_asset *h=groups[g].hierarchy;
        if(!h || (h->count && !h->nodes) || groups[g].first_matrix>matrix_count ||
           h->count>matrix_count-groups[g].first_matrix)goto invalid;
        for(size_t i=0;i<h->count;i++) {
            size_t dst=groups[g].first_matrix+i;
            int16_t parent=h->nodes[i].parent;
            if(ready[dst] || (parent>=0 && ((size_t)parent>=matrix_count || !ready[(size_t)parent])))
                goto invalid;
            ready[dst]=1;
        }
    }
    for(size_t i=0;i<matrix_count;i++)if(!ready[i])goto invalid;
    for(size_t g=0;g<group_count;g++) {
        const struct ssx3_mesh_hierarchy_asset *h=groups[g].hierarchy;
        for(size_t i=0;i<h->count;i++) {
            const struct ssx3_mesh_hierarchy_node *node=&h->nodes[i];
            float local[16];
            ssx3_native_mesh_local_transform(local,node->transform_inputs[0],node->transform_inputs[1]);
            size_t dst=groups[g].first_matrix+i;
            if(node->parent>=0) {
                memcpy(matrices[dst],matrices[(size_t)node->parent],sizeof local);
                ssx3_native_matrix_multiply(matrices[dst],local);
            } else memcpy(matrices[dst],local,sizeof local);
        }
    }
    for(size_t i=0;i<matrix_count;i++)ssx3_native_matrix_rigid_inverse(matrices[i],zero_vector);
    free(ready);out->inverse_bind=matrices;out->count=matrix_count;
    return SSX3_MESH_PALETTE_OK;
invalid:
    free(ready);free(matrices);return SSX3_MESH_PALETTE_INVALID;
}
