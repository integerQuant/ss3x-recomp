#ifndef SSX3_GPU_VERTEX_BATCH_H
#define SSX3_GPU_VERTEX_BATCH_H
#include <stddef.h>
#include <stdint.h>
#include "gpu_vertex_execute.h"

#ifdef __cplusplus
extern "C" {
#endif
#define SSX3_GPU_VERTEX_BATCH_NATIVE_V1 1u
#define SSX3_GPU_VERTEX_BATCH_FINITE_V2 2u
#define SSX3_GPU_VERTEX_BATCH_MAX_VERTICES 4096u
#define SSX3_GPU_VERTEX_BATCH_OUTPUTS 8u
typedef struct ssx3_gpu_vertex_batch ssx3_gpu_vertex_batch;
enum ssx3_gpu_vertex_batch_status {
    SSX3_GPU_VERTEX_BATCH_OK, SSX3_GPU_VERTEX_BATCH_ARGUMENT,
    SSX3_GPU_VERTEX_BATCH_PROFILE, SSX3_GPU_VERTEX_BATCH_NOMEM,
    SSX3_GPU_VERTEX_BATCH_BUSY, SSX3_GPU_VERTEX_BATCH_LEASE,
    SSX3_GPU_VERTEX_BATCH_STALE, SSX3_GPU_VERTEX_BATCH_GEOMETRY,
    SSX3_GPU_VERTEX_BATCH_LIMIT, SSX3_GPU_VERTEX_BATCH_COMPUTE,
    SSX3_GPU_VERTEX_BATCH_DESTINATION, SSX3_GPU_VERTEX_BATCH_CLOSING
};
enum ssx3_gpu_vertex_batch_mode {
    SSX3_GPU_VERTEX_BATCH_NONINDEXED=1, SSX3_GPU_VERTEX_BATCH_INDEXED=2
};
struct ssx3_gpu_vertex_batch_options {
    unsigned profile;
    uint32_t maximum_vertices;
    size_t maximum_output_bytes;
    struct ssx3_gpu_vertex_options vertex;
};
struct ssx3_gpu_vertex_batch_identity {
    uint64_t owner_generation,snapshot_id,source_generation,program_identity;
    uint32_t vertex_count,index_count;
};
struct ssx3_gpu_vertex_batch_request {
    unsigned mode,topology;
    uint32_t first,count;
    struct ssx3_gpu_vertex_batch_identity expected;
};
/* Non-copyable exact native output slot. data is an immutable array of count
 * fully computed results in request order, including repeated indices. Lease
 * lifetime ends only at successful release of this exact unchanged slot.
 * Raw pointer copies never extend lifetime. Caller never casts away const and
 * quiesces all readers before releasing it. No presentation/completion token. */
struct ssx3_gpu_vertex_batch_output {
    const struct ssx3_gpu_vertex_result *data;
    size_t bytes;
    uint32_t count,first;
    unsigned mode;
    uint64_t batch_generation,output_id;
    struct ssx3_gpu_vertex_batch_identity source;
};
struct ssx3_gpu_vertex_batch_error {
    enum ssx3_gpu_vertex_batch_status status;
    uint32_t element,vertex; /* UINT32_MAX outside per-element computation. */
    struct ssx3_gpu_vertex_error executor;
};
/* Explicit batch profile2 permits ONLY executorprofiles2/3; profile1 still
 * requires executorprofile1 exactly. All opcode/domain/source/lifetime checks
 * remain owned by the same existing executor, no alternate arithmetic. */
/* Native caller-owned valid/disjoint slots and lifetime, never hostile pointers.
 * Original batch** and snapshot handle slots must stay alive at unchanged
 * addresses throughout batch lifetime. Source snapshot is retained in stable
 * heap storage before publication. Creates ownership only; prepare/run validate
 * the actual supported program. No stack lease escapes a failure rollback.
 * Budget <=64MiB, maximum_vertices3..4096, up to8 published outputs. */
enum ssx3_gpu_vertex_batch_status ssx3_gpu_vertex_batch_create(
    ssx3_gpu_vertex_batch **out,ssx3_gpu_draw_owner *,
    const struct ssx3_gpu_draw_snapshot *,const struct ssx3_gpu_vertex_batch_options *);
enum ssx3_gpu_vertex_batch_status ssx3_gpu_vertex_batch_prepare(ssx3_gpu_vertex_batch *);
enum ssx3_gpu_vertex_batch_status ssx3_gpu_vertex_batch_get_identity(ssx3_gpu_vertex_batch *,
    struct ssx3_gpu_vertex_batch_identity *out);
/* Triangle list only, first/count are primitive-aligned element ranges.
 * Indexed consumes complete copied U16LE/U32LE index spans, rejects missing/
 * malformed geometry and each out-of-range index before any execution. Native
 * nonindexed consumes direct vertex ranges even if a retained index buffer
 * also exists; this is an explicit native request, not original draw behavior.
 * Exact expected source identity required. Real sequential executor computes
 * each element independently with its existing per-vertex constant policy.
 * Complete staging is private: only after EVERY element succeeds is the exact
 * vacant output slot registered/published. Any failure preserves out and all
 * existing outputs; no partial array or successful-prefix fallthrough.
 * Output/native buffers must be disjoint from batch/source/owner/context state.
 * Every published result rechecks source/snapshot/program identity and vertex. */
enum ssx3_gpu_vertex_batch_status ssx3_gpu_vertex_batch_run(ssx3_gpu_vertex_batch *,
    const struct ssx3_gpu_vertex_batch_request *,struct ssx3_gpu_vertex_batch_output *out);
enum ssx3_gpu_vertex_batch_status ssx3_gpu_vertex_batch_release(ssx3_gpu_vertex_batch *,
    struct ssx3_gpu_vertex_batch_output *);
enum ssx3_gpu_vertex_batch_status ssx3_gpu_vertex_batch_last_error(ssx3_gpu_vertex_batch *,
    struct ssx3_gpu_vertex_batch_error *out);
/* Trylock serializes all batch calls. Outputs active => BUSY with no teardown.
 * Once output-free teardown starts, batch becomes CLOSING and refuses work.
 * Vertex-context then source-lease release may return BUSY; preserve the live
 * closing batch and retry destroy after quiescence. No borrowed stack slot or
 * lost cleanup authority. Only original batch** slot may destroy; copied pointer
 * slots denied. Successful destroy frees/clears it. Caller quiesces all current/
 * future calls before success and never calls through the freed pointer.
 * This is native lifecycle, never GET/PUT/fence/IRQ/GPU/frame completion. */
enum ssx3_gpu_vertex_batch_status ssx3_gpu_vertex_batch_destroy(ssx3_gpu_vertex_batch **);

#ifdef __cplusplus
}
#endif
#endif
