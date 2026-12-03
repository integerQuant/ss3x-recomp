#ifndef SSX3_GPU_TEXTURE_MATERIALIZE_H
#define SSX3_GPU_TEXTURE_MATERIALIZE_H
#include <stddef.h>
#include <stdint.h>
#include "gpu_draw_contract.h"

#ifdef __cplusplus
extern "C" {
#endif
#define SSX3_GPU_TEXTURE_IMAGE_NATIVE_V1 1u
#define SSX3_GPU_TEXTURE_IMAGE_SUPPLIED_LEVELS_V2 2u
#define SSX3_GPU_TEXTURE_IMAGE_LEVELS 16u
#define SSX3_GPU_TEXTURE_IMAGE_VIEWS 32u
typedef struct ssx3_gpu_texture_image ssx3_gpu_texture_image;
enum ssx3_gpu_texture_image_format {
    SSX3_GPU_TEXTURE_IMAGE_RGBA8=1,SSX3_GPU_TEXTURE_IMAGE_DXT1=11,
    SSX3_GPU_TEXTURE_IMAGE_DXT3=13,SSX3_GPU_TEXTURE_IMAGE_DXT5=15
};
enum ssx3_gpu_texture_image_status {
    SSX3_GPU_TEXTURE_IMAGE_OK,SSX3_GPU_TEXTURE_IMAGE_ARGUMENT,
    SSX3_GPU_TEXTURE_IMAGE_PROFILE,SSX3_GPU_TEXTURE_IMAGE_LEASE,
    SSX3_GPU_TEXTURE_IMAGE_STALE,SSX3_GPU_TEXTURE_IMAGE_GEOMETRY,
    SSX3_GPU_TEXTURE_IMAGE_SPAN,SSX3_GPU_TEXTURE_IMAGE_LIMIT,
    SSX3_GPU_TEXTURE_IMAGE_NOMEM,SSX3_GPU_TEXTURE_IMAGE_DECODE,
    SSX3_GPU_TEXTURE_IMAGE_BUSY,SSX3_GPU_TEXTURE_IMAGE_NOT_READY,
    SSX3_GPU_TEXTURE_IMAGE_CLOSING,SSX3_GPU_TEXTURE_IMAGE_DESTINATION
};
struct ssx3_gpu_texture_image_options {
    unsigned profile,format,flags;
    uint32_t width,height,level_count;
    size_t maximum_rgba_bytes;
    uint64_t owner_generation,snapshot_id,source_generation,program_identity;
    unsigned resources[SSX3_GPU_TEXTURE_IMAGE_LEVELS];
    uint64_t resource_identities[SSX3_GPU_TEXTURE_IMAGE_LEVELS];
};
struct ssx3_gpu_texture_image_level {
    uint32_t width,height;
    size_t row_stride,bytes;
    uint64_t resource_identity;
    const unsigned char *rgba;
};
/* Exact non-copyable consumer slot. Immutable copied RGBA8 levels and pointers
 * valid only until successful release of this exact unchanged slot. Pointer
 * copies never extend lifetime; caller quiesces all readers before release.
 * All levels are actual supplied spans, not zero-filled synthesized mipmaps. */
struct ssx3_gpu_texture_image_view {
    const struct ssx3_gpu_texture_image_level *levels;
    uint32_t level_count;
    size_t rgba_bytes;
    uint64_t image_generation,lease_id,owner_generation,snapshot_id,source_generation,program_identity;
};
/* One accepted draw snapshot contains every complete texture level as a unique
 * texture resource. DXT resources own physical ceil(logical/4)*4 dimensions and
 * real full blocks (including1x1/2x2 logical mips); explicit options describe
 * logical mip dimensions. RAW4 resources match logical dimensions exactly and
 * caller explicitly declares their byte channels native RGBA8. No inference
 * from NV2A registers or generic4byte container to actual console color format.
 * Profile1 requires the full floor-half/clamp chain through1x1. Explicit profile2
 * accepts an actual supplied prefix1..fullchain, with maxLOD=level_count-1; no
 * missing level is generated and consumers must clamp to supplied levels.
 * Both profiles retain max16levels/8192axes and
 *64MiB decoded budget. Unknown format/flags/cube/depth unsupported. Native slots
 * are valid/disjoint and remain stable, never hostile pointer memory.
 * Creates ownership only; materialize validates declared source identities and
 * complete level geometry. Retains exact heap source lease before publication;
 * even failed materialization remains explicitly destroyable. */
enum ssx3_gpu_texture_image_status ssx3_gpu_texture_image_create(
    ssx3_gpu_texture_image **out,ssx3_gpu_draw_owner *,
    const struct ssx3_gpu_draw_snapshot *,const struct ssx3_gpu_texture_image_options *);
/* Entire chain preflight, exact lengths/identities and distinct level spans;
 * allocate private contiguous RGBA8 storage, decode/copy ALL present levels,
 * publish only after all succeed. No missing-level zero or partial publication.
 * Sources remain retained and outputs immutable until image destruction. */
enum ssx3_gpu_texture_image_status ssx3_gpu_texture_image_materialize(ssx3_gpu_texture_image *);
enum ssx3_gpu_texture_image_status ssx3_gpu_texture_image_retain(ssx3_gpu_texture_image *,
    struct ssx3_gpu_texture_image_view *out);
enum ssx3_gpu_texture_image_status ssx3_gpu_texture_image_release(ssx3_gpu_texture_image *,
    struct ssx3_gpu_texture_image_view *);
/* Checked integer texel read only: no filtering, wrap/clamp guesses, pixel
 * pipeline, sampler/register/hardware semantics or host upload. Failure preserves
 * destination; native output disjoint from owner/image/immutable resources. */
enum ssx3_gpu_texture_image_status ssx3_gpu_texture_image_pixel(ssx3_gpu_texture_image *,
    const struct ssx3_gpu_texture_image_view *,unsigned level,uint32_t x,uint32_t y,
    unsigned char rgba[4]);
/* Active exact views make destroy BUSY before effects. Otherwise mark CLOSING,
 * release original exact source lease; BUSY keeps live heap cleanup authority
 * and denies new materialization/retention until caller retries. Only original
 * image** owner slot may destroy; successful teardown frees and clears it.
 * Trylock serializes APIs, caller quiesces all current/future calls and never
 * uses freed pointers. Native lifetime only, no draw/upload/frame/completion. */
enum ssx3_gpu_texture_image_status ssx3_gpu_texture_image_destroy(ssx3_gpu_texture_image **);

#ifdef __cplusplus
}
#endif
#endif
