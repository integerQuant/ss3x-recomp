#ifndef SSX3_HOST_GRAPHICS_SERVICE_H
#define SSX3_HOST_GRAPHICS_SERVICE_H
#include "rendering/buffers/loading_ui_protocol.h"
#include "platform/common/graphics_jobs.h"
#include "platform/common/graphics_factory.h"
#define SSX3_GRAPHICS_SERVICE_V1 1u
/* Fixed copied request schema. Zero all unused arguments. CREATE_RESOURCE uses
   arguments[0..9] as the ten source request DWORDs in factory header order.
   CLEAR uses color index, packed little-endian RGBA, stencil; native depth1.
   READBACK and PRESENT_IMAGE use color index. Other operations take no arguments. CREATE_FACTORY
   requires parent/resource0; CREATE_RESOURCE requires current parent/resource0;
   CLEAR/READBACK/DESTROY_RESOURCE require exact current parent+resource;
   DESTROY_FACTORY requires current parent/resource0. Correlation is diagnostic. */
enum ssx3_graphics_service_operation {
 SSX3_GRAPHICS_SERVICE_CREATE_FACTORY=1,SSX3_GRAPHICS_SERVICE_CREATE_RESOURCE,
 SSX3_GRAPHICS_SERVICE_CLEAR,SSX3_GRAPHICS_SERVICE_READBACK,
 SSX3_GRAPHICS_SERVICE_DESTROY_RESOURCE,SSX3_GRAPHICS_SERVICE_DESTROY_FACTORY,
 SSX3_GRAPHICS_SERVICE_CLEAR_DEPTH=8,SSX3_GRAPHICS_SERVICE_PRESENT_IMAGE=9
};
enum ssx3_graphics_service_code {
 SSX3_GRAPHICS_SERVICE_OK=0,SSX3_GRAPHICS_SERVICE_ARGUMENT,
 SSX3_GRAPHICS_SERVICE_THREAD,SSX3_GRAPHICS_SERVICE_STATE,
 SSX3_GRAPHICS_SERVICE_BUSY,SSX3_GRAPHICS_SERVICE_STALE,
 SSX3_GRAPHICS_SERVICE_RESOURCES,SSX3_GRAPHICS_SERVICE_QUEUE,
 SSX3_GRAPHICS_SERVICE_FACTORY,SSX3_GRAPHICS_SERVICE_RANGE
};
typedef struct ssx3_host_graphics_service ssx3_host_graphics_service;
struct ssx3_graphics_service_options {
 uint32_t version;
 ssx3_graphics_jobs_limits queue;
 struct ssx3_host_graphics_options factory;
};
struct ssx3_graphics_service_outcome {
 enum ssx3_graphics_service_code code;
 ssx3_graphics_jobs_outcome queue;
 struct ssx3_host_graphics_outcome factory;
};
/* Value-only pump progress. Job result code0 is actual native operation success;
   factory failures are 0x100+factory code, service failures use their enum.
   values: operation,width,height,stride,color,pubLo,pubHi,factoryLo,factoryHi,
   subresourceLo,subresourceHi,clearLo,clearHi,cleanupFactoryCode. Native errno
   fields never contain SDK/service enum values. No SDK/arena pointers. */
struct ssx3_graphics_service_progress {
 uint32_t worked,kind,operation,readback_retained,image_retained;
 ssx3_graphics_job_ticket ticket;
 ssx3_graphics_job_result result;
};
/* Cached actual parent lifecycle only: no ordinary queue state/generation is
   available on cleanup-only birth/teardown. First construction cause never
   becomes the later cleanup retry cause. This query never enters the queue. */
struct ssx3_graphics_service_lifecycle {
 uint64_t generation;
 uint32_t cleanup_only,ordinary_api_enabled;
 ssx3_graphics_jobs_outcome construction_cause,last_cleanup_cause;
};
struct ssx3_graphics_service_state {
 uint64_t generation,factory_generation,resource_generation;
 uint32_t closing,resource_holds,readback_holds,partial_factory,partial_resource;
 uint32_t resource_info_valid,resource_ready,resource_closing,resource_pending_operation;
 uint32_t resource_gpu_uncertain,resource_device_lost;
 uint32_t device_info_valid,device_command_state,device_lost,device_texture_pending;
 uint64_t resource_pending_submission,resource_pending_attempt;
 ssx3_graphics_jobs_state queue;
};
/* Copied immutable provenance, bound to exact original view slot. No byte/SDK
   pointer. MAIN acquire is from an already genuinely retained queue OWNER lease;
   READBACK pump takes it before returning, even if producer already ACKed.
   Same MAIN cannot RETIRE between publication and retain. */
struct ssx3_graphics_service_readback {
 uint64_t service_generation,factory_generation,resource_generation;
 uint64_t publication,subresource_generation,clear_generation,lease_generation;
 ssx3_graphics_job_ticket ticket;
 uint32_t width,height,row_stride,color_index;
 uint64_t bytes;
 uint32_t source_operation;enum ssx3_loading_source_opcode source_opcode;
 uint64_t frame_epoch,source_bank_history_generation;
 struct ssx3_loading_content content;
 enum ssx3_loading_present_content_policy present_content_policy;
 uint32_t pixel_defined,pixel_oracle_checked,source_transport_completed;
};
/* Lifetime-only selected resource loan. It retains a genuine factory parent
 * slot and service resource_holds; unlike readback views it does NOT freeze
 * clear/readback or expose bytes/Vulkan/service pointers. MAIN acquires/releases;
 * validate is pure, SDK-free and usable by joined actors while the original
 * lease and parent remain live. Join every validator before release/destroy.
 * Sixteen lifetime slots, never reused; metadata copies confer no authority. */
typedef struct ssx3_graphics_service_resource_loan ssx3_graphics_service_resource_loan;
typedef struct {
 uint64_t service_generation,factory_generation,resource_generation;
 uint64_t subresource_generation,lease_generation;
 uint32_t role,ready,native_format,width,height,row_stride;
 uint64_t bytes;
 uint32_t actual_color_format,actual_depth_format,depth_readback_conversion;
 uint64_t actual_allocation_bytes,actual_staging_bytes;
 struct ssx3_loading_content content;
 struct ssx3_host_graphics_plan plan;
} ssx3_graphics_service_resource_loan_info;
/* Real resource retention, at most 16 simultaneously live slots. A consumed
   release invalidates the opaque pointer; callers must not use a copied
   pointer afterwards or race validation with release. */
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_resource_acquire(
 ssx3_host_graphics_service *,uint32_t,ssx3_graphics_service_resource_loan **);
/* PURE existing pinned service/factory operational certificate. Does not
 * query native state or create a lease; exact releases stay legal on loss. */
int ssx3_host_graphics_service_native_current(const ssx3_host_graphics_service *);
enum ssx3_graphics_service_code ssx3_host_graphics_service_resource_validate_code(
 const ssx3_graphics_service_resource_loan *,ssx3_graphics_service_resource_loan_info *);
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_resource_validate(
 const ssx3_graphics_service_resource_loan *,ssx3_graphics_service_resource_loan_info *);
/* factory.release_consumed is authoritative even on error; consumed ownerNULL.
 * Rejection/BUSY keeps exact original slot and lifetime pin unchanged. */
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_resource_release(
 ssx3_host_graphics_service *,ssx3_graphics_service_resource_loan **);
/* Registered MAIN and creator pthread only except explicit
   producer wrappers. One factory and one selected real bundle at a time.
   Producer clients retain at most ONE simultaneous result lease/job so MAIN
   has an independent view slot; no scheduling-order assumption is required.
   Options copied once. Logical RGBA8/packedD24S8/sample1; physical Vulkan37/130 and actual
   F32/S8 conversion/allocation are reported separately from logical quotas.
   Queue capacity<=16, views/job>=2; budget must hold full640x480RGBA readback. Stable original owner slots,
   valid disjoint native spans, no asynchronous pthread cancellation. Main must
   retain service through all joined producer endpoints and C1 window ACKs.
   No guest/IRQ/MMIO/frame/presentation/retail permission or execution callback.
   ERROR may publish nonNULL cleanup-only owner when actual queue construction
   and rollback both fail. Preserve exact original owner slot, inspect lifecycle,
   and call destroy directly; no stop/get_state/producer/pump/readback admission.
   Scratch/parent/queue original slot remain live until positive child teardown. */
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_create(
 ssx3_host_graphics_service **original_owner,const struct ssx3_graphics_service_options *);
ssx3_graphics_jobs_outcome ssx3_host_graphics_service_producer_open(
 ssx3_host_graphics_service *,ssx3_host_graphics_producer **original_owner);
/* Actual result lease caller only. Other producer operations use unchanged X03
   endpoint APIs directly. Service root is never exposed as a queue getter. */
ssx3_graphics_jobs_outcome ssx3_host_graphics_service_result_read(
 ssx3_host_graphics_service *,const ssx3_graphics_job_result_view *,uint64_t,void *,size_t);
ssx3_graphics_jobs_outcome ssx3_host_graphics_service_result_release(
 ssx3_host_graphics_service *,ssx3_graphics_job_result_view *);
/* MAIN-only initial attachment transfer; caller retains immutable bytes until return. */
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_import_initial(
 ssx3_host_graphics_service *,uint64_t,uint64_t,uint32_t,const void *,size_t);
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_pump(
 ssx3_host_graphics_service *,struct ssx3_graphics_service_progress *);
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_owner_wait(
 ssx3_host_graphics_service *,uint32_t timeout_ms);
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_present_image(ssx3_host_graphics_service *,const ssx3_graphics_job_ticket *,struct ssx3_gpu_present_loan **);
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_present_release(ssx3_host_graphics_service *,const ssx3_graphics_job_ticket *);
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_readback_acquire(
 ssx3_host_graphics_service *,const ssx3_graphics_job_ticket *,
 struct ssx3_graphics_service_readback *empty_original_slot);
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_readback_copy(
 ssx3_host_graphics_service *,const struct ssx3_graphics_service_readback *,
 uint64_t offset,void *,size_t);
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_readback_release(
 ssx3_host_graphics_service *,struct ssx3_graphics_service_readback *same_original_slot);
/* Explicitly decline presentation; only before external readback acquire.
   Positive release permits producer ACKABLE/RETIRE. Stop does not steal views. */
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_readback_discard(
 ssx3_host_graphics_service *,const ssx3_graphics_job_ticket *);
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_get_lifecycle(
 ssx3_host_graphics_service *,struct ssx3_graphics_service_lifecycle *);
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_get_state(
 ssx3_host_graphics_service *,struct ssx3_graphics_service_state *);
/* Seals actual queue. Cancel only QUEUED; running SDK/result/views drain.
   Pump remains legal to perform actual RETIRE. Destroy BUSY until all producer
   endpoints/jobs/views are joined. It then performs real child, parent, queue
   cleanup, consuming original slots only on positive outcomes; partial owners
   and first causes remain retained for retry, never fake cleanup. A failed queue
   destroy also enters cleanup-only; subsequent destroy directly retries that
   same child original slot, bypassing ordinary queue state/stop. Every failure
   retains parent; parent frees only on actual positive child consumption. */
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_stop(
 ssx3_host_graphics_service *,ssx3_graphics_jobs_stop_mode);
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_destroy(
 ssx3_host_graphics_service **same_original_owner);
/* MAIN-only, quiescent real bundle replacement. Preflight errors preserve out.
 * Once native destruction starts effects/partial owner/cause are retained;
 * failure is terminal for acquisition but stop/destroy remain legal. */
struct ssx3_graphics_service_reset_receipt {
 uint64_t service_generation,factory_generation;
 struct ssx3_host_graphics_resource_info old_resource,new_resource;
 uint32_t effects;
};
enum ssx3_graphics_service_source_action {SSX3_GRAPHICS_SOURCE_PREPARE,SSX3_GRAPHICS_SOURCE_SELECT_NEW,SSX3_GRAPHICS_SOURCE_SELECT_OLD,SSX3_GRAPHICS_SOURCE_FINISH};
struct ssx3_graphics_service_source_receipt {struct ssx3_host_graphics_resource_info current;unsigned ready,selected,pending;};
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_source_cancel(ssx3_host_graphics_service *);
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_source_change(ssx3_host_graphics_service *,const struct ssx3_host_graphics_configuration *,enum ssx3_graphics_service_source_action,struct ssx3_graphics_service_source_receipt *);
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_reset(
 ssx3_host_graphics_service *,const struct ssx3_host_graphics_configuration *,
 struct ssx3_graphics_service_reset_receipt *);
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_viewport(
 ssx3_host_graphics_service *,uint64_t expected_resource,const struct ssx3_gpu_gl_viewport_request *,
 struct ssx3_gpu_gl_viewport_receipt *);
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_loading_register(
 ssx3_host_graphics_service *,const struct ssx3_loading_registration *);
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_loading_unregister(
 ssx3_host_graphics_service *,const struct ssx3_loading_registration *);
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_loading_discard(
 ssx3_host_graphics_service *,const struct ssx3_loading_registration *,uint64_t token);
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_texture(ssx3_host_graphics_service *,uint64_t,const struct ssx3_texture_request *);
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_draw_readback(ssx3_host_graphics_service *,uint64_t,uint64_t,uint32_t,void *,void *,size_t,unsigned *);
struct ssx3_vk_runtime_draw_request;
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_draw(ssx3_host_graphics_service *,uint64_t,uint64_t,uint32_t,uint32_t,const struct ssx3_vk_runtime_draw_request *,int,unsigned *);

#include "rendering/textures/image_call.h"
enum ssx3_vk_status ssx3_host_graphics_service_native_image(ssx3_host_graphics_service *, struct ssx3_native_image_call *);
struct ssx3_vk_context;
int ssx3_host_graphics_service_bind_shared_context(ssx3_host_graphics_service *,struct ssx3_vk_context *);
#endif
