#ifndef SSX3_HOST_GRAPHICS_JOBS_H
#define SSX3_HOST_GRAPHICS_JOBS_H
#include <stddef.h>
#include <stdint.h>
#define SSX3_HOST_GRAPHICS_JOBS_VERSION 1u
#define SSX3_GRAPHICS_JOBS_WAIT_FOREVER UINT32_MAX
#define SSX3_GRAPHICS_JOB_CANCELLED_CODE UINT32_MAX
#define SSX3_GRAPHICS_JOBS_MAX_CAPACITY 64u
#define SSX3_GRAPHICS_JOBS_MAX_PRODUCERS 64u
#define SSX3_GRAPHICS_JOBS_MAX_VIEWS 8u
#define SSX3_GRAPHICS_JOBS_MAX_BYTES UINT64_C(134217728)
#define SSX3_GRAPHICS_JOBS_MAX_TOTAL_BYTES UINT64_C(1073741824)
typedef struct ssx3_host_graphics_jobs ssx3_host_graphics_jobs;
typedef struct ssx3_host_graphics_producer ssx3_host_graphics_producer;
typedef enum {SSX3_GRAPHICS_JOBS_OK=0,SSX3_GRAPHICS_JOBS_ARGUMENT,
 SSX3_GRAPHICS_JOBS_THREAD,SSX3_GRAPHICS_JOBS_STATE,SSX3_GRAPHICS_JOBS_STALE,
 SSX3_GRAPHICS_JOBS_BUSY,SSX3_GRAPHICS_JOBS_FULL,SSX3_GRAPHICS_JOBS_EMPTY,
 SSX3_GRAPHICS_JOBS_CLOSED,SSX3_GRAPHICS_JOBS_TIMEOUT,SSX3_GRAPHICS_JOBS_RESOURCES,
 SSX3_GRAPHICS_JOBS_NATIVE,SSX3_GRAPHICS_JOBS_RANGE,SSX3_GRAPHICS_JOBS_CLEANUP}
 ssx3_graphics_jobs_code;
typedef struct {ssx3_graphics_jobs_code code;int native_error;uint32_t consumed;}
 ssx3_graphics_jobs_outcome;
typedef struct {uint32_t version,capacity,producer_slots,views_per_job;
 uint64_t result_bytes_per_job,total_result_budget;}
 ssx3_graphics_jobs_limits;
/* Copied immutable operation-neutral native envelope; service validates exact
 * schema/operation and resolves actual registered parents/resources. IDs alone
 * never grant resources; no raw pointer/FD/GLhandle fields or borrowed payload. */
typedef struct {uint32_t schema,operation;uint64_t correlation,parent_generation,
 resource_generation;uint32_t arguments[16];} ssx3_graphics_job_request;
typedef struct {uint64_t queue_generation,producer_generation,job_generation;
 uint32_t slot,reserved;} ssx3_graphics_job_ticket;
/* Genuine executor outcome/cause. code0 means service-reported native success,
 * not guest/device success. UINT32_MAX is reserved for actual queuedcancel.
 * First operation cause remains distinct from subsequent cleanup cause. Native
 * SDK results preserve their signed bits independently of explicit validity;
 * valid0 means no SDK result, valid1 permits an actual result including zero. */
typedef struct {uint32_t code,stage,effects,flags;int native_error,cleanup_error;
 int32_t sdk_error;uint32_t cleanup_stage;int32_t cleanup_sdk_error;
 unsigned sdk_error_valid,cleanup_sdk_error_valid;
 uint64_t service_generation,resource_generation;uint32_t values[16];}
 ssx3_graphics_job_result;
typedef enum {SSX3_GRAPHICS_JOB_EXECUTE=1,SSX3_GRAPHICS_JOB_RETIRE=2}
 ssx3_graphics_job_work_kind;
typedef struct {ssx3_graphics_job_ticket ticket;uint64_t work_generation;
 ssx3_graphics_job_work_kind kind;ssx3_graphics_job_request request;
 ssx3_graphics_job_result result;uint64_t result_bytes;}
 ssx3_graphics_job_work;
typedef struct {uint32_t code,stage;int32_t sdk_error;int native_error;
 uint32_t consumed;unsigned sdk_error_valid;} ssx3_graphics_job_cleanup;
typedef enum {SSX3_GRAPHICS_RESULT_PRODUCER=1,SSX3_GRAPHICS_RESULT_OWNER=2}
 ssx3_graphics_result_role;
/* Original stable slot only; this is a copied immutable receipt, no backend or
 * arena pointer. Keep unchanged until positive release. Separate owner/producer
 * leases may retain same real job, e.g. owner through nativewindow ACK. */
typedef struct {ssx3_graphics_job_ticket ticket;uint64_t lease_generation,bytes;
 ssx3_graphics_result_role role;ssx3_graphics_job_result result;}
 ssx3_graphics_job_result_view;
typedef enum {SSX3_GRAPHICS_WAIT_RESULT=1,SSX3_GRAPHICS_WAIT_ACKABLE=2}
 ssx3_graphics_job_wait_mode;
typedef enum {SSX3_GRAPHICS_STOP_DRAIN=1,SSX3_GRAPHICS_STOP_CANCEL_PENDING=2}
 ssx3_graphics_jobs_stop_mode;
typedef struct {ssx3_graphics_job_ticket ticket;uint32_t phase,code,stage;
 int32_t sdk_error;int native_error;unsigned sdk_error_valid;} ssx3_graphics_jobs_cause;
typedef struct {uint64_t generation,submitted,completed,cancelled,retired;
 uint32_t accepting,active_producers,producer_births,queued,claimed,done,
 acked,retiring,active_views,waiters,owner_active,sync_error;
 ssx3_graphics_jobs_cause first_cause;} ssx3_graphics_jobs_state;
/* Creates on actual owning MAIN pthread. Component performs no GL/callback or
 * guest scheduler work. Preallocates slots/view records/result arena; capacity
 * 1..64, simultaneously live producers1..64, views/job1..8. Checked arena product
 * <=explicit budget<=64MiB. All pointers valid/disjoint native caller storage;
 * stable owner slots outlive positive close. Externally join borrowed users
 * before destroy; no use after destruction or producer pthread exit unclosed.
 * Actual pthread plus nonreused native TLS birth generation checks prevent
 * pthread ID reuse from adopting an old endpoint/creator.
 * On native primitive construction failure, rollback normally leaves ownerNULL.
 * If rollback itself cannot destroy a live primitive, ERROR plus nonNULL owner
 * retains a CLEANUP-ONLY queue in that same original slot. Preserve the primary
 * create outcome; retry destroy directly on MAIN until positive consumption.
 * Ordinary methods (including get_state/stop) reject cleanup-only state; do not
 * move/free the owner slot or infer an ordinary queue state on that error path.
 * No async cancellation
 * of API calls; job cancellation below is distinct from pthread cancellation. */
ssx3_graphics_jobs_outcome ssx3_host_graphics_jobs_create(
 ssx3_host_graphics_jobs **stable_owner,const ssx3_graphics_jobs_limits *);
/* Called only on genuine separate producer pthread. Endpoint belongs to that
 * thread incarnation and original owner slot. A consumed close invalidates all
 * copies; no raw producer pointer may be used afterward. No producer API may
 * execute on MAIN or another producer. */
ssx3_graphics_jobs_outcome ssx3_host_graphics_jobs_producer_open(
 ssx3_host_graphics_jobs *,ssx3_host_graphics_producer **stable_owner);
ssx3_graphics_jobs_outcome ssx3_host_graphics_jobs_submit(
 ssx3_host_graphics_producer *,const ssx3_graphics_job_request *,ssx3_graphics_job_ticket *);
/* Actual monotonic pthread condition waits. 0 poll; UINT32_MAX explicit forever;
 * otherwise <=60000ms. Timeout preserves job/output/ownership, no cancel. MAIN
 * cannot block as a producer. ACKABLE requires every result lease released. */
ssx3_graphics_jobs_outcome ssx3_host_graphics_jobs_wait(
 ssx3_host_graphics_producer *,const ssx3_graphics_job_ticket *,
 ssx3_graphics_job_wait_mode,uint32_t timeout_ms);
/* Wait for an actual free queue slot; timeout and shutdown preserve ownership. */
ssx3_graphics_jobs_outcome ssx3_host_graphics_jobs_wait_capacity(
 ssx3_host_graphics_producer *,uint32_t timeout_ms);
ssx3_graphics_jobs_outcome ssx3_host_graphics_jobs_result_acquire(
 ssx3_host_graphics_producer *,const ssx3_graphics_job_ticket *,ssx3_graphics_job_result_view *stable_empty);
/* MAIN may retain DONE/CANCELLED or ACKED awaiting RETIRE, never RETIRING.
 * MAIN retains before its next owner_next; RETIRE skips all held result views.
 * Producer cannot reacquire after ACK. This closes ACK-before-MAIN-retain races. */
ssx3_graphics_jobs_outcome ssx3_host_graphics_jobs_owner_result_acquire(
 ssx3_host_graphics_jobs *,const ssx3_graphics_job_ticket *,ssx3_graphics_job_result_view *stable_empty);
/* Actual lease caller only, including owning MAIN for its independent view.
 * Copies bounded immutable bytes; no raw arena/backend pointer getter. */
ssx3_graphics_jobs_outcome ssx3_host_graphics_jobs_result_read(
 ssx3_host_graphics_jobs *,const ssx3_graphics_job_result_view *,uint64_t offset,void *,size_t);
ssx3_graphics_jobs_outcome ssx3_host_graphics_jobs_result_release(
 ssx3_host_graphics_jobs *,ssx3_graphics_job_result_view *same_view);
ssx3_graphics_jobs_outcome ssx3_host_graphics_jobs_ack(
 ssx3_host_graphics_producer *,const ssx3_graphics_job_ticket *);
/* QUEUED only: copied explicit cancelled result, never execute/SDK success.
 * CLAIMED/DONE cannot be cancelled; BUSY means drain true work/result/ACK. */
ssx3_graphics_jobs_outcome ssx3_host_graphics_jobs_cancel(
 ssx3_host_graphics_producer *,const ssx3_graphics_job_ticket *);
ssx3_graphics_jobs_outcome ssx3_host_graphics_jobs_producer_close(
 ssx3_host_graphics_producer **same_owner);
/* Owning MAIN only, one active work token. RETIRE takes precedence over next
 * queued execution. No native executor callback runs under queue mutex. Work
 * is copied; caller does actual service work/cleanup OUTSIDE this component. */
ssx3_graphics_jobs_outcome ssx3_host_graphics_jobs_owner_next(
 ssx3_host_graphics_jobs *,ssx3_graphics_job_work *);
ssx3_graphics_jobs_outcome ssx3_host_graphics_jobs_owner_retire(
 ssx3_host_graphics_jobs *,ssx3_graphics_job_work *);
ssx3_graphics_jobs_outcome ssx3_host_graphics_jobs_owner_wait(
 ssx3_host_graphics_jobs *,uint32_t timeout_ms);
ssx3_graphics_jobs_outcome ssx3_host_graphics_jobs_complete(
 ssx3_host_graphics_jobs *,const ssx3_graphics_job_work *,
 const ssx3_graphics_job_result *,const void *actual_bytes,size_t byte_count);
/* ACK merely queues RETIRE. Positive consumed1 only after real owning service
 * releases job-specific holds/resources. consumed0+actualcause retains ACKED
 * job for retry. consumed1+error consumes once and reports CLEANUP; never retry
 * freed token. First causal execute/cleanup failure retained in queue state. */
ssx3_graphics_jobs_outcome ssx3_host_graphics_jobs_finish_retire(
 ssx3_host_graphics_jobs *,const ssx3_graphics_job_work *,const ssx3_graphics_job_cleanup *);
ssx3_graphics_jobs_outcome ssx3_host_graphics_jobs_stop(
 ssx3_host_graphics_jobs *,ssx3_graphics_jobs_stop_mode);
/* Actual creator or live producer only; native diagnostics, no resource grant. */
ssx3_graphics_jobs_outcome ssx3_host_graphics_jobs_get_state(
 ssx3_host_graphics_jobs *,ssx3_graphics_jobs_state *);
/* Actual MAIN, sealed, no producer/job/view/wait/owner-token remains. Positive
 * pthread primitive teardown and memory release once; BUSY retains owner. */
ssx3_graphics_jobs_outcome ssx3_host_graphics_jobs_destroy(
 ssx3_host_graphics_jobs **same_owner);
#endif
