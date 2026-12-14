#ifndef SSX3_NATIVE_MESH_MORPH_H
#define SSX3_NATIVE_MESH_MORPH_H
#include <stdint.h>
#include "rendering/geometry/stream_types.h"
/* Loader owns the weight arrays, both vertex buffers and every sparse delta
 * through all enqueued consumers. Vertex indices and sizes are admitted at
 * loading/ownership transfer, before the direct native traversal below. */
struct ssx3_mesh_morph_delta { int16_t xyz[3]; uint16_t vertex; };
struct ssx3_mesh_morph_target { int32_t count; const struct ssx3_mesh_morph_delta *delta; };
struct ssx3_mesh_morph {
    int16_t target_count, vertex_count;
    const float *weights;
    float *previous_weights;
    const struct ssx3_mesh_morph_target *targets;
    float (*positions[2])[3];
    uint32_t active, dirty;
};
void ssx3_mesh_morph_update(struct ssx3_mesh_morph *);
void ssx3_mesh_morph_update_weights(struct ssx3_mesh_morph *,const float *);
struct ssx3_mesh_morph_snapshot;
struct ssx3_mesh_morph_snapshot *ssx3_mesh_morph_snapshot_sample(const struct ssx3_mesh_morph *,const float *,size_t);
struct ssx3_mesh_morph_snapshot *ssx3_mesh_morph_snapshot_create(const struct ssx3_native_stream *);
int ssx3_mesh_morph_snapshot_retain(struct ssx3_mesh_morph_snapshot *);
void ssx3_mesh_morph_snapshot_release(struct ssx3_mesh_morph_snapshot **);
const struct ssx3_native_stream *ssx3_mesh_morph_snapshot_stream(const struct ssx3_mesh_morph_snapshot *);
#endif
