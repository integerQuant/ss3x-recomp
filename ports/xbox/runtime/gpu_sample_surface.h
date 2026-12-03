#ifndef SSX3_GPU_SAMPLE_SURFACE_H
#define SSX3_GPU_SAMPLE_SURFACE_H
#include "gpu_vertex_batch.h"
#ifdef __cplusplus
extern "C" {
#endif
#define SSX3_GPU_SAMPLE_SURFACE_GRID4_V1 1u
#define SSX3_GPU_SAMPLE_SURFACE_STENCIL4_V1 2u
#define SSX3_GPU_SAMPLE_SURFACE_VIEWS 32u
typedef struct ssx3_gpu_sample_surface ssx3_gpu_sample_surface;
enum ssx3_gpu_sample_surface_status {SSX3_GPU_SAMPLE_OK,SSX3_GPU_SAMPLE_ARGUMENT,
    SSX3_GPU_SAMPLE_PROFILE,SSX3_GPU_SAMPLE_LIMIT,SSX3_GPU_SAMPLE_NOMEM,SSX3_GPU_SAMPLE_BUSY,
    SSX3_GPU_SAMPLE_STATE,SSX3_GPU_SAMPLE_STALE,SSX3_GPU_SAMPLE_DESTINATION};
struct ssx3_gpu_sample_surface_identity {
    uint64_t surface_generation,target_generation,texture_resource_identity;
    struct ssx3_gpu_vertex_batch_identity source;
};
struct ssx3_gpu_sample_surface_options {
    unsigned profile,flags,sample_count,pattern;
    uint32_t width,height;
    size_t maximum_bytes;
    uint64_t target_generation,texture_resource_identity;
    struct ssx3_gpu_vertex_batch_identity source;
    unsigned clear_stencil;
};
/* Immutable exact native view. Pixel-major sample index=(y*width+x)*4+s;
 * rgba_samples[index*4+c], depth_samples[index]. Coverage bit s records actual
 * geometry coverage, independently of depth pass. Resolved color averages ALL
 * four stored samples, including clear. No resolved/averaged depth exists.
 * All pointers expire at successful exact-slot release; pointer copies never
 * retain. Caller quiesces readers before release and all calls before destroy. */
struct ssx3_gpu_sample_surface_view {
    const unsigned char *rgba_samples,*coverage,*resolved_rgba;
    const double *depth_samples;
    uint32_t width,height,sample_count,pattern;
    size_t rgba_sample_bytes,depth_sample_bytes,coverage_bytes,resolved_bytes,row_stride;
    struct ssx3_gpu_sample_surface_identity identity;
    uint64_t lease_id;
    const unsigned char *stencil_samples;
    size_t stencil_bytes;
    unsigned profile;
};
/* Native trusted/disjoint pointers, original owner** stable; trylock APIs.
 * GRID4 profile, count4/pattern1/flags0, axes1..2048, total owned sampleRGBA,
 * binary64 depth, coverage and resolve <=64MiB. Native identity is provenance
 * metadata, never ownership or original GPU authority. Raster validates actual
 * source before writing. No mutable storage pointer escapes these APIs. */
enum ssx3_gpu_sample_surface_status ssx3_gpu_sample_surface_create(ssx3_gpu_sample_surface **,
    const struct ssx3_gpu_sample_surface_options *);
/* Single writer lifecycle EMPTY->WRITING->PUBLISHED or FAILED. Begin allocates
 * and initializes EVERY sample to actual caller clear. Private writer load/
 * coverage/store are only valid while WRITING; no reader may retain then.
 * Depth finite0..1. Coverage and store are independent (depth-failed samples
 * still covered). Errors preserve destinations. No restart after abort. */
enum ssx3_gpu_sample_surface_status ssx3_gpu_sample_surface_begin_write(ssx3_gpu_sample_surface *,const unsigned char clear[4],double depth);
/* STENCIL4 adds4bytes/pixel (57 total), uint8 clear and immutable stencil
 * samples. Native LOAD requires a real exact prior-owner view, same stencil
 * profile/geometry, both different owners; source provenance may differ.
 * All raw sample planes retained/copied, never averaged depth/stencil. */
enum ssx3_gpu_sample_surface_status ssx3_gpu_sample_surface_begin_load(ssx3_gpu_sample_surface *,ssx3_gpu_sample_surface *prior,const struct ssx3_gpu_sample_surface_view *);
enum ssx3_gpu_sample_surface_status ssx3_gpu_sample_surface_load_stencil(ssx3_gpu_sample_surface *,uint32_t,uint32_t,unsigned,uint8_t *);
enum ssx3_gpu_sample_surface_status ssx3_gpu_sample_surface_store_stencil(ssx3_gpu_sample_surface *,uint32_t,uint32_t,unsigned,unsigned);
enum ssx3_gpu_sample_surface_status ssx3_gpu_sample_surface_load_sample(ssx3_gpu_sample_surface *,uint32_t,uint32_t,unsigned,unsigned char rgba[4],double *);
enum ssx3_gpu_sample_surface_status ssx3_gpu_sample_surface_cover(ssx3_gpu_sample_surface *,uint32_t,uint32_t,unsigned);
enum ssx3_gpu_sample_surface_status ssx3_gpu_sample_surface_store_sample(ssx3_gpu_sample_surface *,uint32_t,uint32_t,unsigned,const unsigned char rgba[4],double);
/* Integer per-channel (sum+2)/4; no gamma or alpha reinterpretation. Publish
 * immutable sample planes AND resolve together. Abort frees all private data. */
enum ssx3_gpu_sample_surface_status ssx3_gpu_sample_surface_resolve_publish(ssx3_gpu_sample_surface *);
enum ssx3_gpu_sample_surface_status ssx3_gpu_sample_surface_abort(ssx3_gpu_sample_surface *);
enum ssx3_gpu_sample_surface_status ssx3_gpu_sample_surface_retain(ssx3_gpu_sample_surface *,struct ssx3_gpu_sample_surface_view *);
enum ssx3_gpu_sample_surface_status ssx3_gpu_sample_surface_release(ssx3_gpu_sample_surface *,struct ssx3_gpu_sample_surface_view *);
enum ssx3_gpu_sample_surface_status ssx3_gpu_sample_surface_pixel_sample(ssx3_gpu_sample_surface *,const struct ssx3_gpu_sample_surface_view *,uint32_t,uint32_t,unsigned,unsigned char rgba[4],double *);
enum ssx3_gpu_sample_surface_status ssx3_gpu_sample_surface_destroy(ssx3_gpu_sample_surface **);
#ifdef __cplusplus
}
#endif
#endif
