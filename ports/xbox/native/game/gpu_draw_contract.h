#ifndef SSX3_GPU_DRAW_CONTRACT_H
#define SSX3_GPU_DRAW_CONTRACT_H
#include <stddef.h>
#include <stdint.h>
#include "gpu_texture.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SSX3_GPU_DRAW_MAX_RESOURCES 16u
#define SSX3_GPU_DRAW_MAX_ATTRIBUTES 16u
#define SSX3_GPU_DRAW_MAX_SNAPSHOTS 8u
#define SSX3_GPU_DRAW_MAX_LEASES 32u
#define SSX3_GPU_DRAW_NATIVE_RECORD_V1 1u
#define SSX3_GPU_DRAW_TRIANGLE_LIST 1u
#define SSX3_GPU_DRAW_PIXEL_RECORD_ONLY 1u

typedef struct ssx3_gpu_draw_owner ssx3_gpu_draw_owner;
enum ssx3_gpu_draw_status {
    SSX3_GPU_DRAW_OK, SSX3_GPU_DRAW_ARGUMENT, SSX3_GPU_DRAW_UNSUPPORTED,
    SSX3_GPU_DRAW_GEOMETRY, SSX3_GPU_DRAW_SPAN, SSX3_GPU_DRAW_IDENTITY,
    SSX3_GPU_DRAW_LIMIT, SSX3_GPU_DRAW_NOMEM, SSX3_GPU_DRAW_BUSY,
    SSX3_GPU_DRAW_STALE
};
enum ssx3_gpu_draw_resource_kind {
    SSX3_GPU_DRAW_VERTEX = 1, SSX3_GPU_DRAW_INDEX, SSX3_GPU_DRAW_TEXTURE,
    SSX3_GPU_DRAW_COLOR_STORAGE, SSX3_GPU_DRAW_DEPTH_STORAGE
};
/* Native wire/container types, NOT NV2A register values or pixel semantics.
 * U16/U32/F32 identify little-endian raw words; no float conversion occurs.
 * RAW1..4 textures use the accepted raw geometry helper. DXT uses only the
 * accepted packed2D pinned-xemu decoder subset. Color/depth storage is RAW4;
 * no color/depth interpretation, draw execution or write is granted. */
enum ssx3_gpu_draw_format {
    SSX3_GPU_DRAW_U8 = 1, SSX3_GPU_DRAW_U16LE, SSX3_GPU_DRAW_U32LE,
    SSX3_GPU_DRAW_F32LE, SSX3_GPU_DRAW_RAW1 = 11, SSX3_GPU_DRAW_RAW2,
    SSX3_GPU_DRAW_RAW3, SSX3_GPU_DRAW_RAW4,
    SSX3_GPU_DRAW_DXT1 = 21, SSX3_GPU_DRAW_DXT3, SSX3_GPU_DRAW_DXT5
};
struct ssx3_gpu_draw_bytes { const void *data; size_t bytes; };
struct ssx3_gpu_draw_resource {
    uint64_t identity;
    unsigned kind, format;
    struct ssx3_gpu_texture_geometry geometry;
    struct ssx3_gpu_draw_bytes source;
};
struct ssx3_gpu_draw_attribute {
    unsigned slot, resource, format;
    size_t offset, stride, element_bytes;
};
/* Native caller's reviewed immutable catalogue entry. Identity is a native
 * catalogue token, NOT a cryptographic digest or title usage claim. Matching
 * requires equality of every program byte, length, ID and input slot mask.
 * Supplying this entry does not establish NV2A opcode/pixel correctness. */
struct ssx3_gpu_draw_known_program {
    uint64_t identity;
    uint32_t input_mask;
    struct ssx3_gpu_draw_bytes words;
};
struct ssx3_gpu_draw_input {
    unsigned profile, primitive, pixel_profile, flags;
    uint64_t source_generation, program_identity;
    struct ssx3_gpu_draw_bytes program_words, constants;
    const struct ssx3_gpu_draw_known_program *known_program;
    uint32_t vertex_count, index_count;
    unsigned index_resource, color_resource, depth_resource;
    /* UINT32_MAX means absent index/depth. Color storage is required. */
    unsigned resource_count, attribute_count;
    struct ssx3_gpu_draw_resource resources[SSX3_GPU_DRAW_MAX_RESOURCES];
    struct ssx3_gpu_draw_attribute attributes[SSX3_GPU_DRAW_MAX_ATTRIBUTES];
};
/* Immutable copied representation. Pointers are valid ONLY while holding the
 * exact registered lease slot. They must never be written/cast to mutable,
 * retained after release, or used to imply guest/physical/bus access. */
struct ssx3_gpu_draw_view {
    uint64_t source_generation, program_identity;
    /* input_mask is the validated set of available bound attribute slots;
     * runtime vertex decoding independently derives the required subset. */
    uint32_t vertex_count, index_count, input_mask;
    unsigned index_resource, color_resource, depth_resource;
    unsigned resource_count, attribute_count;
    struct ssx3_gpu_draw_bytes program_words, constants;
    struct ssx3_gpu_draw_resource resources[SSX3_GPU_DRAW_MAX_RESOURCES];
    struct ssx3_gpu_draw_attribute attributes[SSX3_GPU_DRAW_MAX_ATTRIBUTES];
};
/* Non-copyable native owner/lease descriptors. Slots stay alive at the same
 * address with all fields unchanged until their exact matching teardown.
 * Copied/foreign/modified/stale slots carry no retain/release authority. */
struct ssx3_gpu_draw_snapshot { uint64_t owner_generation, snapshot_id; };
struct ssx3_gpu_draw_lease {
    const struct ssx3_gpu_draw_view *data;
    uint64_t owner_generation, snapshot_id, lease_id;
};

/* Native source spans must be actual readable stable nonwrapping buffers for
 * the entire construction call; caller serializes mutation/unmapping and may
 * hold Q1 retain_committed/release_view across this call. Host numeric checks
 * cannot validate hostile pointers or acquisition atomicity. No source pointer
 * survives successful construction; all bytes/metadata are privately copied.
 * All output slots are vacant, valid native storage disjoint from input/owner
 * internals. APIs trylock; callers serialize slot mutation and pool lifetime.
 * Any failed constructor leaves the vacant snapshot unchanged. */
enum ssx3_gpu_draw_status ssx3_gpu_draw_owner_create(ssx3_gpu_draw_owner **out,
                                                  size_t maximum_copied_bytes);
/* Runtime admission copies the actual supplied program and derives available
 * inputs from validated attribute slots; no catalogue entry is read. The vertex
 * executor independently decodes the copied program and refuses unsupported
 * opcodes, unsafe inputs or a mismatch with the actual available slots. */
enum ssx3_gpu_draw_status ssx3_gpu_draw_owner_create_runtime(ssx3_gpu_draw_owner **out,
                                                          size_t maximum_copied_bytes);
enum ssx3_gpu_draw_status ssx3_gpu_draw_snapshot_create(ssx3_gpu_draw_owner *,
    const struct ssx3_gpu_draw_input *, struct ssx3_gpu_draw_snapshot *out);
enum ssx3_gpu_draw_status ssx3_gpu_draw_retain(ssx3_gpu_draw_owner *,
    const struct ssx3_gpu_draw_snapshot *, struct ssx3_gpu_draw_lease *out);
enum ssx3_gpu_draw_status ssx3_gpu_draw_release(ssx3_gpu_draw_owner *,
                                             struct ssx3_gpu_draw_lease *);
/* Snapshot teardown is BUSY with any retained lease; owner teardown is BUSY
 * with any snapshot. Successful teardown clears the exact snapshot/owner slot.
 * Before successful owner destruction caller quiesces ALL API callers and
 * guarantees no future call through the freed owner pointer. Generation checks
 * do not make use-after-free pointers valid. Raw view access remains protected
 * by holding its lease; releasing it requires consumer quiescence. */
enum ssx3_gpu_draw_status ssx3_gpu_draw_snapshot_destroy(ssx3_gpu_draw_owner *,
                                                       struct ssx3_gpu_draw_snapshot *);
enum ssx3_gpu_draw_status ssx3_gpu_draw_owner_destroy(ssx3_gpu_draw_owner **);
/* Checked consumers copy raw vertex elements or linear texture data into a
 * caller-owned disjoint native destination. Registered lease and full geometry
 * are rechecked under the owner lock. On failure destination is unchanged.
 * RAW textures preserve native texel bytes; DXT emits packed RGBA8 according to
 * the already accepted pinned emulator decoder. Neither consumer executes a
 * program, writes a render target, presents pixels or signals completion. */
enum ssx3_gpu_draw_status ssx3_gpu_draw_vertex_copy(ssx3_gpu_draw_owner *,
    const struct ssx3_gpu_draw_lease *, unsigned attribute, uint32_t vertex,
    void *destination, size_t destination_bytes);
enum ssx3_gpu_draw_status ssx3_gpu_draw_texture_copy(ssx3_gpu_draw_owner *,
    const struct ssx3_gpu_draw_lease *, unsigned resource,
    void *destination, size_t destination_bytes);

#ifdef __cplusplus
}
#endif
#endif
