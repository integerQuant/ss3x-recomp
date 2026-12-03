#ifndef SSX3_RUNTIME_SDK_DEVICE_WORKER_H
#define SSX3_RUNTIME_SDK_DEVICE_WORKER_H
#include "startup_native_graphics.h"
struct ssx3_sdk_draw_packet;
typedef struct ssx3_sdk_device_worker ssx3_sdk_device_worker;
typedef enum {SSX3_SDK_DEVICE_OK,SSX3_SDK_DEVICE_ARGUMENT,SSX3_SDK_DEVICE_BUSY,
 SSX3_SDK_DEVICE_NATIVE,SSX3_SDK_DEVICE_POSIX,SSX3_SDK_DEVICE_STALE_TEXTURE,SSX3_SDK_DEVICE_BATCH_FLUSH_REQUIRED} ssx3_sdk_device_code;
typedef struct {ssx3_sdk_device_code code;int native_error;
 ssx3_native_graphics_outcome native;ssx3_native_graphics_receipt receipt;
 ssx3_frame_clock_outcome clock;
 unsigned pending,consumed;} ssx3_sdk_device_outcome;
/* Private optional mutation enforcement. The guard runs on the calling
 * actor without the worker mutex or RAM gate; false declines before submit.
 * Hook installation/removal requires the actual worker to be quiescent. */
typedef enum { SSX3_SDK_MUTATE_DRAW,SSX3_SDK_MUTATE_CLEAR,
 SSX3_SDK_MUTATE_IMPORT,SSX3_SDK_MUTATE_RETIRE,
 SSX3_SDK_MUTATE_CREATE,SSX3_SDK_MUTATE_READBACK,SSX3_SDK_MUTATE_READBACK_TRY,SSX3_SDK_MUTATE_READBACK_STAGE,SSX3_SDK_MUTATE_BATCH_STAGE,SSX3_SDK_MUTATE_CONTINUE } ssx3_sdk_device_mutation;
typedef int (*ssx3_sdk_device_mutation_guard)(void *,ssx3_sdk_device_mutation,
 uint64_t,uint64_t,uint32_t,const void *);
ssx3_sdk_device_outcome ssx3_sdk_device_set_mutation_guard(
 ssx3_sdk_device_worker *,ssx3_sdk_device_mutation_guard,void *);

/* MAIN owns and pumps the same real core/window. No caller may hold the RAM or
 * device lock during these blocking calls. Quiesce all users before close;
 * consumed close invalidates the owner slot and every copied opaque pointer. */
ssx3_sdk_device_outcome ssx3_sdk_device_worker_create(ssx3_sdk_device_worker **,ssx3_startup_native_graphics *);
/* MAIN supplies an actual child of this same live window clock. The owner
 * slot stays valid through worker close, which destroys it on its bound actor. */
ssx3_sdk_device_outcome ssx3_sdk_device_worker_attach_clock(ssx3_sdk_device_worker *,ssx3_host_clock_alarm **);
ssx3_sdk_device_outcome ssx3_sdk_device_wait_next(ssx3_sdk_device_worker *);
ssx3_sdk_device_outcome ssx3_sdk_device_display_state(ssx3_sdk_device_worker *,struct ssx3_native_gpu_window_state *);
ssx3_sdk_device_outcome ssx3_sdk_device_blank(ssx3_sdk_device_worker *,unsigned blank);
ssx3_sdk_device_outcome ssx3_sdk_device_resource_retire(ssx3_sdk_device_worker *);
ssx3_sdk_device_outcome ssx3_sdk_device_resource_create(ssx3_sdk_device_worker *,const struct ssx3_host_graphics_configuration *);
ssx3_sdk_device_outcome ssx3_sdk_device_reset(ssx3_sdk_device_worker *,const struct ssx3_host_graphics_configuration *);
ssx3_sdk_device_outcome ssx3_sdk_device_create(ssx3_sdk_device_worker *,const struct ssx3_host_graphics_configuration *);
ssx3_sdk_device_outcome ssx3_sdk_device_clear(ssx3_sdk_device_worker *,const ssx3_native_graphics_clear *);
ssx3_sdk_device_outcome ssx3_sdk_device_color_import(
 ssx3_sdk_device_worker *,uint64_t,uint64_t,uint32_t,const unsigned char *,size_t);
ssx3_sdk_device_outcome ssx3_sdk_device_present(ssx3_sdk_device_worker *,uint32_t flags);
ssx3_sdk_device_outcome ssx3_sdk_device_destroy(ssx3_sdk_device_worker *);
ssx3_sdk_device_outcome ssx3_sdk_device_resume(ssx3_sdk_device_worker *);
/* A synchronized snapshot of this actual producer, including partial create
 * and destroy states. It does not consume or resume a pending operation. */
ssx3_sdk_device_outcome ssx3_sdk_device_resources(ssx3_sdk_device_worker *,
 uint64_t *factory,uint64_t *resource,uint32_t *color,uint32_t *digital_ready);
/* Waits for a currently executing command without holding any caller
 * mutex. A retained pending operation is reported BUSY/pending, never
 * resumed or acknowledged by this observer. */
ssx3_sdk_device_outcome ssx3_sdk_device_wait_idle(ssx3_sdk_device_worker *);
ssx3_sdk_device_outcome ssx3_sdk_device_wait_batch_available(ssx3_sdk_device_worker *);
ssx3_sdk_device_outcome ssx3_sdk_device_worker_close(ssx3_sdk_device_worker **);
ssx3_sdk_device_outcome ssx3_sdk_device_gamma(ssx3_sdk_device_worker *,const unsigned char[768],unsigned,unsigned *);
ssx3_sdk_device_outcome ssx3_sdk_device_texture(ssx3_sdk_device_worker *,uint64_t,const struct ssx3_texture_request *);
/* Zero serial disables reuse after counter exhaustion. */
int ssx3_sdk_device_texture_serial(ssx3_sdk_device_worker *,uint64_t *);
ssx3_sdk_device_outcome ssx3_sdk_device_texture_with_serial(ssx3_sdk_device_worker *,uint64_t,const struct ssx3_texture_request *,uint64_t *);
struct ssx3_vk_runtime_draw_request;
ssx3_sdk_device_outcome ssx3_sdk_device_draw(ssx3_sdk_device_worker *,uint64_t,uint64_t,uint32_t,uint32_t,const struct ssx3_vk_runtime_draw_request *);
ssx3_sdk_device_outcome ssx3_sdk_device_draw_checked(ssx3_sdk_device_worker *,uint64_t,uint64_t,uint32_t,uint32_t,const struct ssx3_vk_runtime_draw_request *,uint64_t);
/* Stable caller-owned slot; stage under the actual RAM gate and finish only
 * after releasing it. Output buffers remain owned until finish/cleanup. */
typedef struct {ssx3_sdk_device_worker *worker;void *original_slot,*rgba,*depth;const void *reservation;size_t bytes;unsigned active,guard_held,has_outcome;ssx3_sdk_device_outcome outcome;} ssx3_sdk_readback_stage;
int ssx3_sdk_device_batch_stage_try(ssx3_sdk_device_worker *,uint64_t,uint64_t,uint32_t,uint32_t,const void *,const struct ssx3_sdk_draw_packet *,unsigned,ssx3_sdk_readback_stage *);
ssx3_sdk_device_outcome ssx3_sdk_device_batch_stage_finish(ssx3_sdk_readback_stage *,const struct ssx3_sdk_draw_packet *,unsigned);
int ssx3_sdk_device_readback_stage_try(ssx3_sdk_device_worker *,uint64_t,uint64_t,uint32_t,void *,void *,size_t,const void *,ssx3_sdk_readback_stage *);
ssx3_sdk_device_outcome ssx3_sdk_device_readback_stage_finish(ssx3_sdk_readback_stage *);
ssx3_sdk_device_outcome ssx3_sdk_device_draw_readback_try(ssx3_sdk_device_worker *,uint64_t,uint64_t,uint32_t,void *,void *,size_t);
ssx3_sdk_device_outcome ssx3_sdk_device_draw_readback(ssx3_sdk_device_worker *,uint64_t,uint64_t,uint32_t,void *,void *,size_t);
/* Atomic texture/worker reservation for the exact owner batch. */
int ssx3_sdk_device_packet_reserve(ssx3_sdk_device_worker *,const void *,uint64_t);
int ssx3_sdk_device_packet_release(ssx3_sdk_device_worker *,const void *);
ssx3_sdk_device_outcome ssx3_sdk_device_draw_flush(ssx3_sdk_device_worker *,uint64_t,uint64_t,uint32_t,uint32_t);
ssx3_sdk_device_outcome ssx3_sdk_device_draw_discard(ssx3_sdk_device_worker *);
#endif
