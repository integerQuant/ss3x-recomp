#ifndef SSX3_HOST_FRAME_PRESENT_H
#define SSX3_HOST_FRAME_PRESENT_H
#include "host_frame_clock.h"
#include "gpu_vulkan_present.h"
#include "host_frame_gamma.h"
#include "gpu_gl_surface.h"
#include "host_graphics_service.h"
#include "loading_ui_protocol.h"
#define SSX3_FRAME_PRESENT_VULKAN_V1 2u
#define SSX3_FRAME_PRESENT_WINDOWED 1u
#define SSX3_FRAME_PRESENT_FIT_NEAREST_OPAQUE 2u
#define SSX3_FRAME_PRESENT_FIT_LINEAR_OPAQUE 4u
#define SSX3_FRAME_PRESENT_FIT_MASK (SSX3_FRAME_PRESENT_FIT_NEAREST_OPAQUE|SSX3_FRAME_PRESENT_FIT_LINEAR_OPAQUE)
typedef struct ssx3_host_frame_present ssx3_host_frame_present;
enum ssx3_frame_present_code {SSX3_FRAME_PRESENT_OK=0,SSX3_FRAME_PRESENT_ARGUMENT,
 SSX3_FRAME_PRESENT_PROFILE,SSX3_FRAME_PRESENT_LIMIT,SSX3_FRAME_PRESENT_RESOURCES,
 SSX3_FRAME_PRESENT_THREAD,SSX3_FRAME_PRESENT_BUSY,SSX3_FRAME_PRESENT_PAUSED,
 SSX3_FRAME_PRESENT_CLOSING,SSX3_FRAME_PRESENT_STATE,SSX3_FRAME_PRESENT_STALE,
 SSX3_FRAME_PRESENT_SOURCE,SSX3_FRAME_PRESENT_CLOCK,SSX3_FRAME_PRESENT_SDL,
 SSX3_FRAME_PRESENT_PIXELS,SSX3_FRAME_PRESENT_DISPLAY,SSX3_FRAME_PRESENT_VULKAN,SSX3_FRAME_PRESENT_RESTORED};
enum ssx3_frame_present_kind {SSX3_FRAME_PRESENT_TRANSFER=1,SSX3_FRAME_PRESENT_DRAW=2,SSX3_FRAME_PRESENT_SEQUENCE=3,SSX3_FRAME_PRESENT_JOB_READBACK=4,SSX3_FRAME_PRESENT_JOB_IMAGE=5};
enum ssx3_frame_present_stage {SSX3_FRAME_PRESENT_NONE,SSX3_FRAME_PRESENT_CREATE,
 SSX3_FRAME_PRESENT_RETAIN,SSX3_FRAME_PRESENT_WAIT,SSX3_FRAME_PRESENT_UPLOAD,
 SSX3_FRAME_PRESENT_COPY,SSX3_FRAME_PRESENT_READBACK,SSX3_FRAME_PRESENT_RELEASE,
 SSX3_FRAME_PRESENT_ACK};
struct ssx3_frame_present_options {unsigned version,flags;uint32_t width,height;
 size_t maximum_readback_bytes;ssx3_frame_clock_prepared pacing;
 uint32_t source_width,source_height;size_t maximum_source_bytes,maximum_staging_bytes;uint32_t startup_fallback_width,startup_fallback_height;};
struct ssx3_frame_present_request {enum ssx3_frame_present_kind kind;
 uint64_t source_owner_generation,source_publication_id;};
struct ssx3_frame_present_receipt {uint64_t owner_generation,publication_id;
 uint64_t software_gamma_installation;
 struct ssx3_frame_present_request source;ssx3_frame_clock_frame pacing;
 uint32_t width,height,window_id,present_invoked,attempts,source_draw_count;
 uint32_t observed_window_flags;char driver[16];
 unsigned output_policy,alpha_policy;uint32_t source_width,source_height,source_scale,viewport_x,viewport_y,viewport_width,viewport_height;
 struct ssx3_graphics_service_readback job_source;
    uint32_t vulkan_acquired,vulkan_submitted,vulkan_transfer_completed,vulkan_present_accepted,vulkan_present_retired,vulkan_suboptimal;
    enum ssx3_loading_present_content_policy present_content_policy;
    uint32_t pixel_defined,pixel_oracle_checked;
};
struct ssx3_frame_present_view {const unsigned char *rgba;
 const struct ssx3_frame_present_receipt *receipt;size_t bytes,row_stride;
 uint64_t owner_generation,publication_id,lease_id;
 const struct ssx3_gpu_gl_draw_record *source_records;uint32_t source_draw_count;
 uint32_t pixel_defined;};
struct ssx3_frame_present_state {uint64_t owner_generation,publication_id,discarded_attempts;
 uint32_t width,height,window_id,active_views;unsigned paused,closing,candidate,pending_ack,active_alarms,active_gamma;
 unsigned candidate_present_accepted;
 uint32_t observed_window_flags;char driver[16];
 unsigned output_policy;uint32_t source_width,source_height;unsigned resize_pending,resize_reverted,resize_observed,initial_recovered,presented_defined;};
struct ssx3_frame_present_error {enum ssx3_frame_present_code code;
 enum ssx3_frame_present_stage stage;enum ssx3_gpu_gl_status source;
 ssx3_frame_clock_outcome clock;char sdk_error[192];
 struct ssx3_graphics_service_outcome job;struct ssx3_vk_error native_error;struct ssx3_vk_error cleanup_error;unsigned has_cleanup_error;struct ssx3_vk_present_terminal terminal;
 enum ssx3_frame_present_code resize_recovery_code;enum ssx3_frame_present_stage resize_recovery_stage;
 struct ssx3_vk_error resize_recovery_native_error;char resize_recovery_sdk_error[192];};
/* Native application MAIN thread/creator pthread only, trylock serialized.
 * Exact stable original owner**, receipt and view slots; valid disjoint native
 * storage, caller joins calls/raw readers before destruction/release. Hidden
 * SDL_WINDOW_VULKAN with native swapchain transfer/readback; balanced
 * own VIDEO ref, no SDL_Quit/global hints/events or visible window promise.
 * Explicit WINDOWED flag selects SHOWN|RESIZABLE, requires actual x11/wayland
 * SDL driver and reports queried flags/driver. Default flags0 keeps hidden
 * device and windowed metadata zero. No physical visibility/scanout/VSYNC claim.
 * No display environment override or dummy/offscreen success fallback.
 * Optional FIT_NEAREST_OPAQUE requires WINDOWED and fixed source axes/budget.
 * Output window axes/readback budget are independent, resize keeps source.
 * Fit fills limiting axis, floor minor axis, reject zero viewport; floor-center
 * bars place odd extra right/bottom. Map local cell dx to integer source cell
 * floor(((2*dx+1)*source_width)/(2*viewport_width)), likewise y, using uint64.
 * CPU staging copies actual nearest source RGB and explicitly sets A255; bars
 * are(0,0,0,255), no blending or SDL scaling. Same-size upload/full readback
 * must equal stage. Real RAW source/records remain leased through ACK. Each of
 * sourceRGBA/staging/readback use their own explicit budgets;2bounded frame
 * slots own readback+stage, plus lower-source/driver storage. No clamp/fallback.
 * Receipt policy1/alpha1 identifies opaque nativefit with actual fixed source
 * and output viewport. State policy1/source axes configured. Default exact
 * profiles require appended fit options zero and leave fit metadata zero.
 * Explicit pacing policy; two bounded frame slots.
 *
 * SEQUENCE kind uses genuine retain/release_sequence, never a legacy view.
 * Successful publication copies actual ordered1..8 draw records to the session;
 * retained views expose historical immutable metadata, not source lease authority.
 * source_draw_count/source_records are zero/NULL for legacy transfer/draw.
 *
 * Submit retains actual typed Vulkan source in a stable candidate; exact expected
 * owner/publication and packed same-size geometry required. Then real clock
 * wait, actual Vulkan upload/copy/readback/equality, command completion, accepted
 * vkQueuePresentKHR and maintenance1 resource retirement before
 * publication. No VSYNC, physical scanout, presented/title frame,
 * game delta/clock or retail timing claim. Factory may return partial owner on
 * failure: preserve it and destroy. Source owner stays live through ACK/discard.
 *
 * Caller receipt slot starts allzero, stays valid until ACK or failed-candidate
 * discard. Success publishes it once. Failed candidate retains exact source/
 * clock ticket and receipt slot; retry uses same source and successful wait,
 * never silently rewaits after a completed ticket. Previous published copy
 * preserved on failure; private SDK effects cannot be rolled back. Discard
 * releases source and consumes an ABANDONED native pacing ticket, not a frame
 * success. Positive ACK requires exact unchanged original receipt and no output
 * views, settles native operations, releases source then clock ticket; failures retain remaining cleanup owner.
 * Retained output views are exact slots, immutable copied native readback bytes/provenance;
 * they deny replacement/resize/ACK/destroy. Copied descriptors never retain.
 */
enum ssx3_frame_present_code ssx3_host_frame_present_create(ssx3_host_frame_present **,
 const struct ssx3_frame_present_options *,struct ssx3_frame_present_error *);
enum ssx3_frame_present_code ssx3_host_frame_present_submit(ssx3_host_frame_present *,
 ssx3_gpu_gl_surface *,const struct ssx3_frame_present_request *,struct ssx3_frame_present_receipt *);
/* JOB_READBACK4 acquires a genuine C3 original-slot MAIN queue-result lease,
 * not a source publication or arbitrary caller pixels. Bounded copied actual native
 * RGBA plus full job/factory/resource/subresource/readback provenance persists
 * through exact ACK/discard. Failed copy/SDK attempt keeps lease for retry.
 * Exact registered op7 PRESENT_PREVIOUS FIRST_UNDEFINED is a separate source
 * policy, authenticated by the genuine service lease and first bank history.
 * It requires native content epochs0 and no initialized attachment, transports
 * actual bytes through real WSI transfer/present/retirement, and publishes only
 * a receipt view (rgbaNULL/bytes0/stride0/pixel_defined0), with no WSI readback or
 * pixel oracle. It does not initialize content. First actual F3 remains the
 * initializer. Retry, source lease, clock, exact ACK/discard and output readers
 * keep the same ownership protocol. No failure selects another policy.
 * Other typed source kinds retain their existing acquisition paths and zero job_source. */
enum ssx3_frame_present_code ssx3_host_frame_present_submit_image(ssx3_host_frame_present *,ssx3_host_graphics_service *,const ssx3_graphics_job_ticket *,struct ssx3_frame_present_receipt *);
enum ssx3_frame_present_code ssx3_host_frame_present_submit_readback(ssx3_host_frame_present *,
 ssx3_host_graphics_service *,const ssx3_graphics_job_ticket *,struct ssx3_frame_present_receipt *);
enum ssx3_frame_present_code ssx3_host_frame_present_retry(ssx3_host_frame_present *);
/* Terminal metadata is sticky CPU state until owner destruction. First native
 * cause, current blocked disposal wait, and actual terminal cause are distinct.
 * Strict positive ACK never consumes a terminal receipt. Existing discard may
 * explicitly abandon an exact terminal published receipt with zero readers;
 * it releases remaining source then pacing ticket once, marks abandoned (not
 * acknowledged), and clears only the original receipt slot on full success.
 * Old copied bytes/provenance remain historical. No terminal reset/reuse. */
enum ssx3_frame_present_code ssx3_host_frame_present_discard(ssx3_host_frame_present *);
enum ssx3_frame_present_code ssx3_host_frame_present_acknowledge(ssx3_host_frame_present *,struct ssx3_frame_present_receipt *);
enum ssx3_frame_present_code ssx3_host_frame_present_retain(ssx3_host_frame_present *,struct ssx3_frame_present_view *);
enum ssx3_frame_present_code ssx3_host_frame_present_release(ssx3_host_frame_present *,struct ssx3_frame_present_view *);
enum ssx3_frame_present_code ssx3_host_frame_present_pause(ssx3_host_frame_present *,unsigned paused);
enum ssx3_frame_present_code ssx3_host_frame_present_resize(ssx3_host_frame_present *,uint32_t,uint32_t);
enum ssx3_frame_present_code ssx3_host_frame_present_resize_observed(ssx3_host_frame_present *,uint32_t,uint32_t);
enum ssx3_frame_present_code ssx3_host_frame_present_reset_clock(ssx3_host_frame_present *,const ssx3_frame_clock_prepared *);
enum ssx3_frame_present_code ssx3_host_frame_present_get_state(ssx3_host_frame_present *,struct ssx3_frame_present_state *);
enum ssx3_frame_present_code ssx3_host_frame_present_last_error(ssx3_host_frame_present *,struct ssx3_frame_present_error *);
enum ssx3_frame_present_code ssx3_host_frame_present_destroy(ssx3_host_frame_present **);
/* Creator-only provisioning; returns typed child authority, never raw clock.
 * Child uses the same retained clock through the private owner chain. */
ssx3_frame_clock_outcome ssx3_host_frame_present_alarm_open(ssx3_host_frame_present *,ssx3_host_clock_alarm **);
/* Exact original software-LUT loan; see host_frame_gamma.h. */
enum ssx3_frame_present_code ssx3_host_frame_present_gamma_install(
 ssx3_host_frame_present *,const unsigned char[768],struct ssx3_frame_gamma_receipt *);
int ssx3_host_frame_present_gamma_current(
 const ssx3_host_frame_present *,const struct ssx3_frame_gamma_receipt *);
enum ssx3_frame_present_code ssx3_host_frame_present_gamma_release(
 ssx3_host_frame_present *,struct ssx3_frame_gamma_receipt *);
/* Vulkan-only profile/version2. No software renderer/GL backend. CPU source,
 * fit and gamma computations remain explicitly independent preprocessing.
 * Vulkan fields record actual acquire/submission/transfer completion/accepted
 * present/resource retirement. Retirement is never physical display/scanout.
 * Native errors retain the first cause; optional cleanup_error identifies the
 * current blocking disposal wait separately, with actual VkResult when present.
 * Partial create/resize owners remain reachable; destroy retries finite native
 * retirement before freeing window/device/source/clock authority. */
enum ssx3_frame_present_code ssx3_host_frame_present_gamma_runtime(
 ssx3_host_frame_present *,const unsigned char[768],unsigned,unsigned *);
enum ssx3_frame_present_code ssx3_host_frame_present_display_enable(ssx3_host_frame_present *);
enum ssx3_frame_present_code ssx3_host_frame_present_display_pump(ssx3_host_frame_present *);
enum ssx3_frame_present_code ssx3_host_frame_present_display_drain(ssx3_host_frame_present *);
enum ssx3_frame_present_code ssx3_host_frame_present_display_stop(ssx3_host_frame_present *);
enum ssx3_frame_present_code ssx3_host_frame_present_display_command_owned(ssx3_host_frame_present *,unsigned *);
struct ssx3_host_video_preferences;
struct ssx3_host_video_observation;
int ssx3_host_frame_present_source_quiesce(ssx3_host_frame_present *);
int ssx3_host_frame_present_source_extent(ssx3_host_frame_present *,uint32_t,uint32_t);
int ssx3_host_frame_present_source_configuration(ssx3_host_frame_present *,uint32_t,uint32_t,unsigned,unsigned);
int ssx3_host_frame_present_video_apply(ssx3_host_frame_present *,const struct ssx3_host_video_preferences *,unsigned *);
int ssx3_host_frame_present_video_observe(ssx3_host_frame_present *,struct ssx3_host_video_observation *);
struct ssx3_host_video_capabilities;
int ssx3_host_frame_present_video_capabilities(ssx3_host_frame_present *,struct ssx3_host_video_capabilities *);
struct ssx3_vk_context;
struct ssx3_vk_context *ssx3_host_frame_present_shared_context(ssx3_host_frame_present *);
enum ssx3_frame_present_code ssx3_host_frame_present_gamma_finish_stopped(ssx3_host_frame_present *,const unsigned char [768],unsigned *);
#endif
