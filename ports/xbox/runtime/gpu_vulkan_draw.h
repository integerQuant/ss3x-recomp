/* Internal Vulkan authored draw ABI; Main contract7be2770ed421ea79. */
#ifndef SSX3_GPU_VULKAN_DRAW_H
#define SSX3_GPU_VULKAN_DRAW_H
#include "gpu_vulkan_core.h"
#include "gpu_texture_materialize.h"
#ifdef __cplusplus
extern "C" {
#endif
#define SSX3_VK_DRAW_MAX 8u
#define SSX3_VK_DRAW_SOURCE_ALPHA 1u
#define SSX3_VK_DRAW_NO_DEPTH_WRITE 2u
struct ssx3_vk_draw;
struct ssx3_vk_draw_target {
 uint32_t width,height; unsigned char clear_rgba[4]; double clear_depth;
};
/* Borrowed only during render. Q1 owns exact producer leases, identity checks,
 * genuine defined-component packing and public per-draw/aggregate budgets.
 * vertices: float4 position/color/UV, 48-byte stride; selected mode passes
 * chosen level as levels[0], count1. Supplied mode passes actual full prefix.
 * No wireframe input: original authored path forces FILL. */
struct ssx3_vk_draw_input {
 const float *vertices; uint32_t vertex_count;
 const struct ssx3_gpu_texture_image_level *levels; uint32_t level_count;
 unsigned texture_mode,flags; float texture_lod;
 uint32_t viewport_x,viewport_y,viewport_width,viewport_height;
};
struct ssx3_vk_draw_facts {
 unsigned vertex_module_created,fragment_module_created,pipeline_created;
 unsigned recorded,submitted,completed;
};
struct ssx3_vk_draw_diagnostic {uint32_t draw,element;};
struct ssx3_vk_draw_output {
 const unsigned char *rgba; const float *depth;
 size_t rgba_bytes,depth_bytes,row_stride;
 uint32_t width,height,draw_count;
 struct ssx3_vk_draw_facts facts[SSX3_VK_DRAW_MAX];
};
/* Exact stable zero owner required; partial owner returned on failure. Source
 * leases remain Q1-owned until completed readback or GPU-prefix cleanup.
 * All inputs validated before any GPU work. Backend does not publish/retain.
 * Native allocation/pipeline/submit/wait/read failure reports exact first
 * operation+VkResult. Old Q1 publication remains independent and unchanged. */
enum ssx3_vk_status ssx3_vk_draw_render(struct ssx3_vk_context *,
 struct ssx3_vk_draw **original_owner,const struct ssx3_vk_draw_target *,
 uint32_t count,const struct ssx3_vk_draw_input *,struct ssx3_vk_draw_diagnostic *);
/* Completed immutable copies only; pointer copies carry no lease authority.
 * Q1 registers exact public views and blocks replacement with live views. */
enum ssx3_vk_status ssx3_vk_draw_output(struct ssx3_vk_context *,
 struct ssx3_vk_draw *,struct ssx3_vk_draw_output *);
/* Cleanup exact attempted work by real finite fence retirement, including
 * submit-loss without an accepted submission. Cached loss alone never permits
 * child destruction. SUCCESS/LOSS from the actual wait permits disposal only;
 * timeout/other failure retains owner/resources, never replays or publishes.
 * Original owner slot only; success clears it. Caller quiesces all raw reads. */
enum ssx3_vk_status ssx3_vk_draw_close(struct ssx3_vk_context *,struct ssx3_vk_draw **);
#ifdef __cplusplus
}
#endif
#endif
