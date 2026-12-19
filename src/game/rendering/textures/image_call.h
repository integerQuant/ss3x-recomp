#ifndef SSX3_NATIVE_IMAGE_CALL_H
#define SSX3_NATIVE_IMAGE_CALL_H
#include "rendering/textures/images.h"
#include "runtime/vulkan/runtime_draw.h"
#include "runtime/vulkan/images.h"

/* Native Source→MAIN request; all pointer slots and upload data are held by
 * the submitting owner until the synchronous rendezvous returns. Image and
 * surface objects are opaque on Source. No Xbox pointer enters this API. */
enum ssx3_native_image_operation {
    SSX3_IMAGE_CREATE, SSX3_IMAGE_FINISH, SSX3_IMAGE_RETAIN,
    SSX3_IMAGE_RELEASE, SSX3_IMAGE_LEVEL, SSX3_IMAGE_SURFACE_RELEASE,
    SSX3_IMAGE_ADOPT_DEFAULT, SSX3_IMAGE_SURFACE_RETAIN,
    SSX3_IMAGE_CLEAR_BEGIN, SSX3_IMAGE_CLEAR_FINISH, SSX3_IMAGE_CLEAR_CLOSE,
    SSX3_IMAGE_DRAW_BEGIN, SSX3_IMAGE_DRAW_RESUME, SSX3_IMAGE_DRAW_CLOSE,
    SSX3_IMAGE_SURFACE_INFO, SSX3_IMAGE_UPDATE_LEVEL, SSX3_IMAGE_PROGRAMS_PREPARE,
    SSX3_IMAGE_BATCH_DRAW, SSX3_IMAGE_BATCH_CLOSE,
    SSX3_IMAGE_FRAME_BEGIN, SSX3_IMAGE_FRAME_ABORT,
    SSX3_IMAGE_READBACK, SSX3_IMAGE_READBACK_FINISH, SSX3_IMAGE_READBACK_CLOSE, SSX3_IMAGE_COPY_COLOR,
    SSX3_IMAGE_AA_BEGIN, SSX3_IMAGE_AA_FINISH, SSX3_IMAGE_AA_CLOSE, SSX3_IMAGE_TARGETS
};
/* Real ownership completion/release stays available after an operational
 * failure. This classifies API admission once; it does not check memory
 * accesses or publish any GPU/game completion. */
static inline int ssx3_native_image_operation_is_cleanup(enum ssx3_native_image_operation operation)
{
    return operation==SSX3_IMAGE_FINISH || operation==SSX3_IMAGE_RELEASE ||
        operation==SSX3_IMAGE_SURFACE_RELEASE || operation==SSX3_IMAGE_CLEAR_FINISH ||
        operation==SSX3_IMAGE_CLEAR_CLOSE || operation==SSX3_IMAGE_DRAW_RESUME ||
        operation==SSX3_IMAGE_DRAW_CLOSE || operation==SSX3_IMAGE_BATCH_CLOSE || operation==SSX3_IMAGE_FRAME_ABORT ||
        operation==SSX3_IMAGE_READBACK_FINISH || operation==SSX3_IMAGE_READBACK_CLOSE ||
        operation==SSX3_IMAGE_AA_FINISH || operation==SSX3_IMAGE_AA_CLOSE;
}
struct ssx3_native_shadow_pass {
 struct ssx3_native_surface *surface;
 unsigned end;
 uint8_t rgba[4];
};
struct ssx3_native_batch_visibility {uint64_t samples;unsigned available;};
struct ssx3_native_image_clear;
struct ssx3_native_render_frame_version;
struct ssx3_native_image_call {
    enum ssx3_native_image_operation operation;
    struct ssx3_native_texture **texture_slot;
    struct ssx3_native_surface **surface_slot;
    struct ssx3_native_surface *color_surface, *depth_surface;
    struct ssx3_native_image_clear *clear_work;
    struct ssx3_native_render_frame_version **frame_slot;
    struct ssx3_native_texture *draw_texture, *draw_lightmap, *draw_reflection;
    const struct ssx3_vk_runtime_draw_request *draw_request;
    const struct ssx3_vk_runtime_draw_request *const *batch_requests;
    struct ssx3_native_texture *const (*batch_textures)[3];
    unsigned batch_count, batch_active, batch_overlap, batch_pending;
    struct ssx3_native_batch_visibility *batch_visibility;
    struct ssx3_native_shadow_pass *shadows;
    const struct ssx3_vk_runtime_draw_request *const *shadow_requests;
    unsigned shadow_count,shadow_released,shadow_draws,keep_shadow_targets;
    const struct ssx3_native_image_call *previous;
    unsigned recorded_tail,tail_fence_pending;
    unsigned draw_active;
    unsigned visibility_available;
    uint64_t visibility_samples;
    unsigned clear_active, clear_complete,clear_overlap,close_completed_clear;
    struct ssx3_native_target_change *targets;
    unsigned aa_mode,aa_index,aa_active,aa_cached;
    uint32_t aa_viewport[4];
    struct { unsigned aspects; uint8_t rgba[4]; float depth; uint8_t stencil; } clear;
    struct ssx3_vk_transfer *readback_transfer;
    void *readback_pixels;
    size_t readback_bytes;
    uint32_t width, height, levels, level, default_plane, back_index, samples;
    uint32_t single_sample_shading_rate_mask;
    VkImageUsageFlags usage;
    const struct ssx3_vk_image_level *upload_levels;
    enum ssx3_vk_status status;
    struct ssx3_vk_error native_error;
};
static inline int ssx3_native_image_batch_queries(const struct ssx3_native_image_call *q,int capturing,unsigned *queries)
{
 if(!q||!queries||!q->batch_requests||!q->batch_count||q->batch_count>SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT)return 0;
 unsigned count=0;
 for(unsigned i=0;i<q->batch_count;i++){
  const struct ssx3_vk_runtime_draw_request *draw=q->batch_requests[i];
  if(!draw||draw->source_readback||draw->measure_visibility>1||draw->defer_submit!=1)return 0;
  count+=draw->measure_visibility;
 }
 if(count&&(!q->batch_visibility||(capturing&&count!=q->batch_count)))return 0;
 *queries=count;return 1;
}
static inline int ssx3_native_image_batch_can_overlap(const struct ssx3_native_image_call *q,unsigned capturing,unsigned queries)
{
 return q->operation==SSX3_IMAGE_BATCH_DRAW&&q->batch_overlap&&!capturing&&(!queries||q->batch_visibility);
}
static inline int ssx3_native_image_call_is_cleanup(const struct ssx3_native_image_call *q)
{
 return q&&(ssx3_native_image_operation_is_cleanup(q->operation)||
  (q->operation==SSX3_IMAGE_RETAIN&&q->texture_slot&&*q->texture_slot)||
  (q->operation==SSX3_IMAGE_SURFACE_RETAIN&&q->surface_slot&&*q->surface_slot));
}
#endif
