#ifndef SSX3_GPU_DRAW_PIPELINE_H
#define SSX3_GPU_DRAW_PIPELINE_H
#include "gpu_draw_compose.h"
#ifdef __cplusplus
extern "C" {
#endif
#define SSX3_GPU_DRAW_PIPELINE_NATIVE_V1 1u
#define SSX3_GPU_DRAW_PIPELINE_CLIP_HOMOGENEOUS_V1 1u
#define SSX3_GPU_DRAW_PIPELINE_DRAWS 8u
#define SSX3_GPU_DRAW_PIPELINE_VIEWS 16u
typedef struct ssx3_gpu_draw_pipeline ssx3_gpu_draw_pipeline;
enum ssx3_gpu_draw_pipeline_status {
    SSX3_GPU_PIPELINE_OK,SSX3_GPU_PIPELINE_ARGUMENT,SSX3_GPU_PIPELINE_UNSUPPORTED,
    SSX3_GPU_PIPELINE_LIMIT,SSX3_GPU_PIPELINE_NOMEM,SSX3_GPU_PIPELINE_BUSY,
    SSX3_GPU_PIPELINE_STATE,SSX3_GPU_PIPELINE_SOURCE,SSX3_GPU_PIPELINE_VERTEX,
    SSX3_GPU_PIPELINE_TEXTURE,SSX3_GPU_PIPELINE_COMPOSE,SSX3_GPU_PIPELINE_SDL,
    SSX3_GPU_PIPELINE_STALE,SSX3_GPU_PIPELINE_DESTINATION,SSX3_GPU_PIPELINE_CLOSING,
    SSX3_GPU_PIPELINE_THREAD
};
enum ssx3_gpu_draw_pipeline_phase {
    SSX3_GPU_PIPELINE_EMPTY,SSX3_GPU_PIPELINE_STAGED,
    SSX3_GPU_PIPELINE_FAILED,SSX3_GPU_PIPELINE_RETIRING
};
struct ssx3_gpu_draw_pipeline_options {
    unsigned profile,flags,clip_policy;
    uint32_t width,height;
    size_t maximum_copied_bytes,maximum_chain_bytes,maximum_readback_bytes;
    uint64_t maximum_sample_tests;
};
/* Authored CPU-reference draw description, never a register/guest draw translation.
 * Pipeline assigns identity fields in texture options from its actual snapshot;
 * those four caller fields MUST be zero. All other fields are explicit. */
struct ssx3_gpu_draw_pipeline_draw {
    struct ssx3_gpu_draw_input input;
    struct ssx3_gpu_vertex_batch_options vertex;
    unsigned mode,primitive;
    uint32_t first,count;
    struct ssx3_gpu_texture_image_options texture;
    struct ssx3_gpu_triangle_raster_options raster;
    struct ssx3_gpu_triangle_raster_msaa4_options samples;
    struct ssx3_gpu_stencil_state fragment;
};
/* Nested descriptors are BORROWED immutable metadata, not standalone leases.
 * Only the exact unchanged wrapper slot extends lifetime. Raw pointer copies
 * do not retain. Ordered records include actual copied-source identities and
 * all per-draw state. Samples contain authoritative raw depth/stencil, no
 * resolved depth. computed is the independent CPU-reference raster/resolve;
 * readback is its actual Vulkan image transfer/readback after accepted native
 * presentation and maintenance1 resource retirement, never GPU raster proof. */
struct ssx3_gpu_draw_pipeline_view {
    struct ssx3_gpu_draw_compose_sample_view computed;
    struct ssx3_gpu_present_sdl_view readback;
    uint64_t owner_generation,publication_id,lease_id;
};
struct ssx3_gpu_draw_pipeline_state {
    uint64_t owner_generation,publication_id;
    unsigned candidate_phase,ready,closing,active_views;
    uint32_t candidate_draw_count;
};
enum ssx3_gpu_draw_pipeline_cleanup_stage {
    SSX3_GPU_PIPELINE_CLEANUP_NONE,SSX3_GPU_PIPELINE_CLEANUP_PRESENT_VIEW_RELEASE,
    SSX3_GPU_PIPELINE_CLEANUP_PRESENT_DESTROY,SSX3_GPU_PIPELINE_CLEANUP_COMPOSE_VIEW_RELEASE,
    SSX3_GPU_PIPELINE_CLEANUP_COMPOSE_DESTROY,SSX3_GPU_PIPELINE_CLEANUP_IMAGE_DESTROY,
    SSX3_GPU_PIPELINE_CLEANUP_BATCH_DESTROY,SSX3_GPU_PIPELINE_CLEANUP_SNAPSHOT_DESTROY,
    SSX3_GPU_PIPELINE_CLEANUP_DRAW_OWNER_DESTROY
};
/* Current cleanup refusal, separately from the first cause below. lower_status
 * is the exact enum returned by this stage's lower API, never a VkResult.
 * status identifies its SOURCE/VERTEX/TEXTURE/COMPOSE/SDL category; the public
 * aggregate cleanup return remains PIPELINE_BUSY. SDL detail is an actual
 * lower diagnostic snapshot only when sdl_detail_valid is set. */
struct ssx3_gpu_draw_pipeline_cleanup_error {
    unsigned valid;
    enum ssx3_gpu_draw_pipeline_cleanup_stage stage;
    uint32_t draw; /* UINT32_MAX outside per-draw image/batch/snapshot cleanup. */
    enum ssx3_gpu_draw_pipeline_status status;
    int32_t lower_status;
    unsigned sdl_detail_valid;
    struct ssx3_gpu_present_sdl_error sdl_detail;
};
struct ssx3_gpu_draw_pipeline_error {
    enum ssx3_gpu_draw_pipeline_status status;
    uint32_t draw;
    enum ssx3_gpu_draw_status source;
    enum ssx3_gpu_vertex_batch_status vertex;
    struct ssx3_gpu_vertex_batch_error vertex_detail;
    enum ssx3_gpu_texture_image_status texture;
    enum ssx3_gpu_draw_compose_status compose;
    struct ssx3_gpu_draw_compose_error compose_detail;
    enum ssx3_gpu_present_sdl_status sdl;
    struct ssx3_gpu_present_sdl_error sdl_detail;
    struct ssx3_gpu_draw_pipeline_cleanup_error cleanup;
};
/* Every API on application MAIN thread (as required by SDL), creator pthread
 * checked, trylock serialized. Native valid/disjoint storage; original owner**
 * slot stays alive and unchanged. Caller serializes input mutation/unmapping
 * throughout stage, and every current/future call before successful destroy.
 * No hostile-pointer boundary, reference-count atomicity or concurrent raw
 * access claim. Fixed metadata excluded from budgets. Axes1..2048; copied and
 * composed storage budgets each<=64MiB, aggregate declared decoded texture
 * budgets<=64MiB, readback<=16MiB, at most8 snapshots.
 * During replacement TWO complete graphs may coexist, each with these limits. */
enum ssx3_gpu_draw_pipeline_status ssx3_gpu_draw_pipeline_create(ssx3_gpu_draw_pipeline **,
    const struct ssx3_gpu_draw_pipeline_options *);
/* Copies ALL programs/constants/geometry/indices/texture levels into privately
 * owned snapshots before return. Caller buffers/catalogue may then expire.
 * No interpreter/texture decoder/raster execution until execute. Triangle list
 * indexed/nonindexed only, selected complete F32LE attributes and supported
 * pinned interpreter operations; unknown modes/clip policy/state rejected.
 * Existing raster clips +/-x,y,z<=w and w>=1/65536; native y-down viewport,
 * finite abs<=65536, fixed1/256pixel precision; STENCIL4 quarter-grid samples.
 * Stage failure preserves current publication and owns any partial candidate
 * as FAILED until discard. Active current views may coexist with staging. */
enum ssx3_gpu_draw_pipeline_status ssx3_gpu_draw_pipeline_stage(ssx3_gpu_draw_pipeline *,
    uint32_t draw_count,const struct ssx3_gpu_draw_pipeline_draw *);
/* Executes the accepted CPU-reference interpreter/batch/materialize/compose/
 * resolve, then sole profile2 hidden Vulkan transfer/readback/presentation.
 * Actual upload, transfer fence/equal image readback, accepted present and
 * maintenance1 retirement precede publication; no native triangle-raster claim.
 * Active views deny execute BEFORE work. Only complete candidate publication
 * increments publication_id. Failure preserves current bytes/id and candidate
 * becomes FAILED. Success atomically swaps under owner lock, then retires old
 * graph; a lower cleanup refusal leaves RETIRING (publication still succeeded).
 * First refusal is preserved across cleanup/reuse denials. Every accepted new
 * stage/execute starts a diagnostic epoch. cleanup records the current lower
 * refusal without replacing the first cause; complete cleanup clears only that
 * envelope. Discard of the distinct candidate is allowed with current readers.
 * No rollback promise for private Vulkan effects, guest/console completion,
 * visible display, original first-menu/frame fidelity or engine execution. */
enum ssx3_gpu_draw_pipeline_status ssx3_gpu_draw_pipeline_execute(ssx3_gpu_draw_pipeline *);
enum ssx3_gpu_draw_pipeline_status ssx3_gpu_draw_pipeline_discard_candidate(ssx3_gpu_draw_pipeline *);
enum ssx3_gpu_draw_pipeline_status ssx3_gpu_draw_pipeline_retain(ssx3_gpu_draw_pipeline *,struct ssx3_gpu_draw_pipeline_view *);
enum ssx3_gpu_draw_pipeline_status ssx3_gpu_draw_pipeline_release(ssx3_gpu_draw_pipeline *,struct ssx3_gpu_draw_pipeline_view *);
enum ssx3_gpu_draw_pipeline_status ssx3_gpu_draw_pipeline_get_state(ssx3_gpu_draw_pipeline *,struct ssx3_gpu_draw_pipeline_state *);
enum ssx3_gpu_draw_pipeline_status ssx3_gpu_draw_pipeline_last_error(ssx3_gpu_draw_pipeline *,struct ssx3_gpu_draw_pipeline_error *);
/* Exact wrapper slot required; active views BUSY before effects. Then CLOSING,
 * reverse release SDK receipt/presenter, computed view/compositor, image/batch,
 * snapshots/owner. Every heap slot stays stable across lower cleanup refusal;
 * retry destroy after quiescence; cleanup diagnostics preserve first cause. Release borrowed readers before view release;
 * no use through expired pointers after release/destroy. */
enum ssx3_gpu_draw_pipeline_status ssx3_gpu_draw_pipeline_destroy(ssx3_gpu_draw_pipeline **);
#ifdef __cplusplus
}
#endif
#endif
