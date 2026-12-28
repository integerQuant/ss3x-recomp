#ifndef SSX3_HOST_NATIVE_GPU_WINDOW_H
#define SSX3_HOST_NATIVE_GPU_WINDOW_H
#include "rendering/buffers/loading_ui_protocol.h"
#include "platform/common/window.h"
#include "platform/common/graphics_service.h"
#include "input/main_input_session.h"
#define SSX3_NATIVE_GPU_WINDOW_V1 1u
typedef struct ssx3_host_native_gpu_window ssx3_host_native_gpu_window;
struct ssx3_host_video_observation;
int ssx3_host_native_gpu_window_video_observe(void *,struct ssx3_host_video_observation *);
struct ssx3_host_video_preferences;
struct ssx3_host_video_capabilities;
struct ssx3_host_menu_input;
int ssx3_host_native_gpu_window_video_apply(void *,const struct ssx3_host_video_preferences *,unsigned *);
int ssx3_host_native_gpu_window_video_capabilities(void *,struct ssx3_host_video_capabilities *);
int ssx3_host_native_gpu_window_video_close_pending(void *,unsigned *);
enum ssx3_native_gpu_window_code {SSX3_NATIVE_GPU_WINDOW_OK=0,
 SSX3_NATIVE_GPU_WINDOW_ARGUMENT,SSX3_NATIVE_GPU_WINDOW_THREAD,
 SSX3_NATIVE_GPU_WINDOW_BUSY,SSX3_NATIVE_GPU_WINDOW_RESOURCES,
 SSX3_NATIVE_GPU_WINDOW_STATE,SSX3_NATIVE_GPU_WINDOW_SERVICE,
 SSX3_NATIVE_GPU_WINDOW_WINDOW,SSX3_NATIVE_GPU_WINDOW_INPUT};
struct ssx3_native_gpu_window_options {
 uint32_t version;
 ssx3_graphics_jobs_stop_mode close_mode;
 struct ssx3_graphics_service_options service;
 struct ssx3_native_window_options window;
};
struct ssx3_native_gpu_window_outcome {
 enum ssx3_native_gpu_window_code code;
 struct ssx3_graphics_service_outcome service;
 enum ssx3_native_window_code window;
 struct ssx3_native_controller_result input;
};
int ssx3_host_native_gpu_window_source_cancel(ssx3_host_native_gpu_window *);
int ssx3_host_native_gpu_window_source_quiesce(ssx3_host_native_gpu_window *);
int ssx3_host_native_gpu_window_source_extent(ssx3_host_native_gpu_window *,uint32_t,uint32_t);
int ssx3_host_native_gpu_window_source_configuration(ssx3_host_native_gpu_window *,uint32_t,uint32_t,unsigned,unsigned);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_source_change(ssx3_host_native_gpu_window *,const struct ssx3_host_graphics_configuration *,enum ssx3_graphics_service_source_action,struct ssx3_graphics_service_source_receipt *);
/* event_applied alone reports successful application. On a refused step,
 * event.fact may contain the existing peeked head for diagnostics; the other
 * receipt fields remain unapplied and convey no action/close/ACK authority. */
struct ssx3_native_gpu_window_progress {
 struct ssx3_graphics_service_progress gpu;
 struct ssx3_window_event_receipt event;
 enum ssx3_native_window_code collect,step;
 uint32_t event_applied,close_observed;
};
/* Cached composite lifecycle; ready means ordinary API construction completed,
 * not factory/GPU/device readiness. Valid even when a child has no ordinary
 * state. First construction cause and later cleanup cause stay separate. */
struct ssx3_native_gpu_window_lifecycle {
 uint64_t generation;
 uint32_t ready,cleanup_only;
 struct ssx3_native_gpu_window_outcome construction_cause,last_cleanup_cause;
};
struct ssx3_native_gpu_window_state {
 uint64_t generation;
 uint32_t closing,service_live,window_live;
 struct ssx3_graphics_service_state service;
 struct ssx3_native_window_state window;
};
/* Exactly one actual MAIN/creator service and shown native window. Fixed GPU
 * requests execute only inside MAIN pump; native producers use genuine X03
 * endpoints and blocking condition waits directly, never callbacks/GL pointers.
 * Source is exclusively a successful genuine C3 READBACK queue result. The
 * window acquires its original MAIN lease and holds it through ACK/discard;
 * copied metadata is not retaining authority. Producer owns a separate lease.
 * Positive window ACK releases MAIN lease, enabling producer ACKABLE then ACK;
 * ACK queues real MAIN RETIRE, not cleanup success or presentation permission.
 *
 * All non-producer methods require registered MAIN and creator pthread.
 * Each producer holds at most ONE simultaneous result lease per job, leaving
 * a real queue view slot for the service MAIN lease; options require >=2.
 * Producer wrappers below preserve X03 actual endpoint/thread/slot validation;
 * caller joins every producer call/thread before destroy. No asynchronous
 * pthread cancellation or competing service/window/event consumer is allowed.
 * No mutex is held while a producer blocks in X03. Stable original owner,
 * receipt and view slots plus valid disjoint native output spans are required.
 * Pump executes at most one actual GPU EXECUTE/RETIRE, then collects/steps at
 * most one owned window event; partial outcomes remain separate. BUSY retains
 * pending event/source/ACK. Foreign input/event bytes and ordering remain.
 * CLOSE seals queue using explicit close_mode, without implicit ACK/free.
 * Stop permits pump/retry/discard/ACK/retirement; queued cancellation never
 * steals claimed SDK work or retained views. Destroy refuses live producers,
 * jobs/views/work/events/ACK before cleanup and retains partial owners on error.
 * ERROR may publish a nonNULL cleanup-only original owner. Preserve its exact
 * slot and first construction cause. Only cached get_lifecycle, copied
 * last_window_error and direct destroy retry are admitted: no ordinary child
 * stop/get_state/pump/events on an unready child.
 * Normal child teardown refusal enters the same terminal cleanup-only mode;
 * source/window owners remain live until actual positive child consumption.
 * Actual Vulkan present acceptance/retirement and native pacing are not physical
 * scanout/VSYNC, title/menu/game timing, guest GPU/MMIO or retail authority.
 */
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_create(
 ssx3_host_native_gpu_window **original_owner,const struct ssx3_native_gpu_window_options *);
ssx3_graphics_jobs_outcome ssx3_host_native_gpu_window_producer_open(
 ssx3_host_native_gpu_window *,ssx3_host_graphics_producer **original_endpoint);
ssx3_graphics_jobs_outcome ssx3_host_native_gpu_window_result_read(
 ssx3_host_native_gpu_window *,const ssx3_graphics_job_result_view *,uint64_t,void *,size_t);
ssx3_graphics_jobs_outcome ssx3_host_native_gpu_window_result_release(
 ssx3_host_native_gpu_window *,ssx3_graphics_job_result_view *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_import_initial(
 ssx3_host_native_gpu_window *,uint64_t,uint64_t,uint32_t,const void *,size_t);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_source_pump(
 ssx3_host_native_gpu_window *,struct ssx3_native_gpu_window_progress *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_pump(
 ssx3_host_native_gpu_window *,struct ssx3_native_gpu_window_progress *);
/* Opt in before the applied close: the owning process joins producers before
 * explicitly stopping the service. Close receipts remain real SDL facts. */
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_cooperative_close(ssx3_host_native_gpu_window *);
/* MAIN attaches the existing process-owned SDL backend/manager after real
 * window creation; it opens no controller until the first native sample.
 * The process must stop and join input actors before close or window destroy. */
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_input_open(
 ssx3_host_native_gpu_window *,ssx3_host_input *,ssx3_host_input_sdl *,struct ssx3_host_menu_input *,struct ssx3_native_input_signal,uint32_t,uint32_t);
uint64_t ssx3_host_native_gpu_window_input_deadline(const ssx3_host_native_gpu_window *);
int ssx3_host_native_gpu_window_input_attached(const ssx3_host_native_gpu_window *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_input_close(ssx3_host_native_gpu_window *);
/* Also admitted during terminal graphics cleanup so MAIN can complete real
 * input requests before joining their source actors. */
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_input_dispatch(ssx3_host_native_gpu_window *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_input_controller(
 ssx3_host_native_gpu_window *,unsigned,struct ssx3_native_controller **);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_input_port_snapshot(ssx3_host_native_gpu_window *,unsigned,ssx3_host_input_selection *,uint64_t *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_input_roster(
 ssx3_host_native_gpu_window *,ssx3_host_input_sdl_device_info *,uint32_t,uint32_t *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_input_bind(
 ssx3_host_native_gpu_window *,unsigned,const ssx3_host_input_selection *,const ssx3_host_input_map_config *,const struct ssx3_native_control_binding *,size_t,int,int);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_input_unbind(ssx3_host_native_gpu_window *,unsigned);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_owner_wait(
 ssx3_host_native_gpu_window *,uint32_t timeout_ms);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_present_image(ssx3_host_native_gpu_window *,const ssx3_graphics_job_ticket *,ssx3_native_window_receipt *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_decline_image(ssx3_host_native_gpu_window *,const ssx3_graphics_job_ticket *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_present_readback(
 ssx3_host_native_gpu_window *,const ssx3_graphics_job_ticket *,ssx3_native_window_receipt *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_decline_readback(
 ssx3_host_native_gpu_window *,const ssx3_graphics_job_ticket *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_retry(ssx3_host_native_gpu_window *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_discard(ssx3_host_native_gpu_window *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_acknowledge(
 ssx3_host_native_gpu_window *,ssx3_native_window_receipt *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_retain(
 ssx3_host_native_gpu_window *,ssx3_native_window_view *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_release(
 ssx3_host_native_gpu_window *,ssx3_native_window_view *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_pause(ssx3_host_native_gpu_window *,unsigned);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_resize(ssx3_host_native_gpu_window *,uint32_t,uint32_t);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_discard_events(ssx3_host_native_gpu_window *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_stop(
 ssx3_host_native_gpu_window *,ssx3_graphics_jobs_stop_mode);
/* Cached MAIN-only query never enters queue/window state on partial owner. */
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_get_lifecycle(
 ssx3_host_native_gpu_window *,struct ssx3_native_gpu_window_lifecycle *);
/* PURE pinned original-owner/service plus acquire-loaded operational cache.
 * Actual terminal device/surface loss or closing permanently revokes this
 * certificate. No provider getter, SDK, mutex, TLS or logging. Exact cleanup
 * authority and CPU metadata remain separate and available after revocation. */
int ssx3_host_native_gpu_window_native_current(const ssx3_host_native_gpu_window *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_get_state(
 ssx3_host_native_gpu_window *,struct ssx3_native_gpu_window_state *);
/* Exact existing window source/clock/SDL cause; outcome.window remains the
 * separate stage code. Cleanup-only returns the exact cached actual window
 * construction/cleanup cause, never enters a partial child. No retry/reset. */
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_last_window_error(
 ssx3_host_native_gpu_window *,struct ssx3_native_window_error *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_destroy(ssx3_host_native_gpu_window **same_original_owner);
/* Creator-only provisioning; returns typed child authority, never raw clock.
 * Child uses the same retained clock through the private owner chain. */
ssx3_frame_clock_outcome ssx3_host_native_gpu_window_alarm_open(ssx3_host_native_gpu_window *,ssx3_host_clock_alarm **);
/* MAIN acquisition/release, pure joined-actor validation via service loan. */
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_resource_acquire(
 ssx3_host_native_gpu_window *,uint32_t,ssx3_graphics_service_resource_loan **);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_resource_release(
 ssx3_host_native_gpu_window *,ssx3_graphics_service_resource_loan **);
/* Same window/context/clock preserved; real service bundle replacement only.
 * Existing exact-slot clock alarms remain live and unchanged. They block
 * clock reset/window destruction, not Vulkan bundle replacement. */
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_reset(
 ssx3_host_native_gpu_window *,const struct ssx3_host_graphics_configuration *,
 struct ssx3_graphics_service_reset_receipt *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_viewport(
 ssx3_host_native_gpu_window *,uint64_t expected_resource,const struct ssx3_gpu_gl_viewport_request *,
 struct ssx3_gpu_gl_viewport_receipt *);
/* Proposed original own-window input loan. MAIN pins all outer owners until
 * producer detach/destroy + positive release. Borrow denies actual native
 * window replacement/event step/destruction and enclosing cleanup. */
#include "startup/title_input_window.h"
ssx3_input_window_outcome ssx3_host_native_gpu_window_input_parent(ssx3_host_native_gpu_window *,ssx3_input_window_parent_callbacks *);
int ssx3_host_native_gpu_window_input_borrowed(const ssx3_host_native_gpu_window *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_gamma_install(
 ssx3_host_native_gpu_window *,const unsigned char[768],struct ssx3_frame_gamma_receipt *);
int ssx3_host_native_gpu_window_gamma_current(
 const ssx3_host_native_gpu_window *,const struct ssx3_frame_gamma_receipt *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_gamma_release(
 ssx3_host_native_gpu_window *,struct ssx3_frame_gamma_receipt *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_loading_register(
 ssx3_host_native_gpu_window *,const struct ssx3_loading_registration *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_loading_unregister(
 ssx3_host_native_gpu_window *,const struct ssx3_loading_registration *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_loading_discard(
 ssx3_host_native_gpu_window *,const struct ssx3_loading_registration *,uint64_t token);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_gamma_runtime(
 ssx3_host_native_gpu_window *,const unsigned char[768],unsigned,unsigned *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_texture(ssx3_host_native_gpu_window *,uint64_t,const struct ssx3_texture_request *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_draw_readback(ssx3_host_native_gpu_window *,uint64_t,uint64_t,uint32_t,void *,void *,size_t,unsigned *);
struct ssx3_vk_runtime_draw_request;
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_draw(ssx3_host_native_gpu_window *,uint64_t,uint64_t,uint32_t,uint32_t,const struct ssx3_vk_runtime_draw_request *,int,unsigned *);

#include "rendering/textures/image_call.h"
enum ssx3_vk_status ssx3_host_native_gpu_window_native_image(ssx3_host_native_gpu_window *, struct ssx3_native_image_call *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_display_enable(ssx3_host_native_gpu_window *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_display_pump(ssx3_host_native_gpu_window *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_display_drain(ssx3_host_native_gpu_window *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_display_stop(ssx3_host_native_gpu_window *);
struct ssx3_native_gpu_window_outcome ssx3_host_native_gpu_window_display_command_owned(ssx3_host_native_gpu_window *,unsigned *);
#endif
