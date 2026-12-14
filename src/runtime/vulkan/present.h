#ifndef SSX3_GPU_VULKAN_PRESENT_H
#define SSX3_GPU_VULKAN_PRESENT_H
#include "runtime/vulkan/device.h"
#include "platform/common/video_presentation.h"
struct SDL_Window;
struct ssx3_vk_image;
#ifdef __cplusplus
extern "C" {
#endif
typedef struct ssx3_vk_present ssx3_vk_present;
enum ssx3_vk_present_terminal_kind {SSX3_VK_PRESENT_TERMINAL_NONE=0,
 SSX3_VK_PRESENT_TERMINAL_DEVICE_LOST=1,SSX3_VK_PRESENT_TERMINAL_SURFACE_LOST=2};
struct ssx3_vk_present_terminal {enum ssx3_vk_present_terminal_kind kind;struct ssx3_vk_error error;};
enum ssx3_vk_present_disposal_kind {SSX3_VK_PRESENT_DISPOSAL_NONE=0,
 SSX3_VK_PRESENT_DISPOSAL_NORMAL=1,SSX3_VK_PRESENT_DISPOSAL_DEVICE_LOST=2,
 SSX3_VK_PRESENT_DISPOSAL_SURFACE_LOST=3};
enum ssx3_vk_present_stage {SSX3_VK_PRESENT_NONE,SSX3_VK_PRESENT_OPEN,
 SSX3_VK_PRESENT_ACQUIRE,SSX3_VK_PRESENT_UPLOAD,SSX3_VK_PRESENT_TRANSFER,
 SSX3_VK_PRESENT_READBACK,SSX3_VK_PRESENT_QUEUE,SSX3_VK_PRESENT_RETIRE,
 SSX3_VK_PRESENT_RELEASE};
struct ssx3_vk_present_effect {
 enum ssx3_vk_present_stage stage;
 unsigned acquired,submitted,transfer_completed,present_invoked,present_accepted,present_retired,suboptimal;
 VkResult acquire_result,present_result;uint64_t submission;
 /* CPU diagnostic reset boundary, never a native effect/completion count. */
 uint64_t diagnostic_epoch;
  unsigned content_defined,readback_performed,pixel_oracle_checked;
};
/* Main contract7be2770e. Original stable owner**, creator MAIN thread only.
 * Caller owns the SDL_WINDOW_VULKAN window/VIDEO ref until successful close.
 * The shared core outlives each surface/swapchain and every presenter command; exact real x11 or
 * wayland, RGBA/BGRA UNORM, identity transform, opaque composite,
 * TRANSFER_DST and blit destination, exact drawable extent. CPU transport
 * additionally requires TRANSFER_SRC. No alternate backend.
 * Partial create owner remains reachable and must be closed. */
enum ssx3_vk_status ssx3_vk_present_open(ssx3_vk_present **,struct ssx3_vk_context *,struct SDL_Window *,uint32_t,uint32_t);
enum ssx3_vk_status ssx3_vk_present_open_mode(ssx3_vk_present **,struct ssx3_vk_context *,struct SDL_Window *,uint32_t,uint32_t,enum ssx3_host_video_presentation);
enum ssx3_vk_status ssx3_vk_present_modes(ssx3_vk_present *,uint32_t *);
/* Packed native RGBA. Private upload/readback buffers; never retain
 * caller output pointer. Retrying a pending operation requires identical input
 * bytes. Actual buffer_read(ctx.wsi==1) is post-transfer/pre-present. All
 * offscreen source contexts have wsi0. Compare real readback BEFORE present.
 * OK requires acquire+submit+real transfer fence+equal bytes+accepted present+
 * maintenance1 retirement fence. This is resource retirement, never scanout.
 * TIMEOUT retains exact state; retries never duplicate queued work/presents. */
enum ssx3_vk_status ssx3_vk_present_execute(ssx3_vk_present *,const unsigned char *,size_t,unsigned char *,struct ssx3_vk_present_effect *);
/* Exact registered first-undefined transport is authenticated by the frame
 * adapter. Same actual upload/transfer/present/retirement, with no swapchain
 * readback, pixel comparison or returned pixel buffer. Policy and actual input
 * bytes are immutable through a pending attempt; transport does not initialize
 * logical source pixels or advance attachment content epochs. */
enum ssx3_vk_status ssx3_vk_present_execute_undefined(ssx3_vk_present *,const unsigned char *,size_t,struct ssx3_vk_present_effect *);
/* Bounded acquisition/command/presentation waits. Release acquired unpresented
 * images only after their actual uses finish; recreate unconsumed ready sem.
 * Unknown/validation results quarantine; device loss permits terminal cleanup
 * without completion/publication. No queue/device idle fallback. */
/* Strict normal settlement/ACK readiness: terminal always refuses. */
struct ssx3_gpu_present_loan;
/* The exact loan remains held until transfer completion or actual disposal.
 * Repaint and capture retain GPU-owned snapshots, never borrowed game bytes. */
enum ssx3_vk_status ssx3_vk_present_execute_image(ssx3_vk_present *,struct ssx3_gpu_present_loan *,const uint32_t [4],unsigned,const unsigned char *,struct ssx3_vk_present_effect *);
/* Caller admits genuinely defined image contents and retains their actual owner through the present fence. */
enum ssx3_vk_status ssx3_vk_present_execute_native_image(ssx3_vk_present *,struct ssx3_vk_image *,const uint32_t [4],unsigned,const unsigned char *,struct ssx3_vk_present_effect *);
enum ssx3_vk_status ssx3_vk_present_repaint_gamma(ssx3_vk_present *,const uint32_t [4],unsigned,const unsigned char [768],struct ssx3_vk_present_effect *);
enum ssx3_vk_status ssx3_vk_present_submit_image_scaled(ssx3_vk_present *,struct ssx3_gpu_present_loan *,const uint32_t [4],unsigned,const unsigned char *,unsigned,struct ssx3_vk_present_effect *);
enum ssx3_vk_status ssx3_vk_present_execute_image_scaled(ssx3_vk_present *,struct ssx3_gpu_present_loan *,const uint32_t [4],unsigned,const unsigned char *,unsigned,struct ssx3_vk_present_effect *);
enum ssx3_vk_status ssx3_vk_present_execute_native_image_scaled(ssx3_vk_present *,struct ssx3_vk_image *,const uint32_t [4],unsigned,const unsigned char *,unsigned,struct ssx3_vk_present_effect *);
enum ssx3_vk_status ssx3_vk_present_repaint_gamma_scaled(ssx3_vk_present *,const uint32_t [4],unsigned,const unsigned char [768],unsigned,struct ssx3_vk_present_effect *);
enum ssx3_vk_status ssx3_vk_present_capture_image(ssx3_vk_present *,void *,size_t);
enum ssx3_vk_status ssx3_vk_present_settle(ssx3_vk_present *);
/* Explicit disposal only. NONE on every refusal; OK with a non-NONE kind
 * only after all applicable native uses are retired. No release retry or new
 * effect/ACK from terminal disposal. Initial release SURFACE_LOST refuses;
 * later explicit dispose may close the whole swapchain without false release. */
enum ssx3_vk_status ssx3_vk_present_dispose(ssx3_vk_present *,enum ssx3_vk_present_disposal_kind *);
const struct ssx3_vk_present_terminal *ssx3_vk_present_terminal(const ssx3_vk_present *);
enum ssx3_vk_status ssx3_vk_present_close(ssx3_vk_present **);
const struct ssx3_vk_error *ssx3_vk_present_error(const ssx3_vk_present *);
/* Current refused native/cooperating operation or policy, separate from first cause.
 * has_result is true only for an actual current native result, never policy.
 * NULL when no current cleanup failure. Getter has no native effects. */
const struct ssx3_vk_error *ssx3_vk_present_cleanup_error(const ssx3_vk_present *);
#ifdef __cplusplus
}
#endif
#endif
