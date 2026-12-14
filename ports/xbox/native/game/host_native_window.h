#ifndef SSX3_HOST_NATIVE_WINDOW_H
#define SSX3_HOST_NATIVE_WINDOW_H
#include "host_window_events.h"
#define SSX3_NATIVE_WINDOW_FIT_NEAREST_OPAQUE 1u
#define SSX3_NATIVE_WINDOW_FIT_LINEAR_OPAQUE 2u
typedef struct ssx3_host_native_window ssx3_host_native_window;
typedef struct ssx3_frame_present_receipt ssx3_native_window_receipt;
typedef struct ssx3_frame_present_view ssx3_native_window_view;
enum ssx3_native_window_code {SSX3_NATIVE_WINDOW_OK=0,SSX3_NATIVE_WINDOW_ARGUMENT,
 SSX3_NATIVE_WINDOW_THREAD,SSX3_NATIVE_WINDOW_BUSY,SSX3_NATIVE_WINDOW_RESOURCES,
 SSX3_NATIVE_WINDOW_DISPLAY,SSX3_NATIVE_WINDOW_SESSION,SSX3_NATIVE_WINDOW_EVENTS,
 SSX3_NATIVE_WINDOW_STATE,SSX3_NATIVE_WINDOW_CLOSING};
struct ssx3_native_window_options {unsigned version,flags,event_capacity;
 uint32_t width,height;size_t maximum_readback_bytes;ssx3_frame_clock_prepared pacing;
 uint32_t source_width,source_height;size_t maximum_source_bytes,maximum_staging_bytes;uint32_t startup_fallback_width,startup_fallback_height;};
struct ssx3_native_window_state {uint64_t owner_generation,minimize_requests,restore_requests;
 struct ssx3_frame_present_state frame;struct ssx3_window_events_state events;
 unsigned needs_rebind,closing;};
struct ssx3_native_window_error {enum ssx3_native_window_code code;
 enum ssx3_frame_present_code session;enum ssx3_window_events_code events;
 struct ssx3_frame_present_error inner;};
/* Application MAIN/creator pthread, trylock serialized, valid disjoint native
 * stable original owner**, caller receipt/view slots, joined calls/raw readers.
 * Own one readonly frame-present session with explicit WINDOWED flag and its
 * exact window-events bridge. Requires actual x11/wayland driver and genuine
 * SHOWN|RESIZABLE VULKAN SDLwindow; no dummy fallback, environment/hints or
 * global event-filter install. Factory may return partial owner: destroy it.
 * Explicit FIT_NEAREST_OPAQUE maps to the presenter native CPUfit policy:
 * fixed source axes/source budget, independent output axes/readback+stage
 * budgets; integer nearest RGB/opaqueA255 and blackbars, actual viewport
 * metadata. Output resize keeps genuine source dimensions/owner/pub unchanged;
 * caller explicitly resubmits same still-live source for redraw, never inferred
 * authority or automatic present from an old copied output. Defaults exact.
 *
 * Directly forward ORIGINAL caller receipt/view slots to the actual presenter:
 * one genuine transfer/draw/sequence lease -> real pacing -> actual window
 * upload/copy/readback equality -> accepted and retired Vulkan presentation -> exact source and
 * clock ACK. No extra staging window, copied lease or hidden presentation.
 * Full presenter candidate/retry/discard/record-copy/BUSY/retirement contracts
 * apply unchanged; aliases above convey no independent retaining authority.
 * Receipt/state report actual driver/queried window flags, not physical
 * visibility/scanout/VSYNC, original title frame/menu or retail timing.
 *
 * Existing bridge pumps actual SDK events and immediately copies own bounded
 * resize/min/restore/close facts only. Foreign keyboard/controller/focus/QUIT
 * and all foreign-window events retain bytes/order. step acts outside filter,
 * BUSY keeps pending head; positive resize replaces actual shown window and
 * cancels captured old-ID tail. Manual resize requires empty event queue then
 * rebinds exact new SDK window. Rebind refusal reports needs_rebind and keeps
 * committed new window; collect/resize retry binding explicitly, no rollback.
 * pause calls inner policy then actual SDL Minimize/Restore request; counters
 * report invocation, queried flags asynchronous. Event-driven pause requests
 * no duplicate SDK change. CLOSE sticky policy only, never implicit ACK/free.
 * No competing consumers/source mutations of this actual owned window.
 * Destroy denies pending events/ACK/views before effects, then bridge/presenter
 * positive cleanup. No Vulkan/source ownership transfer or expanded device grant.
 */
enum ssx3_native_window_code ssx3_host_native_window_cooperative_close(ssx3_host_native_window *);
enum ssx3_native_window_code ssx3_host_native_window_close_pending(ssx3_host_native_window *,unsigned *);
enum ssx3_native_window_code ssx3_host_native_window_create(ssx3_host_native_window **,
 const struct ssx3_native_window_options *,struct ssx3_native_window_error *);
enum ssx3_native_window_code ssx3_host_native_window_submit(ssx3_host_native_window *,
 ssx3_gpu_gl_surface *,const struct ssx3_frame_present_request *,ssx3_native_window_receipt *);
/* Explicit typed service-result input; does not coerce queue bytes into GPU authority.
 * Same real source/pacing/SDL/ACK lifetime, full receipt.job_source provenance.
 * The exact registered first-undefined policy forwards actual transport and
 * present retirement only; receipt aliases preserve pixel_defined0 and expose
 * rgbaNULL/bytes0/stride0. It neither creates a new window nor initializes or
 * supplies an oracle for undefined source content. Defined inputs stay strict. */
enum ssx3_native_window_code ssx3_host_native_window_submit_image(ssx3_host_native_window *,ssx3_host_graphics_service *,const ssx3_graphics_job_ticket *,ssx3_native_window_receipt *);
enum ssx3_native_window_code ssx3_host_native_window_submit_readback(ssx3_host_native_window *,
 ssx3_host_graphics_service *,const ssx3_graphics_job_ticket *,ssx3_native_window_receipt *);
enum ssx3_native_window_code ssx3_host_native_window_retry(ssx3_host_native_window *);
enum ssx3_native_window_code ssx3_host_native_window_discard(ssx3_host_native_window *);
enum ssx3_native_window_code ssx3_host_native_window_acknowledge(ssx3_host_native_window *,ssx3_native_window_receipt *);
enum ssx3_native_window_code ssx3_host_native_window_retain(ssx3_host_native_window *,ssx3_native_window_view *);
enum ssx3_native_window_code ssx3_host_native_window_release(ssx3_host_native_window *,ssx3_native_window_view *);
enum ssx3_native_window_code ssx3_host_native_window_pause(ssx3_host_native_window *,unsigned);
enum ssx3_native_window_code ssx3_host_native_window_resize(ssx3_host_native_window *,uint32_t,uint32_t);
enum ssx3_native_window_code ssx3_host_native_window_collect(ssx3_host_native_window *);
/* Creator-only captured-head diagnostic; no consume/action/rebind/error reset.
 * STATE if empty. Read-only while input is borrowed; not current-source proof. */
enum ssx3_native_window_code ssx3_host_native_window_peek_event(ssx3_host_native_window *,struct ssx3_window_event_fact *);
enum ssx3_native_window_code ssx3_host_native_window_step(ssx3_host_native_window *,struct ssx3_window_event_receipt *);
enum ssx3_native_window_code ssx3_host_native_window_discard_events(ssx3_host_native_window *);
enum ssx3_native_window_code ssx3_host_native_window_get_state(ssx3_host_native_window *,struct ssx3_native_window_state *);
enum ssx3_native_window_code ssx3_host_native_window_last_error(ssx3_host_native_window *,struct ssx3_native_window_error *);
enum ssx3_native_window_code ssx3_host_native_window_destroy(ssx3_host_native_window **);
/* Creator-only provisioning; returns typed child authority, never raw clock.
 * Child uses the same retained clock through the private owner chain. */
ssx3_frame_clock_outcome ssx3_host_native_window_alarm_open(ssx3_host_native_window *,ssx3_host_clock_alarm **);
/* Proposed original own-window input loan. MAIN pins all outer owners until
 * producer detach/destroy + positive release. Borrow denies actual native
 * window replacement/event step/destruction and enclosing cleanup. */
#include <startup_title_input_window.h>
ssx3_input_window_outcome ssx3_host_native_window_input_parent(ssx3_host_native_window *,ssx3_input_window_parent_callbacks *);
int ssx3_host_native_window_input_borrowed(const ssx3_host_native_window *);
enum ssx3_native_window_code ssx3_host_native_window_gamma_install(
 ssx3_host_native_window *,const unsigned char[768],struct ssx3_frame_gamma_receipt *);
int ssx3_host_native_window_gamma_current(
 const ssx3_host_native_window *,const struct ssx3_frame_gamma_receipt *);
enum ssx3_native_window_code ssx3_host_native_window_gamma_release(
 ssx3_host_native_window *,struct ssx3_frame_gamma_receipt *);
enum ssx3_native_window_code ssx3_host_native_window_gamma_runtime(
 ssx3_host_native_window *,const unsigned char[768],unsigned,unsigned *);
struct ssx3_host_video_observation;
struct ssx3_host_video_preferences;
int ssx3_host_native_window_video_observe(ssx3_host_native_window *,struct ssx3_host_video_observation *);
int ssx3_host_native_window_source_quiesce(ssx3_host_native_window *);
int ssx3_host_native_window_source_extent(ssx3_host_native_window *,uint32_t,uint32_t);
int ssx3_host_native_window_source_configuration(ssx3_host_native_window *,uint32_t,uint32_t,unsigned,unsigned);
int ssx3_host_native_window_video_apply(ssx3_host_native_window *,const struct ssx3_host_video_preferences *,unsigned *);
struct ssx3_host_video_capabilities;
int ssx3_host_native_window_video_capabilities(ssx3_host_native_window *,struct ssx3_host_video_capabilities *);
struct ssx3_vk_context;
struct ssx3_vk_context *ssx3_host_native_window_shared_context(ssx3_host_native_window *);
enum ssx3_native_window_code ssx3_host_native_window_display_enable(ssx3_host_native_window *);
enum ssx3_native_window_code ssx3_host_native_window_display_pump(ssx3_host_native_window *);
enum ssx3_native_window_code ssx3_host_native_window_display_drain(ssx3_host_native_window *);
enum ssx3_native_window_code ssx3_host_native_window_display_stop(ssx3_host_native_window *);
enum ssx3_native_window_code ssx3_host_native_window_display_command_owned(ssx3_host_native_window *,unsigned *);
enum ssx3_native_window_code ssx3_host_native_window_gamma_finish_stopped(ssx3_host_native_window *,const unsigned char [768],unsigned *);
#endif
