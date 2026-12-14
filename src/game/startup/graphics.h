#ifndef SSX3_STARTUP_NATIVE_GRAPHICS_H
#define SSX3_STARTUP_NATIVE_GRAPHICS_H
#include "platform/common/gpu_window.h"
#define SSX3_STARTUP_NATIVE_GRAPHICS_V1 1u
typedef struct ssx3_startup_native_graphics ssx3_startup_native_graphics;
struct ssx3_host_menu_input;
struct ssx3_host_menu_input *ssx3_startup_native_graphics_menu_input(ssx3_startup_native_graphics *);
struct ssx3_host_video_observation;
int ssx3_startup_native_graphics_video_observe(void *,struct ssx3_host_video_observation *);
struct ssx3_host_video_preferences;
struct ssx3_host_video_capabilities;
int ssx3_startup_native_graphics_video_apply(void *,const struct ssx3_host_video_preferences *,unsigned *);
int ssx3_startup_native_graphics_video_capabilities(void *,struct ssx3_host_video_capabilities *);
int ssx3_startup_native_graphics_video_cancel_wait(void *);
typedef struct ssx3_startup_native_graphics_producer ssx3_startup_native_graphics_producer;
struct ssx3_host_video_quality;
void ssx3_startup_native_graphics_texture_quality(const ssx3_startup_native_graphics_producer *,struct ssx3_host_video_quality *);
typedef enum {SSX3_NATIVE_GRAPHICS_OK=0,SSX3_NATIVE_GRAPHICS_ARGUMENT,
 SSX3_NATIVE_GRAPHICS_THREAD,SSX3_NATIVE_GRAPHICS_STATE,SSX3_NATIVE_GRAPHICS_BUSY,
 SSX3_NATIVE_GRAPHICS_RESOURCES,SSX3_NATIVE_GRAPHICS_QUEUE,
 SSX3_NATIVE_GRAPHICS_NATIVE,SSX3_NATIVE_GRAPHICS_WINDOW,SSX3_NATIVE_GRAPHICS_TIMEOUT,
 SSX3_NATIVE_GRAPHICS_UNSUPPORTED,SSX3_NATIVE_GRAPHICS_HOST_CLOSED}
 ssx3_native_graphics_code;
typedef enum {SSX3_NATIVE_GRAPHICS_CREATE=1,SSX3_NATIVE_GRAPHICS_STATE_SELECT,
 SSX3_NATIVE_GRAPHICS_CLEAR,SSX3_NATIVE_GRAPHICS_PRESENT,SSX3_NATIVE_GRAPHICS_DESTROY,
 SSX3_NATIVE_GRAPHICS_RESET_RUNTIME,SSX3_NATIVE_GRAPHICS_RESOURCE_RETIRE,
 SSX3_NATIVE_GRAPHICS_RESOURCE_CREATE}
 ssx3_native_graphics_operation;
typedef struct {
 uint32_t version,wait_ms;
 struct ssx3_native_gpu_window_options native;
} ssx3_native_graphics_options;
typedef struct {
 ssx3_native_graphics_code code;
 int native_error,cleanup_error; /* actual core POSIX causes, separate from queue/SDK */
 ssx3_graphics_jobs_outcome queue;
 struct ssx3_native_gpu_window_outcome window;
 struct ssx3_native_window_error window_cause; /* actual copied C1 lower SDK cause */
 ssx3_graphics_job_result native_result;
 struct ssx3_vk_error native_image_error;unsigned has_native_image_error;
 uint32_t release_consumed; /* resource loan or producer close; authoritative even on error */
} ssx3_native_graphics_outcome;
enum ssx3_clear_aspect { SSX3_CLEAR_COLOR=1, SSX3_CLEAR_DEPTH=2, SSX3_CLEAR_STENCIL=4 };
typedef struct {
 unsigned aspects; uint8_t rgba[4]; float depth; uint8_t stencil;
} ssx3_native_graphics_clear;
typedef struct {
 uint64_t core_generation,operation_generation,factory_generation,resource_generation;
 ssx3_native_graphics_operation operation;
 uint32_t source_phase,state_value,color_index,complete,present_acknowledged;
 uint32_t job_count;
 ssx3_graphics_job_ticket tickets[2];ssx3_graphics_job_result results[2];
 ssx3_native_window_receipt present; /* copied diagnostics, never retaining */
} ssx3_native_graphics_receipt;
typedef struct {
 uint64_t generation;uint32_t producer_live,closing,present_pending,present_failed;
 ssx3_graphics_job_ticket present_ticket;
 struct ssx3_native_gpu_window_state native;
 ssx3_native_graphics_outcome first_cause;
} ssx3_native_graphics_state;
typedef struct {
 struct ssx3_native_gpu_window_progress native;
 uint32_t present_ready;ssx3_graphics_job_ticket present_ticket;
} ssx3_native_graphics_progress;
/* MAIN creates one genuine C1 service+shown window; exactly one separate
   producer endpoint. Stable original owner slots and joined native lifetimes.
   No guest address/CPU/frame/SDK pointer enters this module. Native source
   profile only: CREATE, STATE0, CLEAR, PRESENT0, CLEAR, PRESENT0, CLEAR, STATE11.
   CREATE issues real C3 factory/resource jobs; CLEAR issues native color/depth/
   stencil work. STATE stores opaque native selected mode only: no original
   93DWORD/internalGPU-command-field equality. Native color0/1/0 selection is
   explicit policy, advances only after real native window ACK, not an original
   flip/counter/MMIO claim. Main authenticates source ABI and owns publication.
   Every failure retains first actual native/SDK/queue/cleanup cause. TIMEOUT
   preserves pending job/lease; resume advances SAME operation without resubmit.
   Each blocking operation releases core locks before X03 waits. Producer and
   MAIN never execute each other's SDK operations or fabricate guest success. */
ssx3_native_graphics_outcome ssx3_startup_native_graphics_create(
 ssx3_startup_native_graphics **,const ssx3_native_graphics_options *);
/* Creates an actual lifecycle with no source-phase or caller-site admission.
   Legacy construction remains available to old standalone clients. */
ssx3_native_graphics_outcome ssx3_startup_native_graphics_create_runtime(
 ssx3_startup_native_graphics **,const ssx3_native_graphics_options *);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_device_destroy(
 ssx3_startup_native_graphics_producer *,ssx3_native_graphics_receipt *);
/* Retire the current resource, then create its replacement under the same
 * factory/window. Pending resumes through the existing resume API. */
ssx3_native_graphics_outcome ssx3_startup_native_graphics_reset_runtime(
 ssx3_startup_native_graphics_producer *,const struct ssx3_host_graphics_configuration *,ssx3_native_graphics_receipt *);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_resource_retire_runtime(
 ssx3_startup_native_graphics_producer *,ssx3_native_graphics_receipt *);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_resource_create_runtime(
 ssx3_startup_native_graphics_producer *,const struct ssx3_host_graphics_configuration *,ssx3_native_graphics_receipt *);
/* On MAIN, hide/show the same owned SDL window and verify actual flags. */
ssx3_native_graphics_outcome ssx3_startup_native_graphics_blank_runtime(
 ssx3_startup_native_graphics_producer *,unsigned blank);
/* MAIN query: UNOWNED=0, OWNED=1, BUSY=2, ERROR=-1. For OWNED,
 * focused is the actual SDL focus captured immediately before our hide. */
enum {SSX3_BLANK_FOCUS_ERROR=-1,SSX3_BLANK_FOCUS_UNOWNED=0,
 SSX3_BLANK_FOCUS_OWNED=1,SSX3_BLANK_FOCUS_BUSY=2};
int ssx3_startup_native_graphics_owned_blank_focus(ssx3_startup_native_graphics *,uint32_t,unsigned *);
/* Current real producer-owned identities, queried on the producer thread. */
/* MAIN queries the live SDL/Vulkan window; the bound producer waits on the
 * existing condition without holding the core lock while MAIN does so. */
ssx3_native_graphics_outcome ssx3_startup_native_graphics_producer_display_state(
 ssx3_startup_native_graphics_producer *,struct ssx3_native_gpu_window_state *);
int ssx3_startup_native_graphics_producer_resources(
 ssx3_startup_native_graphics_producer *,uint64_t *,uint64_t *,uint32_t *,uint32_t *);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_producer_open(
 ssx3_startup_native_graphics *,ssx3_startup_native_graphics_producer **);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_device_create(
 ssx3_startup_native_graphics_producer *,const struct ssx3_host_graphics_configuration *,ssx3_native_graphics_receipt *);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_set_state(
 ssx3_startup_native_graphics_producer *,uint32_t,ssx3_native_graphics_receipt *);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_clear(
 ssx3_startup_native_graphics_producer *,const ssx3_native_graphics_clear *,ssx3_native_graphics_receipt *);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_present(
 ssx3_startup_native_graphics_producer *,uint32_t,ssx3_native_graphics_receipt *);
/* Worker-thread query of the exact currently active operation; -1 means invalid owner. */
int ssx3_startup_native_graphics_operation_pending(ssx3_startup_native_graphics_producer *);
int ssx3_startup_native_graphics_surface_extent(ssx3_startup_native_graphics_producer *,uint32_t *,uint32_t *);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_resume(
 ssx3_startup_native_graphics_producer *,ssx3_native_graphics_receipt *);
/* Producer close consumes its exact original owner slot after its genuine
   result leases, outstanding ACKs and waits drain. MAIN RETIRE may still be
   pending and must be pumped separately before native teardown.
   Device remains genuinely owned by C3 until MAIN native shutdown/destroy;
   this never claims an original library Release or guest device free. */
ssx3_native_graphics_outcome ssx3_startup_native_graphics_producer_close(
 ssx3_startup_native_graphics_producer **);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_pump(
 ssx3_startup_native_graphics *,ssx3_native_graphics_progress *);
/* MAIN opts into cooperative retirement before starting Source. */
ssx3_native_graphics_outcome ssx3_startup_native_graphics_cooperative_close(ssx3_startup_native_graphics *);
/* Consume the exact retained ticket after a real close receipt: acknowledge
 * an already presented frame or decline the genuinely unpresented work. */
ssx3_native_graphics_outcome ssx3_startup_native_graphics_cancel_present_on_close(ssx3_startup_native_graphics *,const ssx3_graphics_job_ticket *);
/* Native MAIN input lifecycle on this exact window. Source actors must be
 * stopped/joined while MAIN continues pumping before input_close. */
struct ssx3_native_gpu_window_outcome ssx3_startup_native_graphics_input_open(ssx3_startup_native_graphics *,ssx3_host_input *,ssx3_host_input_sdl *,uint32_t,uint32_t);
int ssx3_startup_native_graphics_input_attached(ssx3_startup_native_graphics *);
struct ssx3_native_gpu_window_outcome ssx3_startup_native_graphics_input_dispatch(ssx3_startup_native_graphics *);
struct ssx3_native_gpu_window_outcome ssx3_startup_native_graphics_input_close(ssx3_startup_native_graphics *);
struct ssx3_native_gpu_window_outcome ssx3_startup_native_graphics_input_controller(ssx3_startup_native_graphics *,unsigned,struct ssx3_native_controller **);
struct ssx3_native_gpu_window_outcome ssx3_startup_native_graphics_input_port_snapshot(ssx3_startup_native_graphics *,unsigned,ssx3_host_input_selection *,uint64_t *);
struct ssx3_native_gpu_window_outcome ssx3_startup_native_graphics_input_roster(ssx3_startup_native_graphics *,ssx3_host_input_sdl_device_info *,uint32_t,uint32_t *);
struct ssx3_native_gpu_window_outcome ssx3_startup_native_graphics_input_bind(ssx3_startup_native_graphics *,unsigned,const ssx3_host_input_selection *,const ssx3_host_input_map_config *,const struct ssx3_native_control_binding *,size_t,int,int);
struct ssx3_native_gpu_window_outcome ssx3_startup_native_graphics_input_unbind(ssx3_startup_native_graphics *,unsigned);
/* Explicit MAIN operation on exact successful pending READBACK ticket. Holds
   original C1 receipt/MAIN lease through actual present and positive ACK.
   BUSY keeps same ticket/receipt for retry. Producer has its independent result
   lease; after actual MAIN ACK it releases/waits ACKABLE/ACKs real queue work.
   No auto-present in pump and no present success from readback completion. */
ssx3_native_graphics_outcome ssx3_startup_native_graphics_present_completed_readback(
 ssx3_startup_native_graphics *,const ssx3_graphics_job_ticket *);
/* MAIN may retain the actual presented receipt before acknowledging it. */
ssx3_native_graphics_outcome ssx3_startup_native_graphics_present_before_ack(
 ssx3_startup_native_graphics *,const ssx3_graphics_job_ticket *);
/* Borrow the actual most recently presented native readback, on MAIN. The
 * caller releases the view before another presentation or window teardown. */
ssx3_native_graphics_outcome ssx3_startup_native_graphics_present_retain(
 ssx3_startup_native_graphics *,const ssx3_graphics_job_ticket *,ssx3_native_window_view *);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_present_release(
 ssx3_startup_native_graphics *,ssx3_native_window_view *);
/* Explicit MAIN failed/native-shutdown discard on the exact active ticket,
   never successful presentation ACK. Normal published pending ACK stays BUSY;
   only cached typed DEVICE_LOST/SURFACE_LOST may use the existing discard's
   exact-original-receipt/zero-reader/native-disposal/source+ABANDONED-clock
   proof. Refusal retains upper pending state; aborted+wakeup publish only
   after positive discard/decline. Producer resume drains its normal result
   release/ACK/RETIRE with failed2; no phase/color/completion success. */
ssx3_native_graphics_outcome ssx3_startup_native_graphics_abort_readback(
 ssx3_startup_native_graphics *,const ssx3_graphics_job_ticket *);
/* MAIN-only native scheduling: sample before the pump, then wait at most
 * one millisecond for a newly published direct request. A timeout is normal;
 * neither call creates a guest event or reports operation completion. */
ssx3_native_graphics_outcome ssx3_startup_native_graphics_work_sequence(
 ssx3_startup_native_graphics *,uint64_t *);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_idle_wait(
 ssx3_startup_native_graphics *,uint64_t);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_owner_wait(
 ssx3_startup_native_graphics *,uint32_t);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_stop(
 ssx3_startup_native_graphics *,ssx3_graphics_jobs_stop_mode);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_get_state(
 ssx3_startup_native_graphics *,ssx3_native_graphics_state *);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_destroy(ssx3_startup_native_graphics **);
/* Creator-only provisioning; returns typed child authority, never raw clock.
 * Child uses the same retained clock through the private owner chain. */
ssx3_frame_clock_outcome ssx3_startup_native_graphics_alarm_open(ssx3_startup_native_graphics *,ssx3_host_clock_alarm **);
/* MAIN-only acquire/release; validates across joined actors. Up to 16 live
 * original slots; consumed release permits reuse. No opaque loan pointer may
 * be used after its owner slot is consumed, or concurrently with release.
 * Pins the actual resource/root, not immutable readback pixels. */
typedef struct ssx3_startup_native_graphics_loan ssx3_startup_native_graphics_loan;
typedef struct {
 uint64_t core_generation,service_generation,factory_generation,resource_generation;
 uint64_t subresource_generation,lease_generation;
 uint32_t role,ready,native_format,width,height,row_stride;
 uint64_t bytes;
 uint32_t actual_color_format,actual_depth_format,depth_readback_conversion;
 uint64_t actual_allocation_bytes,actual_staging_bytes;
 struct ssx3_host_graphics_plan plan;
} ssx3_native_graphics_resource_loan_info;
ssx3_native_graphics_outcome ssx3_startup_native_graphics_resource_acquire(
 ssx3_startup_native_graphics *,uint32_t,ssx3_startup_native_graphics_loan **);
ssx3_native_graphics_code ssx3_startup_native_graphics_resource_validate_code(
 const ssx3_startup_native_graphics_loan *,ssx3_native_graphics_resource_loan_info *);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_resource_validate(
 const ssx3_startup_native_graphics_loan *,ssx3_native_graphics_resource_loan_info *);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_resource_release(
 ssx3_startup_native_graphics_loan **);
/* Selected native device reset: real old bundle destruction/new allocation.
 * One root-retaining reset transaction per core; no immutable resource pin.
 * MAIN-only mutation, pure joined-actor completed receipt validation. */
typedef struct ssx3_native_graphics_reset_loan ssx3_native_graphics_reset_loan;
typedef struct {uint32_t version,mode_index,parameters[16];} ssx3_native_graphics_reset_request;
#define SSX3_NATIVE_RESET_OLD_RETIRED 1u
#define SSX3_NATIVE_RESET_NEW_CREATED 2u
#define SSX3_NATIVE_RESET_NEW_READY 4u
#define SSX3_NATIVE_RESET_COMPLETE 8u
/* Native destructive attempt began; partial failures may have SDK effects. */
#define SSX3_NATIVE_RESET_ATTEMPTED 16u
/* Same shown640x480 window/context are retained; no SDL resize/present or
 * physical interval effect is claimed. Actual Vulkan resource images replaced; logical packedD24 is backed by
 * physical D32S8 with explicit actual readback conversion. */
typedef struct {
 uint64_t reset_generation,core_generation,service_generation,factory_generation;
 uint64_t old_resource_generation,new_resource_generation;
 uint64_t old_color_generation[2],new_color_generation[2];
 uint64_t old_depth_generation,new_depth_generation,window_generation;
 uint32_t effects,complete,window_preserved;
 ssx3_native_graphics_reset_request request;
} ssx3_native_graphics_reset_receipt;
ssx3_native_graphics_outcome ssx3_startup_native_graphics_reset_open(
 ssx3_startup_native_graphics *,ssx3_native_graphics_reset_loan **);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_reset_execute(
 ssx3_native_graphics_reset_loan *,const ssx3_native_graphics_reset_request *,ssx3_native_graphics_reset_receipt *);
int ssx3_startup_native_graphics_reset_validate(const ssx3_native_graphics_reset_loan *,
 const ssx3_native_graphics_reset_receipt *original);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_reset_close(ssx3_native_graphics_reset_loan **);
typedef struct {
 uint64_t core_generation,service_generation,factory_generation,resource_generation;
 uint64_t color_generation,depth_generation,state_epoch;
 struct ssx3_gpu_gl_viewport_receipt actual;
} ssx3_native_graphics_viewport_receipt;
/* PURE exact original completed reset receipt, core lifetime remains required. */
int ssx3_startup_native_graphics_reset_current(const ssx3_startup_native_graphics *,
 const ssx3_native_graphics_reset_receipt *);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_viewport(
 ssx3_startup_native_graphics *,const ssx3_startup_native_graphics_loan *color0,
 const ssx3_startup_native_graphics_loan *depth,const struct ssx3_gpu_gl_viewport_request *,
 ssx3_native_graphics_viewport_receipt *);
/* PURE cached completed Vulkan command epoch, no SDK/getters/locks/callbacks. */
int ssx3_startup_native_graphics_viewport_current(const ssx3_startup_native_graphics *,
 const ssx3_native_graphics_viewport_receipt *);
/* Proposed original own-window input loan. MAIN pins all outer owners until
 * producer detach/destroy + positive release. Borrow denies actual native
 * window replacement/event step/destruction and enclosing cleanup. */
#include "startup/title_input_window.h"
ssx3_input_window_outcome ssx3_startup_native_graphics_input_parent(ssx3_startup_native_graphics *,ssx3_input_window_parent_callbacks *);
int ssx3_startup_native_graphics_input_borrowed(const ssx3_startup_native_graphics *);
/* Exact per-core owned-window SOFTWARE LUT loan; MAIN install/release,
 * PURE creator-serialized current across joined SOURCE. No raw window export.
 * Active exact original loan pins enclosing core cleanup before any teardown. */
ssx3_native_graphics_outcome ssx3_startup_native_graphics_gamma_install(
 ssx3_startup_native_graphics *,uint64_t expected_core_generation,
 const unsigned char[768],struct ssx3_frame_gamma_receipt *);
int ssx3_startup_native_graphics_gamma_current(const ssx3_startup_native_graphics *,
 uint64_t expected_core_generation,const struct ssx3_frame_gamma_receipt *);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_gamma_release(
 ssx3_startup_native_graphics *,struct ssx3_frame_gamma_receipt *);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_import_initial(
 ssx3_startup_native_graphics_producer *,uint64_t,uint64_t,uint32_t,const void *,size_t);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_gamma_runtime(
 ssx3_startup_native_graphics_producer *,const unsigned char[768],unsigned,unsigned *);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_texture(ssx3_startup_native_graphics_producer *,uint64_t,const struct ssx3_texture_request *);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_draw_readback(ssx3_startup_native_graphics_producer *,uint64_t,uint64_t,uint32_t,void *,void *,size_t);
struct ssx3_vk_runtime_draw_request;
struct ssx3_sdk_draw_packet;
ssx3_native_graphics_outcome ssx3_startup_native_graphics_draw_vector(ssx3_startup_native_graphics_producer *,uint64_t,uint64_t,uint32_t,uint32_t,const struct ssx3_sdk_draw_packet *,unsigned);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_draw_runtime(ssx3_startup_native_graphics_producer *,uint64_t,uint64_t,uint32_t,uint32_t,const struct ssx3_vk_runtime_draw_request *,int);

#include "rendering/textures/image_call.h"
struct ssx3_graphics;
enum ssx3_native_targets_action {SSX3_NATIVE_TARGETS_DETACH=1,SSX3_NATIVE_TARGETS_ATTACH=2,SSX3_NATIVE_TARGETS_DISPOSE_AA=3};
int ssx3_startup_native_graphics_bind_targets(ssx3_startup_native_graphics_producer *,void *,int (*)(void *,unsigned,uint32_t,uint32_t));
int ssx3_startup_native_graphics_unbind_targets(ssx3_startup_native_graphics_producer *,void *);
int ssx3_startup_native_graphics_bind_frame(ssx3_startup_native_graphics_producer *,struct ssx3_graphics *,ssx3_native_graphics_outcome (*)(struct ssx3_graphics *,unsigned cleanup));
int ssx3_startup_native_graphics_unbind_frame(ssx3_startup_native_graphics_producer *,struct ssx3_graphics *);
void ssx3_startup_native_graphics_profile_snapshot(ssx3_startup_native_graphics_producer *,const void *,uint32_t);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_image_call(
 ssx3_startup_native_graphics_producer *, struct ssx3_native_image_call *);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_display_enable(ssx3_startup_native_graphics *);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_display_pump(ssx3_startup_native_graphics *);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_display_stop(ssx3_startup_native_graphics *);
ssx3_native_graphics_outcome ssx3_startup_native_graphics_display_command_owned(ssx3_startup_native_graphics *,unsigned *);
int ssx3_startup_native_graphics_display_active(const ssx3_startup_native_graphics_producer *);
#endif
