#ifndef SSX3_HOST_GRAPHICS_FACTORY_H
#define SSX3_HOST_GRAPHICS_FACTORY_H
#include "rendering/buffers/loading_ui_protocol.h"
#include "runtime/vulkan/surface.h"
#include <vulkan/vulkan_core.h>
#define SSX3_HOST_GRAPHICS_FACTORY_V1 1u
#define SSX3_HOST_GRAPHICS_FACTORY_NATIVE_RGBA8_D24S8_1X 1u
#define SSX3_HOST_GRAPHICS_FACTORY_VIEWS 16u
#define SSX3_HOST_GRAPHICS_COLOR0 1u
#define SSX3_HOST_GRAPHICS_COLOR1 2u
#define SSX3_HOST_GRAPHICS_DEPTH 3u
#define SSX3_HOST_GRAPHICS_PLANE_RGBA8 1u
#define SSX3_HOST_GRAPHICS_PLANE_DEPTH24_STENCIL8 2u
typedef struct ssx3_host_graphics_factory ssx3_host_graphics_factory;
typedef struct ssx3_host_graphics_resource ssx3_host_graphics_resource;
enum ssx3_host_graphics_code {
 SSX3_HOST_GRAPHICS_OK=0,SSX3_HOST_GRAPHICS_ARGUMENT,SSX3_HOST_GRAPHICS_PROFILE,
 SSX3_HOST_GRAPHICS_LIMIT,SSX3_HOST_GRAPHICS_NOMEM,SSX3_HOST_GRAPHICS_THREAD,
 SSX3_HOST_GRAPHICS_BUSY,SSX3_HOST_GRAPHICS_STALE,SSX3_HOST_GRAPHICS_STATE,
 SSX3_HOST_GRAPHICS_BACKEND,SSX3_HOST_GRAPHICS_NOT_READY,SSX3_HOST_GRAPHICS_DESTINATION
};
/* Native image configuration. Packed XDK display words are decoded only by
 * unconverted callers, outside this factory/service/worker contract. */
struct ssx3_host_graphics_configuration {
 uint32_t width,height;
 VkFormat color_format,depth_format;
 VkSampleCountFlagBits samples;
};
struct ssx3_host_graphics_plan {
 struct ssx3_host_graphics_configuration config;
 uint32_t color_count,depth_count,pitch;
 uint32_t native_policy,native_color_format,native_depth_format,native_samples;
 uint64_t surface_bytes,color_bytes,depth_bytes,total_bytes;
 uint64_t readback_bytes,readback_charge;
};
struct ssx3_host_graphics_options {
 uint32_t version,adapter,native_policy,maximum_resources;
 size_t maximum_gpu_bytes,maximum_readback_bytes;
 uint32_t surface_width,surface_height;
};
struct ssx3_host_graphics_outcome {
 enum ssx3_host_graphics_code code;
 enum ssx3_gpu_gl_status backend_status;
 struct ssx3_gpu_gl_error cause;
 uint32_t release_consumed;
};
struct ssx3_host_graphics_factory_info {
 uint64_t generation;
 uint32_t ready,closing,resources,views,parent_views;
 size_t charged_gpu_bytes,charged_readback_bytes;
 struct ssx3_host_graphics_options options;
 struct ssx3_gpu_gl_capabilities actual;
};
struct ssx3_host_graphics_resource_info {
 uint64_t factory_generation,resource_generation,color_generation[2],depth_generation;
 uint64_t publication,clear_generation;
 uint64_t content_epoch,color_content_epoch[2],depth_content_epoch,draw_generation;
 uint32_t color_initialized[2],depth_initialized,pixel_defined,pixel_oracle_checked,source_transport_completed;
 enum ssx3_loading_present_content_policy present_content_policy;

 uint32_t ready,closing,views,color_live,depth_live,framebuffers_live;
 uint32_t color_views_live,depth_view_live;
 uint32_t readback_ready,readback_color,gpu_state_uncertain;
 uint32_t actual_color_format,actual_depth_format,depth_readback_conversion;
 uint64_t actual_allocation_bytes,actual_staging_bytes;
 uint32_t pending_operation,device_lost;uint64_t pending_submission,pending_attempt;
 struct ssx3_host_graphics_plan plan;
 struct ssx3_gpu_gl_error first_error;
};
struct ssx3_host_graphics_parent_view {uint64_t factory_generation,lease_id;};
/* Metadata-only exact original-slot resource lease, no byte/SDK pointer.
   Plane copies require available current readback for this precise role. */
struct ssx3_host_graphics_view {
 uint64_t factory_generation,resource_generation,subresource_generation,publication,lease_id;
 uint32_t role,ready,readback_available,native_format,width,height,row_stride;
 size_t bytes;
 uint32_t actual_color_format,actual_depth_format,depth_readback_conversion;
 uint64_t actual_allocation_bytes,actual_staging_bytes;

 uint64_t content_epoch,color_content_epoch[2],depth_content_epoch,draw_generation;
 uint32_t color_initialized[2],depth_initialized,pixel_defined,pixel_oracle_checked,source_transport_completed;
 enum ssx3_loading_present_content_policy present_content_policy;
 struct ssx3_host_graphics_plan plan;
};
struct ssx3_host_graphics_clear {
 uint32_t color_index;
 unsigned char rgba[4];
 double depth;
 uint32_t stencil;
};
/* Pure native format/size admission. Actual device limits and allocation
 * failures belong to the Vulkan resource operation. No source-profile gate,
 * packed surface descriptor, address offset or expected-value model. */
static inline struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_plan(
 const struct ssx3_host_graphics_configuration *r,struct ssx3_host_graphics_plan *out) {
 struct ssx3_host_graphics_outcome result={0};
 if(!r || !out || !r->width || !r->height){result.code=SSX3_HOST_GRAPHICS_ARGUMENT;return result;}
 if(r->color_format!=VK_FORMAT_R8G8B8A8_UNORM ||
    r->depth_format!=VK_FORMAT_D32_SFLOAT_S8_UINT || (r->samples!=VK_SAMPLE_COUNT_1_BIT&&r->samples!=VK_SAMPLE_COUNT_2_BIT&&r->samples!=VK_SAMPLE_COUNT_4_BIT)){
  result.code=SSX3_HOST_GRAPHICS_PROFILE;return result;}
 if(r->width>UINT32_MAX/4u){result.code=SSX3_HOST_GRAPHICS_LIMIT;return result;}
 struct ssx3_host_graphics_plan p={0};p.config=*r;
 p.color_count=2;p.depth_count=1;p.pitch=r->width*4u;
 p.native_policy=SSX3_HOST_GRAPHICS_FACTORY_NATIVE_RGBA8_D24S8_1X;
 p.native_color_format=SSX3_GPU_GL_RESOURCE_RGBA8;p.native_depth_format=SSX3_GPU_GL_RESOURCE_D24S8;p.native_samples=(uint32_t)r->samples;
 p.surface_bytes=(uint64_t)p.pitch*r->height;
 if(p.surface_bytes>SIZE_MAX/4u){result.code=SSX3_HOST_GRAPHICS_LIMIT;return result;}
 uint64_t planes=(uint64_t)r->samples+(r->samples>1?1u:0u);
 p.color_bytes=p.surface_bytes*2u*planes;p.depth_bytes=p.surface_bytes*2u*planes;
 p.total_bytes=p.color_bytes+p.depth_bytes;p.readback_bytes=p.surface_bytes*2u;p.readback_charge=p.surface_bytes*4u;
 *out=p;return result;
}
/* Direct actual Linux process MAIN pthread only, same creator for ALL APIs.
   Existing gpu_gl_surface is the sole Vulkan device/queue parent; no renderer, queue,
   service or producer callback inside this factory. Process env/driver must
   already select the prepared Vulkan hardware backend. No env changes/fallback/install.
   May publish cleanup-only partial owner on genuine SDK failure; always inspect
   outcome and explicitly destroy returned owner. Metadata failure ownerNULL.
   Source/data pointers/slots are valid disjoint native storage and stable until
   joined positive release; no use after destroy or hostile-pointer policing.
   No Vulkan/FD/raw-byte getters or guest/service/MMIO/status permission. */
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_create(
 ssx3_host_graphics_factory **original_owner,struct ssx3_vk_context *,const struct ssx3_host_graphics_options *);
/* PURE pinned original-owner check and acquire-load only; no retaining
 * authority, SDK, mutex, registry walk, TLS, logging or diagnostic reset.
 * Actual loss permanently revokes this certificate. CPU views and exact
 * cleanup retain their separate ownership authority. */
int ssx3_host_graphics_factory_native_current(const ssx3_host_graphics_factory *);
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_get_info(
 ssx3_host_graphics_factory *,struct ssx3_host_graphics_factory_info *);
/* Parent service/job retention is real original-slot lifetime, not copied job
   IDs. C3 keeps this through queued/claimed/jobs/results and releases only after
   actual queue drain/join; factory has no queue dependency. */
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_retain_parent(
 ssx3_host_graphics_factory *,struct ssx3_host_graphics_parent_view *empty_original_slot);
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_release_parent(
 ssx3_host_graphics_factory *,struct ssx3_host_graphics_parent_view *same_original_slot);
/* Actual2color+1depth child bundle. Budget checked BEFORE SDK work and charged
   through partial SDK owner cleanup. Parent destruction BUSY while any child.
   Resource failure can return a real partial child requiring same-slot destroy;
   no prior result is replaced. Nominal12B/pixel quota is logical, distinct
   from actual Vulkan memory requirements and the lower256MiB device ledger.
   Logical D24S8 uses physical D32_SFLOAT_S8_UINT and actual F32/S8 readback
   conversion; no resource draw or native D24 storage claim. */
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_resource_create(
 ssx3_host_graphics_factory *,ssx3_host_graphics_resource **original_owner,
 const struct ssx3_host_graphics_configuration *);
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_resource_info(
 ssx3_host_graphics_factory *,ssx3_host_graphics_resource *,struct ssx3_host_graphics_resource_info *);
/* Explicit native clear of chosen color and shared depth/stencil, not original
   clear/command replay. Real SDK stage/cause retained; failure may have actual
   GPU effects. Current copied readback remains immutable; unclear GPU state
   cannot be read as success. Original current views BUSY before GPU effects. */
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_clear(
 ssx3_host_graphics_factory *,ssx3_host_graphics_resource *,const struct ssx3_host_graphics_clear *);
/* Actual GPU copy/readback/fence completion to private copied buffers, separate from CLEAR.
   Late failure preserves old copied publication, no fake device completion. */
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_clear_depth(
 ssx3_host_graphics_factory *,ssx3_host_graphics_resource *,uint32_t color_index);
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_import_initial(
 ssx3_host_graphics_factory *,ssx3_host_graphics_resource *,uint32_t,const void *,size_t);
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_present_acquire(ssx3_host_graphics_factory *,ssx3_host_graphics_resource *,uint32_t,struct ssx3_gpu_present_loan *);
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_present_release(ssx3_host_graphics_factory *,struct ssx3_gpu_present_loan *);
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_readback(
 ssx3_host_graphics_factory *,ssx3_host_graphics_resource *,uint32_t color_index);
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_retain(
 ssx3_host_graphics_factory *,ssx3_host_graphics_resource *,uint32_t role,
 struct ssx3_host_graphics_view *empty_original_slot);
/* Copy actual current immutable RGBA8 or packed uint32 DEPTH24_STENCIL8 native
   readback bytes. Metadata role/fullpub/slot checked, no read outside exact
   source bytes. After valid creator/owner entry, a valid copied slot is set
   to0 before copy preflight; THREAD/STALE entry rejection preserves outputs.
   Destination remains unchanged on error; caller native spans are disjoint
   and valid. No NUL/synthetic color/depth or guest output stores. */
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_copy(
 ssx3_host_graphics_factory *,const struct ssx3_host_graphics_view *original_slot,
 uint32_t plane,size_t offset,void *destination,size_t bytes,size_t *copied);
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_release(
 ssx3_host_graphics_factory *,struct ssx3_host_graphics_view *same_original_slot);
/* Creator/quiescent only, exact original owner. Active views BUSY unchanged;
   genuine partial SDK cleanup/cause retained for retry, never positive-free
   fiction. Children then backend parent destroy, plus parent views all gone. */
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_resource_destroy(
 ssx3_host_graphics_factory *,ssx3_host_graphics_resource **same_original_owner);
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_destroy(ssx3_host_graphics_factory **same_original_owner);
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_viewport(
 ssx3_host_graphics_factory *,ssx3_host_graphics_resource *,const struct ssx3_gpu_gl_viewport_request *,
 struct ssx3_gpu_gl_viewport_receipt *);
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_loading_bind(
 ssx3_host_graphics_factory *,ssx3_host_graphics_resource *,
 const struct ssx3_loading_registration *);
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_loading_unbind(
 ssx3_host_graphics_factory *,ssx3_host_graphics_resource *,
 const struct ssx3_loading_registration *);
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_loading_opcode(
 ssx3_host_graphics_factory *,ssx3_host_graphics_resource *,
 const struct ssx3_loading_registration *,uint64_t token,
 const SourceOpcodeFrameRequest *,const struct ssx3_loading_material_view materials[2],
 struct ssx3_loading_native_receipt *);
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_loading_resume(
 ssx3_host_graphics_factory *,ssx3_host_graphics_resource *,
 const struct ssx3_loading_registration *,uint64_t token,
 struct ssx3_loading_native_receipt *);
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_loading_discard(
 ssx3_host_graphics_factory *,ssx3_host_graphics_resource *,
 const struct ssx3_loading_registration *,uint64_t token);
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_loading_transport_retain(
 ssx3_host_graphics_factory *,ssx3_host_graphics_resource *,
 const struct ssx3_loading_registration *,uint64_t token,
 struct ssx3_host_graphics_view *zero_original_view);
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_loading_transport_copy(
 ssx3_host_graphics_factory *,const struct ssx3_host_graphics_view *,
 const struct ssx3_loading_registration *,uint64_t token,uint64_t offset,
 void *output,size_t bytes,size_t *copied);
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_texture(ssx3_host_graphics_factory *,const struct ssx3_texture_request *);
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_device_state(ssx3_host_graphics_factory *,struct ssx3_gpu_device_state *);
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_draw_readback(ssx3_host_graphics_factory *,ssx3_host_graphics_resource *,uint32_t,void *,void *,size_t);
struct ssx3_vk_runtime_draw_request;
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_draw(ssx3_host_graphics_factory *,ssx3_host_graphics_resource *,uint32_t,uint32_t,const struct ssx3_vk_runtime_draw_request *,int);

#include "rendering/textures/image_call.h"
enum ssx3_vk_status ssx3_host_graphics_factory_native_image(ssx3_host_graphics_factory *, ssx3_host_graphics_resource *, struct ssx3_native_image_call *);
#endif
