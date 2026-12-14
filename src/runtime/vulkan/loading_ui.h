/* Finite MW1 Vulkan UI; shared protocol7c5d407d. */
#ifndef SSX3_GPU_VULKAN_LOADING_UI_H
#define SSX3_GPU_VULKAN_LOADING_UI_H
#include "runtime/vulkan/images.h"
#include "rendering/buffers/loading_ui_protocol.h"
struct ssx3_vk_loading_ui;
struct ssx3_vk_loading_target {
 struct ssx3_vk_image *color,*depth; /* Borrowed exact originals SAME ctx. */
 uint64_t resource_generation,color_generation,depth_generation;
 uint32_t width,height;
};
/* Owns actual finite pipeline/shader/descriptors/UBO/VBO/material GPU images,
 * no attachment/device/window ownership. Physical color37 and depth130;
 * preflight current image original_self/contextcookie/usage/aspects/known
 * initialized layout and matching resource generations. COLOR_ATTACHMENT and
 * DEPTH_STENCIL_ATTACHMENT plus TRANSFER_SRC/DST must be actual image usage.
 * Partial owner is retained on real failure. Core child/memory ledger applies.
 * Held material views are valid through close, independently of this copy. */
enum ssx3_vk_status ssx3_vk_loading_ui_open(struct ssx3_vk_context *,
 struct ssx3_vk_loading_ui **,const struct ssx3_loading_material_view materials[2]);
/* One actual four-vertex TRIANGLE_STRIP, firstVertex0 in private copied VBO.
 * Source start remains provenance. 4x32B source input is copied to4x48B
 * native storage, own tail zero. UBO exact176B; sampler fixed linear/LOD0,
 * address repeat for material0 /clamp-edge material1. Resource LOAD/STORE
 * preserves previous color/depth/stencil; no hidden clear/private D32 image.
 * Every effect records native attempt before raw queue submit. */
enum ssx3_vk_status ssx3_vk_loading_ui_draw(struct ssx3_vk_context *,
 struct ssx3_vk_loading_ui *,const struct ssx3_vk_loading_target *,
 const struct ssx3_loading_ui_draw *,struct ssx3_loading_native_receipt *);
/* Wait exact pending operation, never re-record/resubmit. Success updates
 * factual fence state only; surface commits resource epochs exactly once.
 * Timeout preserves candidate, target-use owner and source/material holds. */
enum ssx3_vk_status ssx3_vk_loading_ui_resume(struct ssx3_vk_context *,
 struct ssx3_vk_loading_ui *,struct ssx3_loading_native_receipt *);
/* Existing retire_for_cleanup before ANY raw child free; own attempt identity
 * must match core in_use. SUCCESS/LOSS wait qualifies disposal, not draw
 * completion or content epoch. UNKNOWN nonloss stays quarantined. */
enum ssx3_vk_status ssx3_vk_loading_ui_close(struct ssx3_vk_context *,
 struct ssx3_vk_loading_ui **);
/* Actual native allocation metadata; no SDK or guessed counts. */
void ssx3_vk_loading_ui_usage(const struct ssx3_vk_loading_ui *,size_t *,size_t *,unsigned *);
#endif
