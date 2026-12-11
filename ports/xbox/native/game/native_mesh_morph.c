#include "native_mesh_morph.h"
#include "native_renderer_numeric.h"
#include <string.h>
#include <stdlib.h>
#include <stdatomic.h>

/* 1BAB40: the owner admits nonnegative counts, two complete float3 buffers,
 * weight and target arrays, and all sparse vertex indices before entry. */
void ssx3_mesh_morph_update_weights(struct ssx3_mesh_morph *mesh,const float *weights)
{
    if (!mesh->target_count) return;
    for (int i=0;i<mesh->target_count;i++) {
        if (!ssx3_native_float_equal(mesh->previous_weights[i],weights[i])) {
            mesh->dirty=1;
            break;
        }
    }
    if (!mesh->dirty) return;
    mesh->active^=1u;
    memcpy(mesh->previous_weights,weights,(size_t)mesh->target_count*sizeof(float));
    float (*destination)[3]=mesh->positions[mesh->active];
    memset(destination,0,(size_t)mesh->vertex_count*sizeof *destination);
    for (int i=0;i<mesh->target_count;i++) {
        if (ssx3_native_original_compare_f32(weights[i],0.0010000000474974513f)!=SSX3_NUM_GREATER) continue;
        float scale=ssx3_native_original_div_f32(weights[i],256.0f);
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

void ssx3_mesh_morph_update(struct ssx3_mesh_morph *mesh)
{ssx3_mesh_morph_update_weights(mesh,mesh->weights);}
struct ssx3_mesh_morph_snapshot { _Atomic size_t refs;struct ssx3_native_stream stream;unsigned char data[]; };
struct ssx3_mesh_morph_snapshot *ssx3_mesh_morph_snapshot_create(const struct ssx3_native_stream *stream)
{
 if(!stream||!stream->bytes||stream->size>SIZE_MAX-sizeof(struct ssx3_mesh_morph_snapshot))return NULL;
 struct ssx3_mesh_morph_snapshot *p=malloc(sizeof *p+stream->size);if(!p)return NULL;
 atomic_init(&p->refs,1);p->stream=(struct ssx3_native_stream){p->data,stream->size};memcpy(p->data,stream->bytes,stream->size);return p;
}
int ssx3_mesh_morph_snapshot_retain(struct ssx3_mesh_morph_snapshot *p)
{
 if(!p)return 0;size_t n=atomic_load_explicit(&p->refs,memory_order_relaxed);
 while(n&&n<SIZE_MAX)if(atomic_compare_exchange_weak_explicit(&p->refs,&n,n+1,memory_order_relaxed,memory_order_relaxed))return 1;
 return 0;
}
void ssx3_mesh_morph_snapshot_release(struct ssx3_mesh_morph_snapshot **slot)
{
 if(!slot||!*slot)return;struct ssx3_mesh_morph_snapshot *p=*slot;*slot=NULL;
 if(atomic_fetch_sub_explicit(&p->refs,1,memory_order_acq_rel)==1)free(p);
}
const struct ssx3_native_stream *ssx3_mesh_morph_snapshot_stream(const struct ssx3_mesh_morph_snapshot *p)
{return p?&p->stream:NULL;}
