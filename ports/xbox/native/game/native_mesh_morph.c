#include "native_mesh_morph.h"
#include "native_renderer_numeric.h"
#include <string.h>

/* 1BAB40: the owner admits nonnegative counts, two complete float3 buffers,
 * weight and target arrays, and all sparse vertex indices before entry. */
void ssx3_mesh_morph_update(struct ssx3_mesh_morph *mesh)
{
    if (!mesh->target_count) return;
    for (int i=0;i<mesh->target_count;i++) {
        if (!ssx3_native_float_equal(mesh->previous_weights[i],mesh->weights[i])) {
            mesh->dirty=1;
            break;
        }
    }
    if (!mesh->dirty) return;
    mesh->active^=1u;
    memcpy(mesh->previous_weights,mesh->weights,(size_t)mesh->target_count*sizeof(float));
    float (*destination)[3]=mesh->positions[mesh->active];
    memset(destination,0,(size_t)mesh->vertex_count*sizeof *destination);
    for (int i=0;i<mesh->target_count;i++) {
        if (ssx3_native_original_compare_f32(mesh->weights[i],0.0010000000474974513f)!=SSX3_NUM_GREATER) continue;
        float scale=ssx3_native_original_div_f32(mesh->weights[i],256.0f);
        const struct ssx3_mesh_morph_target *target=&mesh->targets[i];
        for (int32_t j=0;j<target->count;j++) {
            const struct ssx3_mesh_morph_delta *d=&target->delta[j];
            for (unsigned axis=0;axis<3;axis++) {
                float delta=ssx3_native_original_i32_f32(d->xyz[axis]);
                destination[d->vertex][axis]=ssx3_native_original_mul_add_f32(delta,scale,destination[d->vertex][axis]);
            }
        }
    }
    mesh->dirty=0;
}
