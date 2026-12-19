/* Internal Vulkan-only images. Frozen contract SHA7be2770ed421ea79. */
#ifndef SSX3_GPU_VULKAN_IMAGES_H
#define SSX3_GPU_VULKAN_IMAGES_H
#include "runtime/vulkan/device.h"
#ifdef __cplusplus
extern "C" {
#endif
#define SSX3_VK_DEPTH_NONE 0u
#define SSX3_VK_DEPTH_FLOAT32 1u
#define SSX3_VK_DEPTH_LOGICAL_D24S8_FROM_F32 2u
struct ssx3_native_render_image_version;
struct ssx3_native_render_frame_resource;
struct ssx3_vk_image {
 struct ssx3_vk_image *original_self,*resolve,*resolve_parent;
 VkSampleCountFlagBits samples;
 struct ssx3_vk_context *owner;uintptr_t owner_cookie;
 VkImage image;VkImageView view;VkDeviceMemory memory;
 VkDeviceSize allocation_size,reserved_size; /* Actual allocation vs ledger reservation. */
 uint32_t width,height,levels;VkFormat format;
 VkImageUsageFlags usage;VkImageAspectFlags aspect;
 VkImageLayout layout;unsigned layout_known,depth_encoding,registered;
 uint64_t image_id;
 /* MAIN-owned immutable content version; frames retain separate references. */
 struct ssx3_native_render_image_version *content_version;
 struct ssx3_native_render_frame_resource *frame_users;
};
/* Stable zero originals, creator thread, no copies. Physical formats explicit:
 * color37 encoding0, depth126 encoding1, resource130 encoding2. Never format129
 * fallback. Every owner has an actual view: transfer-only usage is refused.
 * Actual requirements charged against core256MiB allocation ledger.
 * Partial handles remain owned. Pending/uncertain native work blocks teardown. */
enum ssx3_vk_status ssx3_vk_image_open(struct ssx3_vk_context *,struct ssx3_vk_image *,
 uint32_t,uint32_t,uint32_t,VkFormat,VkImageUsageFlags,VkImageAspectFlags,unsigned);
enum ssx3_vk_status ssx3_vk_image_open_samples(struct ssx3_vk_context *,struct ssx3_vk_image *,
 uint32_t,uint32_t,uint32_t,VkFormat,VkImageUsageFlags,VkImageAspectFlags,unsigned,VkSampleCountFlagBits);
struct ssx3_vk_image *ssx3_vk_image_resolved(struct ssx3_vk_image *);
enum ssx3_vk_status ssx3_vk_image_close(struct ssx3_vk_context *,struct ssx3_vk_image *);
/* Records full image barrier only. D1 commits layout_known after real fence;
 * submitted failure invalidates it. Explicit oldlayout/stages/access required. */
enum ssx3_vk_status ssx3_vk_image_barrier(struct ssx3_vk_context *,const struct ssx3_vk_image *,
 VkImageLayout,VkImageLayout,VkPipelineStageFlags,VkPipelineStageFlags,VkAccessFlags,VkAccessFlags);
struct ssx3_vk_image_level {const unsigned char *rgba;uint32_t width,height;size_t bytes,row_stride;
 const unsigned char *blocks;VkFormat block_format;
};
static inline unsigned ssx3_vk_block_bytes(VkFormat format)
{
 return format==VK_FORMAT_BC1_RGBA_UNORM_BLOCK?8u:
  format==VK_FORMAT_BC2_UNORM_BLOCK||format==VK_FORMAT_BC3_UNORM_BLOCK?16u:0u;
}
struct ssx3_vk_transfer;
enum ssx3_vk_status ssx3_vk_image_upload_sampled(struct ssx3_vk_context *,struct ssx3_vk_transfer *,
 struct ssx3_vk_image *,uint32_t,uint32_t,const struct ssx3_vk_image_level *);
struct ssx3_vk_msaa_broadcast;
struct ssx3_vk_transfer {
 struct ssx3_vk_transfer *original_self;
 struct ssx3_vk_context *owner;uintptr_t owner_cookie;
 struct ssx3_vk_msaa_broadcast *broadcast;
 struct ssx3_vk_image *extra_images[2];VkImageLayout extra_layouts[2];
 struct ssx3_vk_buffer staging;unsigned active,submitted;uint64_t submission,attempt;
 /* Dedicated loading operation continuation. No caller output pointer escapes.
  * kind1 selected clear, kind2 first-undefined color transport; stage2 means
  * actual normal command fence completed, never disposal-only retirement. */
 unsigned loading_kind,loading_stage,loading_mask;
 struct ssx3_vk_image *loading_a,*loading_b;
 unsigned char loading_rgba[4];double loading_depth;uint32_t loading_stencil;
};
/* Persistent candidate-owned scratch, no borrowed input/output pointers.
 * Close finite-waits EXACT pending command, no replay/publication. Timeout
 * retains authority. Unsubmitted OOM discarded; unknown quarantined. Failed
 * submitted image layouts stay unknown even after successful late settlement.
 * Close scratch before images. Cached device loss never proves disposal;
 * exact attempted fence retirement is qualified by retire_for_cleanup first. */
void ssx3_vk_transfer_broadcast_complete(struct ssx3_vk_transfer *);
enum ssx3_vk_status ssx3_vk_transfer_close(struct ssx3_vk_context *,struct ssx3_vk_transfer *);
enum ssx3_vk_status ssx3_vk_image_upload_rgba(struct ssx3_vk_context *,struct ssx3_vk_transfer *,
 struct ssx3_vk_image *,uint32_t,const struct ssx3_vk_image_level *);
/* Replace one admitted mip while preserving the other image levels. Input
 * bytes are copied to the actual transfer owner before returning. */
enum ssx3_vk_status ssx3_vk_image_upload_rgba_level(struct ssx3_vk_context *,struct ssx3_vk_transfer *,
 struct ssx3_vk_image *,uint32_t,const struct ssx3_vk_image_level *);
/* Full selected color+optional shareddepth overwrite; allocation alone never
 * initializes. LogicalD24 mode requires FE_TONEAREST before conversion/effects,
 * q=round(depth*0xffffff), actualGPUfloat(q/0xffffff). No precision equivalence. */
enum ssx3_vk_status ssx3_vk_images_clear(struct ssx3_vk_context *,struct ssx3_vk_transfer *,
 struct ssx3_vk_image *,struct ssx3_vk_image *,const unsigned char[4],double,uint32_t);
/* One command/submit/fence, tight row0=imagey0. ActualRGBA plus optional actual
 * rawD32 or physicalF32+S8 copy. Mode2 converts actual finitefloat to UNORM24
 * and packs LE32(depth24<<8|actualS8); never cachedclear. Host visibility barrier
 * +fence+noncoherent invalidate precede atomic caller output. No hidden clear.
 * Layouts become SRC only on successful fence; failedread never publishes. */
/* Full initial attachment data from its retained source backing. */
enum ssx3_vk_status ssx3_vk_image_upload_initial_color(struct ssx3_vk_context *,
 struct ssx3_vk_transfer *,struct ssx3_vk_image *,const void *,size_t);
enum ssx3_vk_status ssx3_vk_images_copy_color(struct ssx3_vk_context *,struct ssx3_vk_transfer *,
 struct ssx3_vk_image *,struct ssx3_vk_image *);
enum ssx3_vk_status ssx3_vk_images_readback(struct ssx3_vk_context *,struct ssx3_vk_transfer *,
 struct ssx3_vk_image *,struct ssx3_vk_image *,void *,size_t,void *,size_t);
struct ssx3_vk_viewport_effects {unsigned attempted,recorded,submitted,fence_completed;
 VkViewport viewport;VkRect2D scissor;uint64_t submission;};
/* Actual standalone SetViewport+Scissor command; no framebuffer/current-state
 * query or state persistent into later command buffers. Caller retains only
 * receipt/submission; explicit pending discard settles it without re-record. */
enum ssx3_vk_status ssx3_vk_viewport_record(struct ssx3_vk_context *,const VkViewport *,
 const VkRect2D *,struct ssx3_vk_viewport_effects *);

/* Normal continuation of an already submitted defined readback. Exact
 * accepted submission/fence only; no re-record and no cleanup promotion. */
enum ssx3_vk_status ssx3_vk_images_readback_finish(struct ssx3_vk_context *,
 struct ssx3_vk_transfer *,struct ssx3_vk_image *,struct ssx3_vk_image *,
 void *,size_t,void *,size_t);
/* Frozen MW1 selective clear and exact first-undefined transport only.
 * Existing defined images_readback admission remains unchanged. */
enum ssx3_vk_status ssx3_vk_images_clear_selected(struct ssx3_vk_context *,
 struct ssx3_vk_transfer *,struct ssx3_vk_image *,struct ssx3_vk_image *,
 uint32_t,const unsigned char[4],double,uint32_t);
enum ssx3_vk_status ssx3_vk_image_transport_undefined_rgba(struct ssx3_vk_context *,
 struct ssx3_vk_transfer *,struct ssx3_vk_image *,void *,size_t);

#ifdef __cplusplus
}
#endif
#endif
