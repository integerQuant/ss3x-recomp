/* Internal Vulkan-only backend ABI. Main contract7be2770ed421ea79. */
#ifndef SSX3_GPU_VULKAN_CORE_H
#define SSX3_GPU_VULKAN_CORE_H
#include <vulkan/vulkan.h>
#include <pthread.h>
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
#define SSX3_VK_WAIT_NS UINT64_C(5000000000)
#define SSX3_VK_MEMORY_BUDGET UINT64_C(2147483648)
enum ssx3_vk_status {SSX3_VK_OK,SSX3_VK_ARGUMENT,SSX3_VK_PROFILE,
 SSX3_VK_LIMIT,SSX3_VK_NOMEM,SSX3_VK_SOFTWARE,SSX3_VK_ADAPTER,
 SSX3_VK_VERSION,SSX3_VK_EXTENSION,SSX3_VK_MEMORY,SSX3_VK_BUSY,
 SSX3_VK_THREAD,SSX3_VK_NOT_READY,SSX3_VK_TIMEOUT,SSX3_VK_NATIVE,
 SSX3_VK_DEVICE_LOST,SSX3_VK_PIXELS};
enum ssx3_vk_command_state {SSX3_VK_IDLE,SSX3_VK_RECORDING,
 SSX3_VK_EXECUTABLE,SSX3_VK_PENDING,SSX3_VK_POISONED};
struct ssx3_vk_error {enum ssx3_vk_status status;VkResult result;
 unsigned has_result;char operation[64],detail[256];};
/* Stable zero-initialized owner, used only by creator MAIN pthread.
 * No object copies. Native handles visible only to cooperating backend modules.
 * Surface is BORROWED, destroyed by W1 between device_close/instance_close.
 * Callers own all images/pipelines/semaphores/buffers and close them first.
 * One command transaction at a time; all Vulkan queue access serialized.
 * Actual driver testing/nonconformance warning must remain in host receipts.
 * Context/buffer original_self + contextcookie refuse copies/wrong owners.
 * Close is retryable, preserves first failure; ordinary timeout retains all
 * pending handles. Cached DEVICE_LOST is not disposal authority: qualify all
 * tracked attempts via retire_for_cleanup before ANY native child destruction.
 * That helper permits disposal only, never successful output/publication.
 * Host pointer spans must be valid/disjoint; caller quiesces raw users. This
 * API does not make arbitrary pointers safe or provide concurrent raw access. */
struct ssx3_vk_context;
struct ssx3_vk_runtime_pipeline_cache;
enum { SSX3_VK_DRAW_STAMPS=256, SSX3_VK_FRAGMENT_STAT_SLOTS=512 };
struct ssx3_vk_timing {
 struct ssx3_vk_context *owner;uintptr_t cookie;VkQueryPool pool;
 uint64_t record_start,record_end,submit_ns,wait_ns,serial,generation,samples,total_ticks,max_ticks;
 uint64_t cpu_samples,total_record_ns,total_submit_ns,total_wait_ns,last_report_ns;
 uint32_t valid_bits,period_bits;unsigned stream,recorded,pending,clock_failed;
};
struct ssx3_vk_dynamic_draw {
 PFN_vkCmdSetCullModeEXT CullMode;
 PFN_vkCmdSetFrontFaceEXT FrontFace;
 PFN_vkCmdSetDepthTestEnableEXT DepthTestEnable;
 PFN_vkCmdSetDepthWriteEnableEXT DepthWriteEnable;
 PFN_vkCmdSetDepthCompareOpEXT DepthCompareOp;
 PFN_vkCmdSetStencilTestEnableEXT StencilTestEnable;
 PFN_vkCmdSetStencilOpEXT StencilOp;
 PFN_vkCmdSetColorBlendEnableEXT ColorBlendEnable;
 PFN_vkCmdSetColorBlendEquationEXT ColorBlendEquation;
 PFN_vkCmdSetColorWriteMaskEXT ColorWriteMask;
};
struct ssx3_vk_context {
 struct ssx3_vk_dynamic_draw dynamic_draw;
 void *wait_context;
 int (*service_pending)(void *);
 int capture_fd;
#ifdef __linux__
 int draw_fd;
 VkSemaphore draw_ready;
 PFN_vkGetSemaphoreFdKHR export_ready;
#endif
 struct ssx3_vk_context *original_self;
 VkInstance instance;VkPhysicalDevice physical;VkDevice device;
 VkQueue queue;uint32_t queue_family,queue_timestamp_valid_bits;unsigned profiling_enabled,profile_gpu_batches,profile_draw_groups,draw_group_sequence,profile_fragments,profile_fragment_stride,fragment_stat_sequence,fragment_stat_unavailable_logged,profile_lighting;VkCommandPool command_pool;
 VkCommandBuffer command;VkFence fence;
 VkPhysicalDeviceProperties properties;
 VkPhysicalDeviceMemoryProperties memory;
 VkPhysicalDeviceDriverProperties driver;
 uint64_t bc_images[3],bc_upload_bytes,bc_expanded_bytes,bc_fallbacks;
 VkPhysicalDeviceFeatures enabled_features; /* Only actually supported, explicitly consumed native features. */
 pthread_t creator;uintptr_t owner_cookie;uint32_t instance_api;
 enum ssx3_vk_command_state command_state;
 uint64_t submitted,completed;unsigned initialized,closing,device_lost,wsi;
 /* Actual raw-submit attempt is distinct from accepted/submitted work.
  * in_use is conservative authority retained across loss/unknown, never a
  * completion claim. retirement_result is the latest actual fence-wait return
  * independently of error (which preserves first cause). */
 uint64_t attempted,retired_attempt;unsigned submission_in_use;
 VkResult retirement_result;unsigned has_retirement_result;
 uint32_t child_count;VkDeviceSize memory_reserved_bytes,memory_budget_bytes,memory_peak_reserved_bytes;
 uint64_t memory_reservation_refusals,geometry_arena_fallbacks,uniform_arena_fallbacks;
 uint64_t timing_generations;struct ssx3_vk_timing timing;
 uint64_t next_image_id;
 unsigned surface_maintenance_ext,swapchain_maintenance_ext;
 PFN_vkCreateRenderPass2 create_render_pass2;
 VkResolveModeFlags depth_resolve_modes,stencil_resolve_modes;
 uint32_t msaa_mask;unsigned msaa_mask_known;
 unsigned fragment_shading_rate_enabled;
 uint32_t single_sample_shading_rate_mask;
 struct ssx3_vk_runtime_pipeline_cache *runtime_caches;
 unsigned fence_spin_us;
 uint64_t fence_spin_ready,fence_spin_fallback;
 struct ssx3_vk_error error;
};
/* Partial handles remain owned on failure, including loader/native errors.
 * Instance API >=1.1, no layers, only caller SDL instance extension roster.
 * Device: one graphics+transfer
 * queue, also present-supported for non-NULLsurface, KHRswapchain then enabled.
 * WSI requires caller's explicit instance extensions VK_KHR_surface,
 * VK_KHR_get_surface_capabilities2 and VK_EXT_surface_maintenance1, plus SDL
 * platform extensions. Device enables VK_KHR_swapchain and
 * VK_EXT_swapchain_maintenance1 with queried swapchainMaintenance1 true.
 * No supported maintenance feature means explicit failure before WSI effects.
 * D1 exact authored contract uses FILL; no fillModeNonSolid feature needed.
 * Driver props via core1.2 or KHRdriver_properties on1.1; otherwise refuse. */
uint64_t ssx3_vk_timing_clock(struct ssx3_vk_timing *);
void ssx3_vk_timing_waited(struct ssx3_vk_timing *,uint64_t);
enum ssx3_vk_status ssx3_vk_timing_begin(struct ssx3_vk_context *,struct ssx3_vk_timing *,VkCommandBuffer,unsigned);
void ssx3_vk_timing_end(struct ssx3_vk_timing *,VkCommandBuffer);
enum ssx3_vk_status ssx3_vk_timing_retire(struct ssx3_vk_context *,struct ssx3_vk_timing *,VkResult);
enum ssx3_vk_status ssx3_vk_timing_close(struct ssx3_vk_context *,struct ssx3_vk_timing *);
enum ssx3_vk_status ssx3_vk_instance_open(struct ssx3_vk_context *,uint32_t,const char *const *);
enum ssx3_vk_status ssx3_vk_device_open(struct ssx3_vk_context *,VkSurfaceKHR);
enum ssx3_vk_status ssx3_vk_msaa_capabilities(struct ssx3_vk_context *,uint32_t *);
enum ssx3_vk_status ssx3_vk_device_close(struct ssx3_vk_context *);
enum ssx3_vk_status ssx3_vk_instance_close(struct ssx3_vk_context *);
/* Bounded enumerate/retry, exact one qualifying GPU; no software fallback.
 * Required flags are hard constraints. Preferred flags select first fitting
 * type only within memoryTypeBits; fail if no required type. */
/* Shared backend raw-call recorder: VK_SUCCESS returnsOK without overwriting
 * prior failure. Native failure preserves actual result/op; DEVICE_LOST marks
 * core terminal. It never labels policy refusal as a native VkResult. */
enum ssx3_vk_status ssx3_vk_native_error(struct ssx3_vk_context *,VkResult,const char *operation,const char *detail);
/* Original child owners register once before their first native creation and
 * unregister after all partial children have actually been destroyed. Device
 * close refuses any live child. Allocation ledger caps queried VkDeviceMemory
 * only; excludes driver-internal memory. Reservation failure has no nativecall. */
enum ssx3_vk_status ssx3_vk_child_open(struct ssx3_vk_context *);
enum ssx3_vk_status ssx3_vk_child_close(struct ssx3_vk_context *);
enum ssx3_vk_status ssx3_vk_memory_reserve(struct ssx3_vk_context *,VkDeviceSize);
enum ssx3_vk_status ssx3_vk_memory_release(struct ssx3_vk_context *,VkDeviceSize);
enum ssx3_vk_status ssx3_vk_memory_type(struct ssx3_vk_context *,uint32_t,VkMemoryPropertyFlags,VkMemoryPropertyFlags,uint32_t *);
struct ssx3_vk_buffer {
 struct ssx3_vk_buffer *original_self;
 struct ssx3_vk_context *owner;uintptr_t owner_cookie;
 VkBuffer buffer;VkDeviceMemory memory;void *mapped;
 VkDeviceSize size,allocation_size;VkMemoryPropertyFlags properties;
 unsigned registered;
};
/* Allocate one VkDeviceMemory per buffer, no external memory or aliasing.
 * Map whole allocation if HOST_VISIBLE required. Partial owner retained.
 * Write/read validate ranges, HOST_VISIBLE map, no pending command before CPU
 * access. Noncoherent flush/invalidate WHOLE_SIZE from offset0, entire mapped
 * allocation avoids atom round-up overflow; no coherent skip of GPU barriers. */
enum ssx3_vk_status ssx3_vk_buffer_open(struct ssx3_vk_context *,struct ssx3_vk_buffer *,VkDeviceSize,VkBufferUsageFlags,VkMemoryPropertyFlags,VkMemoryPropertyFlags);
enum ssx3_vk_status ssx3_vk_buffer_write(struct ssx3_vk_context *,struct ssx3_vk_buffer *,VkDeviceSize,const void *,VkDeviceSize);
enum ssx3_vk_status ssx3_vk_buffer_read(struct ssx3_vk_context *,struct ssx3_vk_buffer *,VkDeviceSize,void *,VkDeviceSize);
enum ssx3_vk_status ssx3_vk_buffer_close(struct ssx3_vk_context *,struct ssx3_vk_buffer *);
/* begin exposes ctx.command; R1/D1/W1 record exact barriers/layout/access.
 * submit ends command, resets fence, submits once. Wait stage mask per binary
 * wait semaphore, all arrays count<=4. Caller owns semaphore consumption/reuse.
 * No signal/present-completion claim from submit or command fence alone.
 * Track command-end/fence-reset/queue-submit exact failure stage.
 * QueueSubmit HOST/DEVICE OOM leaves command EXECUTABLE/unsubmitted, resources
 * and semaphores unaffected per spec, reset fence UNSIGNALED. No fake PENDING
 * wait. W1 acquire-fence-only path retains image; discard then release image
 * after actual acquisition-fence completion, no acquire semaphore to drain.
 * UNKNOWN/VALIDATION_FAILED quarantines uncertain state; DEVICE_LOST terminal.
 * wait timeout_ns must be<=SSX3_VK_WAIT_NS; zero is a real fence poll.
 * wait TIMEOUT leaves PENDING/resources live. Only real fenceSUCCESS marks
 * completed; wait/discard next call never duplicates submit. */
enum ssx3_vk_status ssx3_vk_command_begin(struct ssx3_vk_context *);
enum ssx3_vk_status ssx3_vk_command_submit(struct ssx3_vk_context *,uint32_t,const VkSemaphore *,const VkPipelineStageFlags *,uint32_t,const VkSemaphore *);
enum ssx3_vk_status ssx3_vk_submit_draw_batch(struct ssx3_vk_context *);
VkResult ssx3_vk_wait_fence(struct ssx3_vk_context *,VkFence,uint64_t,unsigned);
enum ssx3_vk_status ssx3_vk_command_wait(struct ssx3_vk_context *,uint64_t timeout_ns);
enum ssx3_vk_status ssx3_vk_command_discard(struct ssx3_vk_context *);
/* Disposal-only whole command-family settlement. Before ANY raw child free:
 * call this even after cached DEVICE_LOST or submit-loss with submitted0.
 * If submission_in_use1, actually wait its fence up to5seconds despite loss.
 * Native SUCCESS/DEVICE_LOST retires for disposal only; preserves first error,
 * terminal loss and consumer uncertainty. Cleanup never increments completed.
 * TIMEOUT/other refusal retains all handles, reports current actual result in
 * retirement_result/has_retirement_result; no cached loss masks this failure.
 * No queue attempt means no invented fence wait. Known unsubmitted commands
 * may be discarded; nonlost POISONED remains quarantined. No replay/publication.
 * WSI acquire/present attempts need their own exact fence disposal proofs. */
enum ssx3_vk_status ssx3_vk_retire_for_cleanup(struct ssx3_vk_context *);
/* Ordinary close uses bounded command fences only. W1 actual maintenance1
 * present fences separately prove WSI retirement. No unbounded queue/device
 * WaitIdle call in normal paths; only qualified terminal disposal is allowed. */
#ifdef __cplusplus
}
#endif
#endif
