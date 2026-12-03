#ifndef SSX3_GPU_DRAW_COMPOSE_H
#define SSX3_GPU_DRAW_COMPOSE_H
#include "gpu_triangle_raster.h"
#include "gpu_present_sdl.h"
#ifdef __cplusplus
extern "C" {
#endif
#define SSX3_GPU_DRAW_COMPOSE_NATIVE_V1 1u
#define SSX3_GPU_DRAW_COMPOSE_STENCIL4_V1 2u
#define SSX3_GPU_DRAW_COMPOSE_DRAWS 32u
#define SSX3_GPU_DRAW_COMPOSE_VIEWS 16u
typedef struct ssx3_gpu_draw_compose ssx3_gpu_draw_compose;
enum ssx3_gpu_draw_compose_status {
    SSX3_GPU_DRAW_COMPOSE_OK,SSX3_GPU_DRAW_COMPOSE_ARGUMENT,SSX3_GPU_DRAW_COMPOSE_PROFILE,
    SSX3_GPU_DRAW_COMPOSE_LIMIT,SSX3_GPU_DRAW_COMPOSE_NOMEM,SSX3_GPU_DRAW_COMPOSE_BUSY,
    SSX3_GPU_DRAW_COMPOSE_RASTER,SSX3_GPU_DRAW_COMPOSE_FAILED,SSX3_GPU_DRAW_COMPOSE_NOT_READY,
    SSX3_GPU_DRAW_COMPOSE_ALREADY_RENDERED,SSX3_GPU_DRAW_COMPOSE_STALE,
    SSX3_GPU_DRAW_COMPOSE_DESTINATION,SSX3_GPU_DRAW_COMPOSE_CLOSING,SSX3_GPU_DRAW_COMPOSE_PRESENT
};
struct ssx3_gpu_draw_compose_options {
    unsigned profile,flags;
    uint32_t width,height,draw_count;
    size_t maximum_chain_bytes;
    uint64_t maximum_sample_tests;
};
struct ssx3_gpu_draw_compose_draw {
    ssx3_gpu_vertex_batch *batch;
    ssx3_gpu_texture_image *image;
    struct ssx3_gpu_vertex_batch_request request;
    struct ssx3_gpu_triangle_raster_options raster;
};
struct ssx3_gpu_draw_compose_record {
    struct ssx3_gpu_vertex_batch_request request;
    struct ssx3_gpu_triangle_raster_options raster;
    uint64_t actual_target_generation,actual_seed_generation;
    struct ssx3_gpu_vertex_batch_identity actual_source;
    struct ssx3_gpu_triangle_raster_stats stats;
};
/* Exact unchanged native slot owns immutable final bytes and complete ordered
 * source/state inventory. Copies/pointers never retain. Intermediate raster
 * owners remain PRIVATE; no caller may publish an incomplete prefix. */
struct ssx3_gpu_draw_compose_view {
    const unsigned char *rgba;
    const double *depth;
    const struct ssx3_gpu_draw_compose_record *records;
    uint32_t width,height,draw_count;
    size_t rgba_bytes,depth_bytes,row_stride;
    uint64_t owner_generation,lease_id,final_target_generation;
};
struct ssx3_gpu_draw_compose_error {
    enum ssx3_gpu_draw_compose_status status;
    uint32_t draw; /* UINT32_MAX outside a draw. */
    enum ssx3_gpu_triangle_raster_status raster;
    unsigned raster_detail_valid;
    struct ssx3_gpu_triangle_raster_error raster_detail;
    enum ssx3_gpu_present_sdl_status present;
};
/* Native source owners MUST remain valid and caller-serialized before render
 * acquires their exact outputs. Copied descriptors never transfer ownership of
 * batch/image pointers. Original compose** slot stable. Inputs/outputs valid,
 * disjoint, no hostile-pointer boundary. Max32 draws, target axes1..2048.
 * maximum_chain_bytes<=64MiB bounds all private target+vertex-result array bytes;
 * fixed owner/descriptor metadata and external source allocations excluded.
 * Aggregate declared per-draw sample budgets<=maximum_sample_tests<=134217728.
 * First draw clears; later draws LOAD full prior RGBA/depth and apply explicit
 * own viewport/profile/sampler/blend/depth policy. Later clear values validated
 * by raster but ignored on LOAD. Distinct source programs/textures are allowed.
 * These are authored native rules, no original load/store/frame inference. */
enum ssx3_gpu_draw_compose_status ssx3_gpu_draw_compose_create(ssx3_gpu_draw_compose **,
    const struct ssx3_gpu_draw_compose_options *,const struct ssx3_gpu_draw_compose_draw *);
struct ssx3_gpu_draw_compose_sample_draw {
    struct ssx3_gpu_draw_compose_draw draw;
    struct ssx3_gpu_triangle_raster_msaa4_options samples;
    struct ssx3_gpu_stencil_state fragment;
};
struct ssx3_gpu_draw_compose_sample_record {
    struct ssx3_gpu_draw_compose_record draw;
    struct ssx3_gpu_triangle_raster_msaa4_options samples;
    struct ssx3_gpu_stencil_state fragment;
    struct ssx3_gpu_sample_surface_identity actual,seed;
};
/* Nested samples is immutable BORROWED metadata, not its own raster lease.
 * Only exact wrapper slot owns lifetime; use wrapper APIs. Every ordered state
 * and source is retained; no intermediate surface owner pointer escapes. */
struct ssx3_gpu_draw_compose_sample_view {
    struct ssx3_gpu_sample_surface_view samples;
    const struct ssx3_gpu_draw_compose_sample_record *records;
    uint32_t draw_count;
    uint64_t owner_generation,lease_id;
};
/* Explicit profile2/flags0, same bounded native lifetime as legacy create.
 * Aggregate budget counts57 sample-plane bytes/pixel per draw plus actual
 * vertex result arrays, excluding fixed metadata/external source allocation.
 * Each draw has complete authored stencil/scissor/cull/color state. Draw1
 * clears, later draws LOAD real prior raw planes (including stencil/depth),
 * never a resolved proxy. Private intermediate resolves may exist for immutable
 * leases; only complete final chain/resolve is exposed or sent to SDL. */
enum ssx3_gpu_draw_compose_status ssx3_gpu_draw_compose_create_samples(ssx3_gpu_draw_compose **,
    const struct ssx3_gpu_draw_compose_options *,const struct ssx3_gpu_draw_compose_sample_draw *);
enum ssx3_gpu_draw_compose_status ssx3_gpu_draw_compose_retain_samples(ssx3_gpu_draw_compose *,struct ssx3_gpu_draw_compose_sample_view *);
enum ssx3_gpu_draw_compose_status ssx3_gpu_draw_compose_release_samples(ssx3_gpu_draw_compose *,struct ssx3_gpu_draw_compose_sample_view *);
enum ssx3_gpu_draw_compose_status ssx3_gpu_draw_compose_pixel_samples(ssx3_gpu_draw_compose *,const struct ssx3_gpu_draw_compose_sample_view *,uint32_t,uint32_t,unsigned,unsigned char rgba[4],double *,uint8_t *);
enum ssx3_gpu_draw_compose_status ssx3_gpu_draw_compose_present_samples(ssx3_gpu_draw_compose *,const struct ssx3_gpu_draw_compose_sample_view *,ssx3_gpu_present_sdl *);
/* Preflight/allocate all private raster ownership prefixes; run ALL actual draws
 * in order, retain exact previous target as seed. Publish final inventory/bytes
 * only after complete success. Failure keeps every private owner/lease live for
 * explicit destroy and denies retry with FAILED, including transient lower BUSY.
 * No successful-prefix output, mutation of existing targets or zero fallback. */
enum ssx3_gpu_draw_compose_status ssx3_gpu_draw_compose_render(ssx3_gpu_draw_compose *);
enum ssx3_gpu_draw_compose_status ssx3_gpu_draw_compose_retain(ssx3_gpu_draw_compose *,struct ssx3_gpu_draw_compose_view *);
enum ssx3_gpu_draw_compose_status ssx3_gpu_draw_compose_release(ssx3_gpu_draw_compose *,struct ssx3_gpu_draw_compose_view *);
enum ssx3_gpu_draw_compose_status ssx3_gpu_draw_compose_pixel(ssx3_gpu_draw_compose *,
    const struct ssx3_gpu_draw_compose_view *,uint32_t,uint32_t,unsigned char rgba[4],double *depth);
/* Checked consumer bridge; SDL keeps its OWN exact final-raster lease. Caller
 * follows SDL main-thread rules. No chain owner pointer escapes. SDL retention
 * can make compose destroy BUSY/CLOSING after compose views release; destroy SDL
 * or replace its receipt, then retry compose destruction. No physical display,
 * GPU completion or guest-present claim from the SDK call/readback. */
enum ssx3_gpu_draw_compose_status ssx3_gpu_draw_compose_present(ssx3_gpu_draw_compose *,
    const struct ssx3_gpu_draw_compose_view *,ssx3_gpu_present_sdl *);
enum ssx3_gpu_draw_compose_status ssx3_gpu_draw_compose_last_error(ssx3_gpu_draw_compose *,struct ssx3_gpu_draw_compose_error *);
/* Trylock serializes APIs. Active exact views BUSY before effects. Otherwise
 * CLOSING, release output then destroy child in REVERSE draw order, preserving
 * stable heap ownership on any lower BUSY. Final external SDL lease also BUSY.
 * Caller quiesces raw readers before release, every current/future call before
 * successful destroy, never uses freed pointers. Only original owner** slot. */
enum ssx3_gpu_draw_compose_status ssx3_gpu_draw_compose_destroy(ssx3_gpu_draw_compose **);
#ifdef __cplusplus
}
#endif
#endif
