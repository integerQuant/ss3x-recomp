#ifndef SSX3_STARTUP_GRAPHICS_DEVICE_CONTRACT_H
#define SSX3_STARTUP_GRAPHICS_DEVICE_CONTRACT_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_host_graphics_factory;
struct ssx3_host_graphics_resource;
typedef struct ssx3_startup_graphics_device_contract ssx3_startup_graphics_device_contract;
#define SSX3_DEVICE_CONTRACT_V1 1u
#define SSX3_DEVICE_CONTRACT_WORDS 93u
typedef enum {SSX3_DEVICE_OK=0,SSX3_DEVICE_ARGUMENT,SSX3_DEVICE_STATE,
 SSX3_DEVICE_SOURCE,SSX3_DEVICE_RANGE,SSX3_DEVICE_BUSY,SSX3_DEVICE_STALE,
 SSX3_DEVICE_RESOURCES,SSX3_DEVICE_PROVIDER,SSX3_DEVICE_NEEDS_COMMAND_SPACE,
 SSX3_DEVICE_NEEDS_PRESENT_PROGRESS} ssx3_device_code;
typedef struct {ssx3_device_code code;int provider_code,native_error;
 unsigned consumed,effects;} ssx3_device_outcome;
typedef enum {SSX3_DEVICE_COLOR0=0,SSX3_DEVICE_COLOR1=1,SSX3_DEVICE_DEPTH=2} ssx3_device_plane;
typedef struct {uint64_t factory_generation,resource_generation,subresource_generation;
 uint32_t raw_format,encoded_format,native_format,width,height,pitch;
 size_t storage_bytes;} ssx3_device_plane_info;
typedef struct {uint32_t version,x,y,width,height,scale_x_bits,scale_y_bits;} ssx3_device_viewport;
typedef struct {uint64_t generation;ssx3_device_plane_info planes[3];
 ssx3_device_viewport native_viewport;unsigned source_fields_known,retiring,released,active_views;} ssx3_device_contract_info;
/* info is immutable publication; get_info adds current administrative state. */
typedef struct {const ssx3_device_contract_info *info;uint64_t generation,lease_id;} ssx3_device_contract_view;
typedef enum {SSX3_DEVICE_STATE_22D430=1,SSX3_DEVICE_CLEAR_228110,
 SSX3_DEVICE_PRESENT_227DA0} ssx3_device_consumer;
#define SSX3_DEVICE_NEED_SOURCE_FIELDS 1u
#define SSX3_DEVICE_NEED_COMMAND_PRODUCER 2u
#define SSX3_DEVICE_NEED_PRESENT_PRODUCER 4u
/* Symbolic patches describe source masks; they are NOT write grants. Unknown
   preserved bits are never fabricated as zero. No address/native pointer here. */
typedef enum {SSX3_DEVICE_PATCH_FLAGS8=1,SSX3_DEVICE_PATCH_MODE1918,
 SSX3_DEVICE_PATCH_DIRTY245858} ssx3_device_patch_target;
typedef struct {ssx3_device_patch_target target;uint32_t and_mask,or_mask;} ssx3_device_patch;
typedef struct {ssx3_device_consumer consumer;uint32_t arguments[6];
 unsigned argument_words;size_t available_command_bytes;} ssx3_device_request;
typedef struct {ssx3_device_consumer consumer;uint32_t source_entry,callee_pop_bytes;
 unsigned needs,patch_count,word_count;uint32_t normalized_present_flags;
 ssx3_device_patch patches[3];uint32_t words[SSX3_DEVICE_CONTRACT_WORDS];} ssx3_device_plan;
/* Trusted native complete/disjoint stable slots. Actual F1 factory/resource
   registry and original metadata leases authenticate all three children; no
   numeric IDs/format facts or caller pointers create resource authority.
   Child leases remain in private original slots through retirement, parent
   outlives contract. V1 selects640x480 raw6/2A encoded12/2E, viewport0/0/640/480
   and scale1. Viewport is explicit native planner input, not an original device
   field producer. F1 metadata never fills MMIO/source flags/ring/fence state.
   create/retire run on actual F1 MAIN creator thread only. Three held
   metadata leases intentionally block F1 mutation: retire contract before native
   clear, and independently reauthenticate/pin resource in the executor. A copied
   plan is never execution authority. create returns cleanup-only opaque owner
   on partial acquisition failure. */
ssx3_device_outcome ssx3_startup_graphics_device_contract_create(
 ssx3_startup_graphics_device_contract **,struct ssx3_host_graphics_factory *,
 struct ssx3_host_graphics_resource *,const ssx3_device_viewport *);
ssx3_device_outcome ssx3_startup_graphics_device_contract_get_info(
 ssx3_startup_graphics_device_contract *,ssx3_device_contract_info *);
ssx3_device_outcome ssx3_startup_graphics_device_contract_retain(
 ssx3_startup_graphics_device_contract *,ssx3_device_contract_view *);
ssx3_device_code ssx3_startup_graphics_device_contract_validate_view(
 const ssx3_startup_graphics_device_contract *,const ssx3_device_contract_view *);
/* PURE over genuine original held metadata view: no provider/getter/lock/alloc,
   GPU job, guest read/write or fabricated CPU/return completion. OK means only
   native plan construction. Every plan keeps source needs explicit. State0/11;
   clear exactly{0,0,F3,0,3F800000,0}. Present0 normalizes5 and returns
   NEEDS_PRESENT_PROGRESS without any counters/fence/progress or source success.
   Output must be valid disjoint native storage. OK and NEEDS_PRESENT_PROGRESS
   publish a complete native plan; other failures leave output unchanged. */
ssx3_device_code ssx3_startup_graphics_device_contract_plan(
 const ssx3_startup_graphics_device_contract *,const ssx3_device_contract_view *,
 const ssx3_device_request *,ssx3_device_plan *);
ssx3_device_outcome ssx3_startup_graphics_device_contract_release_view(
 ssx3_startup_graphics_device_contract *,ssx3_device_contract_view *);
/* Caller serializes all pure readers before mutation/retirement. BUSY with
   views; reverse exact F1 metadata-release, preserve actual partial outcomes;
   no guest refcount/HeapFree/device completion. Original owner slot destroy
   only after successful retirement. Bounded64 process tombstones/8 client views
   per owner prevent ABA; caller must stop all pure observers before teardown. */
ssx3_device_outcome ssx3_startup_graphics_device_contract_retire(ssx3_startup_graphics_device_contract *);
ssx3_device_outcome ssx3_startup_graphics_device_contract_destroy(ssx3_startup_graphics_device_contract **);
#endif
