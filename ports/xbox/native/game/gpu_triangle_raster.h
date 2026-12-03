#ifndef SSX3_GPU_TRIANGLE_RASTER_H
#define SSX3_GPU_TRIANGLE_RASTER_H
#include <stddef.h>
#include <stdint.h>
#include "gpu_vertex_batch.h"
#include "gpu_texture_materialize.h"
#include "gpu_sample_surface.h"
#include "gpu_stencil.h"
#ifdef __cplusplus
extern "C" {
#endif
#define SSX3_GPU_TRIANGLE_RASTER_AUTHORED_V1 1u
#define SSX3_GPU_TRIANGLE_RASTER_AUTHORED_V2 2u
#define SSX3_GPU_TRIANGLE_RASTER_BILINEAR_CLAMP_EDGE 1u
#define SSX3_GPU_TRIANGLE_RASTER_SOURCE_ALPHA 2u
#define SSX3_GPU_TRIANGLE_RASTER_NO_DEPTH_WRITE 4u
#define SSX3_GPU_TRIANGLE_RASTER_VIEWS 32u
typedef struct ssx3_gpu_triangle_raster ssx3_gpu_triangle_raster;
enum ssx3_gpu_triangle_raster_status {
    SSX3_GPU_TRIANGLE_RASTER_OK,SSX3_GPU_TRIANGLE_RASTER_ARGUMENT,
    SSX3_GPU_TRIANGLE_RASTER_PROFILE,SSX3_GPU_TRIANGLE_RASTER_BUSY,
    SSX3_GPU_TRIANGLE_RASTER_SOURCE,SSX3_GPU_TRIANGLE_RASTER_VERTEX,
    SSX3_GPU_TRIANGLE_RASTER_TEXTURE,SSX3_GPU_TRIANGLE_RASTER_NUMERIC,
    SSX3_GPU_TRIANGLE_RASTER_LIMIT,SSX3_GPU_TRIANGLE_RASTER_NOMEM,
    SSX3_GPU_TRIANGLE_RASTER_NOT_READY,SSX3_GPU_TRIANGLE_RASTER_ALREADY_RENDERED,
    SSX3_GPU_TRIANGLE_RASTER_STALE,SSX3_GPU_TRIANGLE_RASTER_DESTINATION,
    SSX3_GPU_TRIANGLE_RASTER_CLOSING
};
struct ssx3_gpu_triangle_raster_options {
    unsigned profile,flags,position_slot,color_slot,uv_slot,texture_level;
    uint32_t width,height,viewport_x,viewport_y,viewport_width,viewport_height;
    size_t maximum_target_bytes;
    uint64_t maximum_sample_tests,texture_resource_identity;
    unsigned char clear_rgba[4];
    double clear_depth;
};
struct ssx3_gpu_triangle_raster_stats {
    uint64_t input_triangles,clipped_triangles,sample_tests,covered_samples,depth_passes;
};
/* Immutable native target, NOT a display/frame/GPU completion object. Exact
 * registered unchanged view slot protects pointer lifetime until release.
 * RGBA byte order and binary64 native depth rows have top-left origin.
 * Raw pointer copies never retain; caller quiesces readers before release. */
struct ssx3_gpu_triangle_raster_view {
    const unsigned char *rgba;
    const double *depth;
    uint32_t width,height;
    size_t rgba_bytes,depth_bytes,row_stride;
    uint64_t target_generation,lease_id,texture_resource_identity;
    struct ssx3_gpu_vertex_batch_identity source;
    struct ssx3_gpu_triangle_raster_stats stats;
};
struct ssx3_gpu_triangle_raster_error {
    enum ssx3_gpu_triangle_raster_status status;
    uint32_t triangle; /* UINT32_MAX outside per-triangle work. */
    int32_t x,y; /* -1 outside per-pixel work. */
    enum ssx3_gpu_vertex_batch_status batch;
    enum ssx3_gpu_texture_image_status texture;
};
struct ssx3_gpu_triangle_raster_seed_identity {
    uint64_t target_generation,texture_resource_identity;
    struct ssx3_gpu_vertex_batch_identity source;
};
/* Authored native software semantics only. Existing batch/image APIs unchanged.
 * Original raster** slot and source batch/image pointers must stay valid and
 * caller-serialized until destruction. Creation allocates ownership prefix;
 * render later acquires actual batch output + texture view in stable heap slots.
 * A failed render remains destroyable, never loses stack release authority.
 * Position slot0, distinct complete color/UV outputs0/3..12 (excluding1/2).
 * Same snapshot/source/program identities required across batch and image.
 * Viewport is a positive integer rectangle inside target1..2048axes; target
 * budget<=64MiB, bounded sample-test budget<=134217728. V1 flags0 exactly;
 * V2 admits only the three independent explicit policy bits declared above.
 * Native pointers/outputs/requests must be valid/disjoint, never hostile memory. */
enum ssx3_gpu_triangle_raster_status ssx3_gpu_triangle_raster_create(
    ssx3_gpu_triangle_raster **out,ssx3_gpu_vertex_batch *,ssx3_gpu_texture_image *,
    const struct ssx3_gpu_vertex_batch_request *,const struct ssx3_gpu_triangle_raster_options *);
struct ssx3_gpu_triangle_raster_msaa4_options {
    unsigned profile,sample_count,pattern,flags;
    size_t maximum_sample_bytes;
};
/* Explicit authored GRID4 profile1/count4/pattern1/flags0. Sample locations
 * (64,64),(192,64),(64,192),(192,192) in fixed256 pixel units. Each sample gets
 * actual coverage/perspective shading/depth, with existing selected V1/V2 color
 * policy. maximum_sample_bytes accounts53 bytes/pixel, <=64MiB. Existing sample
 * work budget now counts FOUR bounding-box tests/pixel. No original MSAA claim.
 * May return allocated ownership prefix on later surface allocation failure;
 * original out slot must remain alive and be explicitly destroyed. */
enum ssx3_gpu_triangle_raster_status ssx3_gpu_triangle_raster_create_msaa4(
    ssx3_gpu_triangle_raster **,ssx3_gpu_vertex_batch *,ssx3_gpu_texture_image *,
    const struct ssx3_gpu_vertex_batch_request *,const struct ssx3_gpu_triangle_raster_options *,
    const struct ssx3_gpu_triangle_raster_msaa4_options *);
enum ssx3_gpu_triangle_raster_status ssx3_gpu_triangle_raster_retain_samples(ssx3_gpu_triangle_raster *,struct ssx3_gpu_sample_surface_view *);
enum ssx3_gpu_triangle_raster_status ssx3_gpu_triangle_raster_release_samples(ssx3_gpu_triangle_raster *,struct ssx3_gpu_sample_surface_view *);
enum ssx3_gpu_triangle_raster_status ssx3_gpu_triangle_raster_pixel_sample(ssx3_gpu_triangle_raster *,const struct ssx3_gpu_sample_surface_view *,uint32_t,uint32_t,unsigned,unsigned char rgba[4],double *);
enum ssx3_gpu_triangle_raster_status ssx3_gpu_triangle_raster_sample_stats(ssx3_gpu_triangle_raster *,struct ssx3_gpu_triangle_raster_stats *);
/* Additive authored STENCIL4: same four locations, raw sample depth/color plus
 * uint8 stencil,57bytes/pixel. Explicit face/scissor/cull/color mask. No original
 * device-state inference. P1 GRID4 remains unchanged. Clear applied only without
 * seed; later LOAD preserves every raw color/depth/stencil/coverage sample. */
enum ssx3_gpu_triangle_raster_status ssx3_gpu_triangle_raster_create_stencil4(
    ssx3_gpu_triangle_raster **,ssx3_gpu_vertex_batch *,ssx3_gpu_texture_image *,
    const struct ssx3_gpu_vertex_batch_request *,const struct ssx3_gpu_triangle_raster_options *,
    const struct ssx3_gpu_triangle_raster_msaa4_options *,const struct ssx3_gpu_stencil_state *);
enum ssx3_gpu_triangle_raster_status ssx3_gpu_triangle_raster_seed_samples(
    ssx3_gpu_triangle_raster *,ssx3_gpu_triangle_raster *prior,const struct ssx3_gpu_sample_surface_identity *);
/* Legacy retain/seed reject sample mode: resolved color is never represented
 * as a legacy single-depth target. Sample views keep raster and real sources
 * alive; caller's raw pointer/quiescence obligations remain unchanged. */
/* Optional authored native load operation, before first render only. Retain a
 * completed DIFFERENT raster in a stable heap slot; exact target/source identity
 * and equal full RGBA/depth geometry required. Copy its immutable complete target
 * into new private staging instead of clear, including outside new viewport.
 * Source draw may have entirely different program/texture identity. Prior lease
 * remains live through child destruction; failed attachment remains destroyable
 * and blocks rendering, never borrows a stack view. Max32 total chain targets.
 * Unseeded V1/V2 computation unchanged; no original load/store policy inference. */
enum ssx3_gpu_triangle_raster_status ssx3_gpu_triangle_raster_seed(
    ssx3_gpu_triangle_raster *,ssx3_gpu_triangle_raster *prior,
    const struct ssx3_gpu_triangle_raster_seed_identity *expected);
/* Actual computation: triangle list, Sutherland-Hodgman homogeneous clipping
 * against +/-x,y,z<=w plus w>=1/65536, attributes clipped with each vertex.
 * Bounded finite values abs<=65536. Divide by w, native y-down viewport,
 * nearest1/256pixel coordinate quantization. Two-sided winding, degenerate
 * triangles discarded. Integer edge top-left rule at pixel centers; strict LESS
 * depth writes with z_ndc mapped to[0,1]. Perspective color/UV interpolation;
 * normalized UV nearest texel with clamp-edge. Texture RGBA8 modulates clamped
 * color, rounds floor(channel*255+0.5), overwrites RGBA (no blending/alpha test).
 * Fresh private clear/color/binary64-depth target. ALL vertices preflighted,
 * then all clipped triangles/sample work must succeed before publication.
 * Budget/numeric/source/BUSY/late failure frees staging and publishes nothing.
 * Once published immutable target is single-use; repeated render is explicit
 * ALREADY_RENDERED. V1 behavior is unchanged. V2 BILINEAR uses binary64 byte
 * channel interpolation at normalized texel-center coordinates u*width-0.5,
 * v*height-0.5 with each of four taps clamped to edge. Without bit, nearest.
 * Modulate clamped color by sampled byte channels without intermediate rounding.
 * SOURCE_ALPHA: a=modulated_alpha/255, RGB=srcRGB*a+dstRGB*(1-a),
 * alpha=srcAlpha+dstAlpha*(1-a), all byte units, floor(final+0.5).
 * Destination is previously rounded native storage; no gamma conversion or
 * premultiplied input inference. Transparent fragments still depth-test and,
 * unless NO_DEPTH_WRITE, store depth. NO_DEPTH_WRITE suppresses only depth
 * storage; strictLESS testing remains. All combinations explicit, unknown bits
 * denied. These are authored rules, no Xbox blend/filter/pixel-state fidelity.
 * No MSAA/stencil/culling/automatic mips/device/fidelity inference. */
enum ssx3_gpu_triangle_raster_status ssx3_gpu_triangle_raster_render(ssx3_gpu_triangle_raster *);
enum ssx3_gpu_triangle_raster_status ssx3_gpu_triangle_raster_retain(ssx3_gpu_triangle_raster *,
    struct ssx3_gpu_triangle_raster_view *out);
enum ssx3_gpu_triangle_raster_status ssx3_gpu_triangle_raster_release(ssx3_gpu_triangle_raster *,
    struct ssx3_gpu_triangle_raster_view *);
enum ssx3_gpu_triangle_raster_status ssx3_gpu_triangle_raster_pixel(ssx3_gpu_triangle_raster *,
    const struct ssx3_gpu_triangle_raster_view *,uint32_t x,uint32_t y,unsigned char rgba[4],double *depth);
enum ssx3_gpu_triangle_raster_status ssx3_gpu_triangle_raster_last_error(ssx3_gpu_triangle_raster *,
    struct ssx3_gpu_triangle_raster_error *out);
/* Trylock serialization. Active exact target views => BUSY before effects.
 * Output-free teardown marks CLOSING and releases retained batch output then
 * image view. Any lower-layer BUSY preserves live heap cleanup authority for
 * retry and denies new work. Only original raster** slot may destroy; success
 * frees/clears it. Caller quiesces ALL current/future calls before successful
 * destroy, never uses freed pointers, and releases source owners separately. */
enum ssx3_gpu_triangle_raster_status ssx3_gpu_triangle_raster_destroy(ssx3_gpu_triangle_raster **);
#ifdef __cplusplus
}
#endif
#endif
