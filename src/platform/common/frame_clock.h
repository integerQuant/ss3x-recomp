#ifndef SSX3_HOST_FRAME_CLOCK_H
#define SSX3_HOST_FRAME_CLOCK_H
#include <stdint.h>
typedef struct ssx3_host_frame_clock ssx3_host_frame_clock;
typedef enum {SSX3_FRAME_CLOCK_OK=0,SSX3_FRAME_CLOCK_ARGUMENT,SSX3_FRAME_CLOCK_POLICY,
 SSX3_FRAME_CLOCK_RANGE,SSX3_FRAME_CLOCK_BUSY,SSX3_FRAME_CLOCK_PAUSED,
 SSX3_FRAME_CLOCK_STATE,SSX3_FRAME_CLOCK_STALE,SSX3_FRAME_CLOCK_RESOURCES,
 SSX3_FRAME_CLOCK_NATIVE_ERROR,SSX3_FRAME_CLOCK_THREAD} ssx3_frame_clock_code;
typedef enum {SSX3_FRAME_CLOCK_MONOTONIC_ABSOLUTE_V1=1} ssx3_frame_clock_policy;
typedef enum {SSX3_FRAME_CLOCK_RATE=1,SSX3_FRAME_CLOCK_UNCAPPED=2} ssx3_frame_clock_mode;
typedef struct {ssx3_frame_clock_code code;int native_error;unsigned consumed;} ssx3_frame_clock_outcome;
typedef struct {unsigned version;ssx3_frame_clock_policy policy;ssx3_frame_clock_mode mode;
 uint32_t rate_numerator,rate_denominator;} ssx3_frame_clock_prepared;
typedef struct {uint64_t owner_generation,epoch,receipt_id,schedule_index;
 uint64_t wait_started_ns,deadline_ns,wake_ns,wait_duration_ns,lateness_ns,missed_deadlines;
 unsigned deadline_valid,wait_called;} ssx3_frame_clock_frame;
typedef struct {uint64_t owner_generation,epoch,origin_ns,next_schedule_index,acknowledged;
 uint64_t resolution_ns;ssx3_frame_clock_prepared prepared;unsigned paused,pending,active_alarms;} ssx3_frame_clock_state;
/* Explicit native pacing only. Exact FPS=num/den, numerator/denominator1..1e9,
 * period1ns..10s; uncapped requires both0. No default/game delta/VSYNC/present
 * or Xbox/retail framerate equivalence. Real monotonic resolution and origin.
 * deadline(i)=origin+floor(i*1e9*den/num), checked integer arithmetic. Wait
 * reads real start/wake, waits until the absolute deadline in RATE
 * (even for a past deadline, which may complete immediately);
 * native errors (including EINTR) propagate without retry or receipt. Successful
 * wake must be >=deadline. missed counts subsequent grid deadlines<=actualwake;
 * acknowledge advances to the first grid point strictly after that wake.
 * Uncapped reads real clock without sleeping; no deadline or lateness claim.
 * Values immutable while exact original frame slot remains pending; copied or
 * tampered slots cannot acknowledge. Acknowledgment means receipt consumption,
 * never presentation/completion. Pending receipt makes pause/resume/reset/destroy
 * BUSY; wait BUSY until acknowledged. Pause denies wait; resume and reset take
 * genuine new origin/epoch, no paused-time catchup; reset selects explicit mode.
 * Native valid stable disjoint owner/frame/output spans and serialized final
 * lifetime. Per-controller trylock, no raw-reader concurrent destroy guarantee.
 * At most64 nonreused controller tombstones/process, no per-frame allocation.
 * API never runs from strict policy/observer; no guest permission supplied.
 */
ssx3_frame_clock_outcome ssx3_host_frame_clock_create(ssx3_host_frame_clock **,const ssx3_frame_clock_prepared *);
ssx3_frame_clock_outcome ssx3_host_frame_clock_get_state(ssx3_host_frame_clock *,ssx3_frame_clock_state *);
struct ssx3_frame_wait_service {void *context;int (*run)(void *,uint64_t);};
ssx3_frame_clock_outcome ssx3_host_frame_clock_wait_servicing(ssx3_host_frame_clock *,ssx3_frame_clock_frame *,const struct ssx3_frame_wait_service *);
ssx3_frame_clock_outcome ssx3_host_frame_clock_wait(ssx3_host_frame_clock *,ssx3_frame_clock_frame *);
/* Cooperative native presentation: early RATE poll returns BUSY without a
 * receipt, sleep or clock-state mutation. A due poll samples real time and
 * admits the same native schedule/acknowledgment with wait_called=0. It never
 * advances a game timer or claims an OS sleep. UNCAPPED admits immediately. */
ssx3_frame_clock_outcome ssx3_host_frame_clock_poll(ssx3_host_frame_clock *,ssx3_frame_clock_frame *);
ssx3_frame_clock_outcome ssx3_host_frame_clock_acknowledge(ssx3_host_frame_clock *,ssx3_frame_clock_frame *);
ssx3_frame_clock_outcome ssx3_host_frame_clock_pause(ssx3_host_frame_clock *);
ssx3_frame_clock_outcome ssx3_host_frame_clock_resume(ssx3_host_frame_clock *);
ssx3_frame_clock_outcome ssx3_host_frame_clock_set_rate(ssx3_host_frame_clock *,const ssx3_frame_clock_prepared *);
ssx3_frame_clock_outcome ssx3_host_frame_clock_reset(ssx3_host_frame_clock *,const ssx3_frame_clock_prepared *);
ssx3_frame_clock_outcome ssx3_host_frame_clock_destroy(ssx3_host_frame_clock **);
/* Creator mints an exact-slot child of this SAME clock, without changing its
 * origin/epoch/pacing. All clock reset/pause/resume/destroy operations are BUSY
 * until the child is destroyed. One explicit bind on the actual consumer pthread
 * (with nonreused thread-birth identity); no rebind/rearm or callback/thread.
 * Stable disjoint native owner/receipt/output slots and joined final lifetimes.
 * arm requires allzero receipt; one native monotonic deadline with
 * interval0. due is nonblocking, EAGAIN=>BUSY/native_error=EAGAIN, no mutation.
 * Positive due requires one real expiration and actual now>=deadline. cancel
 * performs actual disarm; this does not claim that an already due alarm ran.
 * Exact original unchanged receipt required for due/cancel/retire. retire only
 * after due/cancel, releases the native timer once and marks retired.
 * A Linux close consumes the descriptor even on error. Destroy requires
 * retired or never armed and consumes child original owner slot. Unbound child
 * may be destroyed by creator; bound child by its exact bound thread only.
 * Errors retain actual errno and all already effected lifecycle facts.
 * At most128 nonreused child tombstones/process. No kernel149/IRQ/DPC/guest claim.
 */
typedef struct ssx3_host_clock_alarm ssx3_host_clock_alarm;
typedef struct {uint64_t owner_generation,epoch,origin_ns,now_ns,resolution_ns;} ssx3_clock_alarm_sample;
typedef struct {uint64_t owner_generation,epoch,alarm_generation,arm_id;
 uint64_t armed_ns,deadline_ns,observed_ns,expirations;
 unsigned armed,due,cancelled,retired;} ssx3_clock_alarm_receipt;
ssx3_frame_clock_outcome ssx3_host_frame_clock_alarm_open(ssx3_host_frame_clock *,ssx3_host_clock_alarm **);
ssx3_frame_clock_outcome ssx3_host_clock_alarm_bind(ssx3_host_clock_alarm *);
/* Bound native consumer waits for the next future tick of this same live
 * clock. This does not acknowledge a frame, change its schedule index, or
 * assert hardware vblank. One stable native timer is reused until owner close. */
ssx3_frame_clock_outcome ssx3_host_clock_alarm_bind_runtime(ssx3_host_clock_alarm *);
ssx3_frame_clock_outcome ssx3_host_clock_alarm_wait_next(ssx3_host_clock_alarm *);
ssx3_frame_clock_outcome ssx3_host_clock_alarm_destroy_runtime(ssx3_host_clock_alarm **);
ssx3_frame_clock_outcome ssx3_host_clock_alarm_cancel_runtime(ssx3_host_clock_alarm *);
ssx3_frame_clock_outcome ssx3_host_clock_alarm_sample(ssx3_host_clock_alarm *,ssx3_clock_alarm_sample *);
ssx3_frame_clock_outcome ssx3_host_clock_alarm_arm(ssx3_host_clock_alarm *,uint64_t,ssx3_clock_alarm_receipt *);
ssx3_frame_clock_outcome ssx3_host_clock_alarm_due(ssx3_host_clock_alarm *,ssx3_clock_alarm_receipt *);
ssx3_frame_clock_outcome ssx3_host_clock_alarm_cancel(ssx3_host_clock_alarm *,ssx3_clock_alarm_receipt *);
ssx3_frame_clock_outcome ssx3_host_clock_alarm_retire(ssx3_host_clock_alarm *,ssx3_clock_alarm_receipt *);
ssx3_frame_clock_outcome ssx3_host_clock_alarm_destroy(ssx3_host_clock_alarm **);
#endif
