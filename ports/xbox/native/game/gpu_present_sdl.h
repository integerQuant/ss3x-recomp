#ifndef SSX3_GPU_PRESENT_SDL_H
#define SSX3_GPU_PRESENT_SDL_H
#include "gpu_triangle_raster.h"
#include "gpu_vulkan_present.h"
#ifdef __cplusplus
extern "C" {
#endif
#define SSX3_GPU_PRESENT_SDL_VULKAN_V1 2u
#define SSX3_GPU_PRESENT_SDL_VIEWS 32u
typedef struct ssx3_gpu_present_sdl ssx3_gpu_present_sdl;
enum ssx3_gpu_present_sdl_status {
    SSX3_GPU_PRESENT_SDL_OK,SSX3_GPU_PRESENT_SDL_ARGUMENT,SSX3_GPU_PRESENT_SDL_PROFILE,
    SSX3_GPU_PRESENT_SDL_THREAD,SSX3_GPU_PRESENT_SDL_BUSY,SSX3_GPU_PRESENT_SDL_PAUSED,
    SSX3_GPU_PRESENT_SDL_CLOSING,SSX3_GPU_PRESENT_SDL_SDK,SSX3_GPU_PRESENT_SDL_DEVICE,
    SSX3_GPU_PRESENT_SDL_SOURCE,SSX3_GPU_PRESENT_SDL_STALE,SSX3_GPU_PRESENT_SDL_SIZE,
    SSX3_GPU_PRESENT_SDL_NOMEM,SSX3_GPU_PRESENT_SDL_LIMIT,SSX3_GPU_PRESENT_SDL_NOT_READY,
    SSX3_GPU_PRESENT_SDL_DESTINATION,SSX3_GPU_PRESENT_SDL_VULKAN
};
enum ssx3_gpu_present_sdl_stage {SSX3_GPU_PRESENT_SDL_NONE,SSX3_GPU_PRESENT_SDL_INIT,
    SSX3_GPU_PRESENT_SDL_WINDOW,SSX3_GPU_PRESENT_SDL_RENDERER,SSX3_GPU_PRESENT_SDL_TEXTURE,
    SSX3_GPU_PRESENT_SDL_UPDATE,SSX3_GPU_PRESENT_SDL_CLEAR,SSX3_GPU_PRESENT_SDL_COPY,
    SSX3_GPU_PRESENT_SDL_READBACK,SSX3_GPU_PRESENT_SDL_RETAIN,SSX3_GPU_PRESENT_SDL_RELEASE};
struct ssx3_gpu_present_sdl_options {unsigned profile,flags;uint32_t width,height;size_t maximum_readback_bytes;};
struct ssx3_gpu_present_sdl_request {
    uint64_t target_generation,texture_resource_identity;
    struct ssx3_gpu_vertex_batch_identity source;
};
/* terminal is sticky actual cause, native_error preserves first cause,
 * cleanup_error/valid is the current blocked disposal wait. Cleanup success
 * permits disposal only; terminal never permits a new source/native submit. */
struct ssx3_gpu_present_sdl_error {
    enum ssx3_gpu_present_sdl_status status;
    enum ssx3_gpu_present_sdl_stage stage;
    enum ssx3_gpu_triangle_raster_status raster;
    char sdk_error[192];struct ssx3_vk_error native_error;struct ssx3_vk_error cleanup_error;unsigned has_cleanup_error;struct ssx3_vk_present_terminal terminal;
};
/* Immutable actual native Vulkan image readback RGBA32 copy. Exact registered unchanged
 * native view slot owns lifetime; copies of descriptor/pointer never retain.
 * Readback occurs BEFORE vkQueuePresentKHR; present_invoked records its call only, never successful physical scanout, GPU completion or guest frame. */
struct ssx3_gpu_present_sdl_view {
    const unsigned char *rgba;
    uint32_t width,height,window_id,present_invoked;
    size_t bytes,row_stride;
    uint64_t owner_generation,receipt_id,lease_id;
    struct ssx3_gpu_present_sdl_request target;
    uint32_t vulkan_acquired,vulkan_submitted,vulkan_transfer_completed,vulkan_present_accepted,vulkan_present_retired,vulkan_suboptimal;

};
struct ssx3_gpu_present_sdl_state {
    uint64_t owner_generation,receipt_id;
    uint32_t width,height,window_id,active_views;
    unsigned paused,closing;
};
/* Caller MUST invoke creation and every API on the application MAIN thread;
 * creator SDL thread identity is checked thereafter, but cannot prove main.
 * Original owner** slot stable. Native pointers valid/disjoint. Existing SDL
 * subsystem references may coexist; this owner balances its own VIDEO ref only,
 * never SDL_Quit or global hints/events. Hidden SDL_WINDOW_VULKAN, actual x11/wayland surface and native
 * swapchain transfer/readback; profile2 only, no dummy driver fallback.
 * Failed native creation can return a partial closing owner; preserve/destroy it.
 * present_retired means native resource reuse, never physical display/scanout.
 * Source/window axes1..2048, readback budget<=16MiB. No visible window request. */
enum ssx3_gpu_present_sdl_status ssx3_gpu_present_sdl_create(ssx3_gpu_present_sdl **,
    const struct ssx3_gpu_present_sdl_options *,struct ssx3_gpu_present_sdl_error *);
/* Complete retained real raster target, exact target/source identities and same
 * dimensions. Actual Vulkan upload, transfer fence and equal native image readback
 * must succeed before accepted vkQueuePresentKHR and maintenance1 resource
 * retirement permit publication. CPU raster is independently a reference input. Old receipt preserved on failure;
 * Native image/queue side effects may already have occurred and are not
 * rolled back. Sources live in TWO stable heap lease slots through copy/readback/
 * present and receipt publication. Failed pending release remains owned for
 * retry, never a stack lease. Active receipt readers deny replacement/resize. */
enum ssx3_gpu_present_sdl_status ssx3_gpu_present_sdl_submit(ssx3_gpu_present_sdl *,
    ssx3_gpu_triangle_raster *,const struct ssx3_gpu_present_sdl_request *);
/* Typed real4-sample source. Exact native surface+raster/source generation and
 * packed resolve geometry required. Independently retains the immutable sample
 * view through SDK upload/readback/receipt lifetime. Only resolvedRGBA is uploaded
 * to the native Vulkan swapchain; all four authoritative depths stay retained, never flattened into
 * legacy depth. Existing readback receipt records raster/source identity;
 * surface generation is checked on submission and retained internally.
 * Same main-thread, pause/resize/views/error/cleanup rules as legacy submit. */
enum ssx3_gpu_present_sdl_status ssx3_gpu_present_sdl_submit_samples(ssx3_gpu_present_sdl *,
    ssx3_gpu_triangle_raster *,const struct ssx3_gpu_sample_surface_identity *);
enum ssx3_gpu_present_sdl_status ssx3_gpu_present_sdl_pause(ssx3_gpu_present_sdl *,unsigned paused);
/* Transactional replacement hidden Vulkan window/surface/swapchain, including
 * actual observed window/drawable/surface extent checks. Partial next-device
 * owner is retained for cleanup; the old device stays owned until replacement. Invalidates old
 * receipt only on success, retires retained source; pause state is preserved. */
enum ssx3_gpu_present_sdl_status ssx3_gpu_present_sdl_resize(ssx3_gpu_present_sdl *,uint32_t,uint32_t);
enum ssx3_gpu_present_sdl_status ssx3_gpu_present_sdl_retain(ssx3_gpu_present_sdl *,struct ssx3_gpu_present_sdl_view *);
enum ssx3_gpu_present_sdl_status ssx3_gpu_present_sdl_release(ssx3_gpu_present_sdl *,struct ssx3_gpu_present_sdl_view *);
enum ssx3_gpu_present_sdl_status ssx3_gpu_present_sdl_pixel(ssx3_gpu_present_sdl *,
    const struct ssx3_gpu_present_sdl_view *,uint32_t,uint32_t,unsigned char rgba[4]);
enum ssx3_gpu_present_sdl_status ssx3_gpu_present_sdl_get_state(ssx3_gpu_present_sdl *,struct ssx3_gpu_present_sdl_state *);
enum ssx3_gpu_present_sdl_status ssx3_gpu_present_sdl_last_error(ssx3_gpu_present_sdl *,struct ssx3_gpu_present_sdl_error *);
/* Caller quiesces every current/future call and pointer reader before destroy
 * or view release; never accesses freed pointers. Creator thread + trylock
 * serialization, active readers BUSY before effects. Mark CLOSING, retire native work, then release
 * both exact source slots, preserving heap cleanup authority on lower BUSY.
 * Vulkan children/device/surface/instance/window destroyed in order; own VIDEO ref balanced;
 * successful original-slot-only destruction frees/clears owner. SDL objects
 * are exclusively owned; externally destroying them invalidates device state,
 * detected window withdrawal permits cleanup without double destruction. */
enum ssx3_gpu_present_sdl_status ssx3_gpu_present_sdl_destroy(ssx3_gpu_present_sdl **);
#ifdef __cplusplus
}
#endif
#endif
