#ifndef SSX3_NATIVE_MESH_OWNER_H
#define SSX3_NATIVE_MESH_OWNER_H
#include "scene/mesh/morph.h"
#include "rendering/geometry/stream_types.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_game_texture;
struct ssx3_menu_scene_lifetime;
/* Loader admits the entire palette-index prefix and following strip indices,
 * all signed counts, referenced native streams and each actual backing once.
 * The mesh owner and its resources outlive queued command consumers. */
struct ssx3_mesh_part {
    const uint16_t *palette_and_strip_indices;
    size_t palette_and_strip_count;
    int16_t index_count, palette_count;
    /* 1CCF20 consumes base, detail and environment selectors; the two
     * additional source material selectors have separate game consumers. */
    int16_t texture_selector[3];
    int16_t additional_texture_selector[2];
    /* Loader admits this stable renderer-table slot; the current metadata is
     * reloaded at the original producer point after record reservation. */
    struct ssx3_game_texture **primary_texture_slot;
};
struct ssx3_native_mesh {
    struct ssx3_menu_scene_lifetime *lifetime;
    struct ssx3_mesh_morph morph;
    struct ssx3_native_stream *first_stream;
    struct ssx3_mesh_vertex_cache *vertex_cache;
    struct ssx3_native_stream *second_stream[2];
    struct ssx3_native_stream owned_morph_streams[2];
    void *owned_morph_backing;
    float *owned_previous_weights;
    struct ssx3_mesh_morph_target *owned_targets;
    const struct ssx3_mesh_part *parts;
    int16_t part_count;
};
/* Allocate the two real morph backings, or the single shared zero vector
 * when there are no morph targets. The mesh owner destroys them only after
 * queued readers and actual GPU copies have retired. */
int ssx3_native_mesh_targets_open(struct ssx3_native_mesh *,float *weights,
 const struct ssx3_mesh_morph_target *targets);
void ssx3_native_mesh_targets_close(struct ssx3_native_mesh *);
int ssx3_native_mesh_morph_buffers_open(struct ssx3_native_mesh *);
void ssx3_native_mesh_morph_buffers_close(struct ssx3_native_mesh *);
/* Normal-light response evaluates the constant followed by x²/y²/z²,
 * xy/zx/yz, and x/y/z basis terms in that source order. */
struct ssx3_quadratic_lighting {
    float constant[4], squared[3][4], cross_xy_zx_yz[3][4], linear[3][4];
};
/* Each entry is a real 4x4 matrix owned by the renderer palette source. */
struct ssx3_mesh_palette {
    const float (*matrix)[16];
    size_t count;
};
#endif
