#ifndef SSX3_GPU_GL_SURFACE_H
#define SSX3_GPU_GL_SURFACE_H
#include "loading_ui_protocol.h"
#include "gpu_draw_pipeline.h"
#ifdef __cplusplus
extern "C" {
#endif
#define SSX3_GPU_VULKAN_NATIVE_V1 2u
#define SSX3_GPU_GL_SURFACE_VIEWS 16u
enum ssx3_gpu_gl_adapter {SSX3_GPU_GL_AUTO=0,SSX3_GPU_GL_AMD=1,SSX3_GPU_GL_RTX4080=2};
typedef struct ssx3_gpu_gl_surface ssx3_gpu_gl_surface;
enum ssx3_gpu_gl_status {
    SSX3_GPU_GL_OK,SSX3_GPU_GL_ARGUMENT,SSX3_GPU_GL_PROFILE,SSX3_GPU_GL_LIMIT,
    SSX3_GPU_GL_NOMEM,SSX3_GPU_GL_LIBRARY,SSX3_GPU_GL_VULKAN,SSX3_GPU_GL_CONTEXT,
    SSX3_GPU_GL_SOFTWARE,SSX3_GPU_GL_ADAPTER,SSX3_GPU_GL_VERSION,
    SSX3_GPU_GL_API,SSX3_GPU_GL_FRAMEBUFFER,SSX3_GPU_GL_PIXELS,
    SSX3_GPU_GL_SOURCE,SSX3_GPU_GL_BUSY,SSX3_GPU_GL_STALE,
    SSX3_GPU_GL_DESTINATION,SSX3_GPU_GL_THREAD,SSX3_GPU_GL_CLOSING,SSX3_GPU_GL_NOT_READY,
    SSX3_GPU_GL_SHADER,SSX3_GPU_GL_LINK,SSX3_GPU_GL_VERTEX,SSX3_GPU_GL_TEXTURE,SSX3_GPU_GL_NUMERIC,
    SSX3_GPU_GL_TIMEOUT,SSX3_GPU_GL_DEVICE_LOST,SSX3_GPU_GL_UNSUPPORTED,SSX3_GPU_GL_BATCH_FLUSH_REQUIRED
};
enum ssx3_gpu_gl_stage {SSX3_GPU_GL_NONE,SSX3_GPU_GL_LOAD,SSX3_GPU_GL_INSTANCE,
    SSX3_GPU_GL_DEVICE,SSX3_GPU_GL_CREATE,SSX3_GPU_GL_COMMAND,SSX3_GPU_GL_IDENTIFY,
    SSX3_GPU_GL_ACQUIRE,SSX3_GPU_GL_UPLOAD,SSX3_GPU_GL_ATTACH,SSX3_GPU_GL_READBACK,
    SSX3_GPU_GL_RELEASE,SSX3_GPU_GL_SUBMIT,SSX3_GPU_GL_DELETE,
    SSX3_GPU_GL_MODULE,SSX3_GPU_GL_PIPELINE,SSX3_GPU_GL_GEOMETRY,SSX3_GPU_GL_DRAW,
    SSX3_GPU_GL_CLEAR,SSX3_GPU_GL_WAIT};
struct ssx3_gpu_gl_options {unsigned profile,flags,adapter;uint32_t width,height;size_t maximum_readback_bytes;};
struct ssx3_gpu_gl_request {uint64_t pipeline_owner_generation,publication_id;};
/* gl_ names are compatibility spelling. Vulkan is the sole native backend. */
struct ssx3_gpu_gl_capabilities {
    unsigned adapter;
    uint32_t api_version,driver_version,vendor_id,device_id,device_type,driver_id,queue_family;
    uint32_t sub_pixel_precision_bits,sub_texel_precision_bits;
    char device_name[256],driver_name[256],driver_info[256];
};
struct ssx3_gpu_gl_error {
    enum ssx3_gpu_gl_status status;
    enum ssx3_gpu_gl_stage stage;
    int32_t vk_result;
    unsigned has_vk_result;
    /* Actual wait in this SDK-effect/cleanup request, distinct from preserved
     * first vk_result. No new wait means valid0, even on an ordinary refusal. */
    int32_t retirement_result;
    unsigned has_retirement_result;
    char operation[64];
    enum ssx3_gpu_draw_pipeline_status pipeline;
    struct ssx3_gpu_gl_capabilities actual;
    char detail[192];
    enum ssx3_gpu_vertex_batch_status batch;
    enum ssx3_gpu_texture_image_status texture;
    uint32_t element;
    uint32_t sequence_draw;
};

/* Copied actual Vulkan image readback. Row0 is image y0. Exact original
 * output-slot registry owns immutable bytes/ordered records; copying a public
 * descriptor grants no lease. Two slots preserve old publication on failure. */
struct ssx3_gpu_gl_view {
    const unsigned char *rgba;
    const struct ssx3_gpu_draw_compose_sample_record *records;
    uint32_t width,height,draw_count;
    size_t bytes,row_stride;
    uint64_t owner_generation,publication_id,lease_id;
    struct ssx3_gpu_gl_request source;
    struct ssx3_gpu_sample_surface_identity source_surface;
};

/* Sole profile2. Parent is creator-thread/exclusive, axes1..2048 and <=16MiB
 * copied color. Native partial creation publishes the original owner for retry
 * cleanup. GPU allocation ledger has separate256MiB/core bound. No guest or
 * presentation completion is inferred by this host adapter. */
struct ssx3_vk_context;
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_create(ssx3_gpu_gl_surface **,struct ssx3_vk_context *,
    const struct ssx3_gpu_gl_options *,struct ssx3_gpu_gl_error *);

#ifdef SSX3_EXTERNAL_DRAW_PIPELINE
/* Exact retained source -> actual Vulkan upload/image/copy/readback/fence ->
 * byte equality -> checked source release -> one publication. Failure keeps
 * old current and partial candidate. discard_pending retires candidate only;
 * source owners remain live until their exact release positively succeeds. */
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_submit(ssx3_gpu_gl_surface *,ssx3_gpu_draw_pipeline *,const struct ssx3_gpu_gl_request *);
#endif

enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_discard_pending(ssx3_gpu_gl_surface *);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_capabilities(ssx3_gpu_gl_surface *,struct ssx3_gpu_gl_capabilities *);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_last_error(ssx3_gpu_gl_surface *,struct ssx3_gpu_gl_error *);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_retain(ssx3_gpu_gl_surface *,struct ssx3_gpu_gl_view *);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_release(ssx3_gpu_gl_surface *,struct ssx3_gpu_gl_view *);

#define SSX3_GPU_GL_DRAW_AUTHORED_V1 1u
#define SSX3_GPU_GL_DRAW_SOURCE_ALPHA 1u
#define SSX3_GPU_GL_DRAW_NO_DEPTH_WRITE 2u

#define SSX3_GPU_GL_DRAW_UV_XY 4u
#define SSX3_GPU_GL_TEXTURE_SELECTED_NEAREST 0u
#define SSX3_GPU_GL_TEXTURE_SUPPLIED_LOD_NEAREST 1u
struct ssx3_gpu_gl_draw_options {
    unsigned profile,pixel_profile,clip_policy,flags,sample_count,stencil_enabled;
    unsigned position_slot,color_slot,uv_slot,texture_level;
    uint32_t viewport_x,viewport_y,viewport_width,viewport_height;
    size_t maximum_vertex_bytes,maximum_texture_bytes;
    uint64_t texture_resource_identity;
    unsigned char clear_rgba[4];
    double clear_depth;

    unsigned texture_mode;
    float texture_lod;
};
struct ssx3_gpu_gl_draw_record {
    struct ssx3_gpu_vertex_batch_request request;
    struct ssx3_gpu_gl_draw_options options;
    struct ssx3_gpu_vertex_batch_identity source;
    uint64_t batch_generation,output_id,image_generation,texture_resource_identity;
    uint32_t vertex_count,texture_width,texture_height;
    unsigned vertex_module_created,fragment_module_created,pipeline_created;
    unsigned recorded,submitted,completed;
};

struct ssx3_gpu_gl_draw_view {
    const unsigned char *rgba;
    const float *depth;
    const struct ssx3_gpu_gl_draw_record *record;
    uint32_t width,height;
    size_t rgba_bytes,depth_bytes,row_stride;
    uint64_t owner_generation,publication_id,lease_id;
};

#ifdef SSX3_EXTERNAL_DRAW_PIPELINE
/* Authored host raster only. CPU interpreter supplies genuine defined p/c/t
 * packed48B; Vulkan SPIR-V maps (x,-y,(z+w)/2,w), nearest clamp sampled texture
 * times clamped color; strict LESS, optional source-alpha/no-depth-write. Fresh
 * RGBA8+D32 clear, actual readback/fence, then image/batch exact releases before
 * publication. UV_XY reads only known XY and uses native zeros for unused ZW.
 * Selected mip or all actual supplied mip prefix+explicit LOD; no generation.
 * No Xbox pixel fidelity, title shader, guest fence, or display claim. */
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_submit_vertices(ssx3_gpu_gl_surface *,
    ssx3_gpu_vertex_batch *,ssx3_gpu_texture_image *,const struct ssx3_gpu_vertex_batch_request *,
    const struct ssx3_gpu_gl_draw_options *);
#endif
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_retain_vertices(ssx3_gpu_gl_surface *,struct ssx3_gpu_gl_draw_view *);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_release_vertices(ssx3_gpu_gl_surface *,struct ssx3_gpu_gl_draw_view *);
#define SSX3_GPU_GL_SEQUENCE_V1 1u
#define SSX3_GPU_GL_SEQUENCE_DRAWS 8u
struct ssx3_gpu_gl_sequence_budget {unsigned profile,flags;size_t maximum_vertex_bytes,maximum_texture_bytes;};
struct ssx3_gpu_gl_sequence_draw {
    ssx3_gpu_vertex_batch *batch;
    ssx3_gpu_texture_image *image;
    struct ssx3_gpu_vertex_batch_request request;
    struct ssx3_gpu_gl_draw_options options;
};

struct ssx3_gpu_gl_sequence_view {
    const unsigned char *rgba;
    const float *depth;
    const struct ssx3_gpu_gl_draw_record *records;
    uint32_t width,height,draw_count;
    size_t rgba_bytes,depth_bytes,row_stride;
    uint64_t owner_generation,publication_id,lease_id;
};

#ifdef SSX3_EXTERNAL_DRAW_PIPELINE
/* Validate/acquire/pack all1..8 inputs before GPU work, aggregate8MiB vertices
 * and64MiB textures. One shared target clear then ordered draws/readback; all
 * exact inputs reverse released before one publication. Partial GPU prefix is
 * retained for bounded settlement and cleanup; no simulated rollback. */
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_submit_sequence(ssx3_gpu_gl_surface *,
    uint32_t,const struct ssx3_gpu_gl_sequence_draw *,const struct ssx3_gpu_gl_sequence_budget *);
#endif
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_retain_sequence(ssx3_gpu_gl_surface *,struct ssx3_gpu_gl_sequence_view *);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_release_sequence(ssx3_gpu_gl_surface *,struct ssx3_gpu_gl_sequence_view *);

enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_destroy(ssx3_gpu_gl_surface **);

/* Logical format policy1 remains fixed. Actual standalone storage is Vulkan
 * RGBA8_UNORM(37) and D32_SFLOAT_S8_UINT(130). Conversion2 quantizes a requested
 * clear to logical UNORM24, stores its RNE float on GPU, and packs ACTUAL read
 * F32+S8 bytes to LE32 depth-high24/stencil-low8. No native D24 support claim.
 * GPU byte quota is nominal logical12B/pixel, not physical storage. Actual
 * allocation/staging bytes and image-view counts are independently reported. */
#define SSX3_GPU_DEPTH_READBACK_F32_TO_D24 2u
#define SSX3_GPU_RESOURCE_PENDING_NONE 0u
#define SSX3_GPU_RESOURCE_PENDING_CLEAR 1u
#define SSX3_GPU_RESOURCE_PENDING_READBACK 2u
#define SSX3_GPU_RESOURCE_PENDING_VIEWPORT 3u
#define SSX3_GPU_RESOURCE_PENDING_LOADING 4u
#define SSX3_GPU_RESOURCE_PENDING_IMPORT 5u
#define SSX3_GPU_RESOURCE_PENDING_DRAW 6u
#define SSX3_GPU_GL_RESOURCE_V1 1u
#define SSX3_GPU_GL_RESOURCE_RGBA8 1u
#define SSX3_GPU_GL_RESOURCE_D24S8 2u
#define SSX3_GPU_GL_RESOURCE_COLOR 1u
#define SSX3_GPU_GL_RESOURCE_DEPTH_STENCIL 2u
typedef struct ssx3_gpu_gl_resource ssx3_gpu_gl_resource;
struct ssx3_vk_image;
struct ssx3_native_render_frame_version;
/* MAIN-owned loan; producer may reuse the source only after release. */
struct ssx3_gpu_present_loan {
 ssx3_gpu_gl_surface *surface;ssx3_gpu_gl_resource *resource;
 struct ssx3_vk_context *device;struct ssx3_vk_image *image;
 uint32_t width,height,color,defined,ready;
 struct ssx3_native_render_frame_version **captured_slot;
};
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_present_acquire(ssx3_gpu_gl_surface *,ssx3_gpu_gl_resource *,uint32_t,struct ssx3_gpu_present_loan *);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_present_release(struct ssx3_gpu_present_loan *);

struct ssx3_gpu_gl_resource_options {
 unsigned profile,color_format,depth_format,samples;
 uint32_t width,height;
 size_t maximum_gpu_bytes,maximum_readback_bytes;
};
struct ssx3_gpu_gl_resource_info {
 uint64_t owner_generation,resource_generation,color_generation[2],depth_generation;
 uint64_t publication_id,clear_generation;
 uint32_t width,height,color_format,depth_format,samples;
 unsigned ready,closing,views,color_live,depth_live,framebuffers_live;
 unsigned color_views_live,depth_view_live;
 uint32_t actual_color_format,actual_depth_format,depth_readback_conversion;
 uint32_t pending_operation;uint64_t pending_submission,pending_attempt;
 /* CPU observation for irreversible upper operational revocation; ready only
  * describes child allocation/ownership, never usable GPU state after loss. */
 unsigned device_lost;
 size_t actual_allocation_bytes,actual_staging_bytes;
 unsigned readback_ready,readback_color,gpu_state_uncertain;
 size_t gpu_bytes,readback_bytes;
 struct ssx3_gpu_gl_error first_error;
 uint64_t content_epoch,color_content_epoch[2],depth_content_epoch,draw_generation;
 uint64_t readback_content_epoch,readback_color_epoch,readback_depth_epoch;
 unsigned color_initialized[2],depth_initialized,pixel_defined,pixel_oracle_checked,source_transport_completed;
 enum ssx3_loading_present_content_policy present_content_policy;
};
struct ssx3_gpu_gl_resource_clear {uint32_t color_index;unsigned char rgba[4];double depth;uint32_t stencil;};

struct ssx3_gpu_gl_resource_view {
 uint64_t owner_generation,resource_generation,publication_id,lease_id;
 uint32_t width,height;
 unsigned readback_ready,color_index;
 size_t rgba_bytes,depth_stencil_bytes,row_stride;
 uint64_t content_epoch,color_content_epoch,depth_content_epoch;
 unsigned pixel_defined,pixel_oracle_checked,source_transport_completed,transport_only;
 enum ssx3_loading_present_content_policy present_content_policy;
};

enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_create(ssx3_gpu_gl_surface *,
 ssx3_gpu_gl_resource **original_owner,const struct ssx3_gpu_gl_resource_options *);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_info(ssx3_gpu_gl_surface *,
 ssx3_gpu_gl_resource *,struct ssx3_gpu_gl_resource_info *);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_clear(ssx3_gpu_gl_surface *,
 ssx3_gpu_gl_resource *,const struct ssx3_gpu_gl_resource_clear *);

/* Real full-surface depth/stencil clear, depth 1 and stencil 0. */
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_clear_depth(ssx3_gpu_gl_surface *,ssx3_gpu_gl_resource *,uint32_t color_index);

/* Imports only a fresh untouched color from actual retained source bytes. */
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_import_initial(
 ssx3_gpu_gl_surface *,ssx3_gpu_gl_resource *,uint32_t,const void *,size_t);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_readback(ssx3_gpu_gl_surface *,ssx3_gpu_gl_resource *,uint32_t color_index);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_retain(ssx3_gpu_gl_surface *,ssx3_gpu_gl_resource *,struct ssx3_gpu_gl_resource_view *empty_original_slot);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_copy(ssx3_gpu_gl_surface *,ssx3_gpu_gl_resource *,
 const struct ssx3_gpu_gl_resource_view *original_slot,unsigned plane,size_t offset,void *output,size_t bytes,size_t *copied);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_release(ssx3_gpu_gl_surface *,ssx3_gpu_gl_resource *,struct ssx3_gpu_gl_resource_view *same_original_slot);

/* Views must be zero. Settles this child's exact submitted command with a
 * finite wait, then discards its private uncommitted candidate. Never repeats
 * the effect, publishes bytes, claims rollback, or retains caller output slots.
 * TIMEOUT keeps ownership; subsequent fresh whole clear restores certainty. */
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_discard_pending(ssx3_gpu_gl_surface *,ssx3_gpu_gl_resource *);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_destroy(ssx3_gpu_gl_surface *,ssx3_gpu_gl_resource **same_original_owner);

/* Exact640x480 source state. Commands are recorded/submitted/fence-completed,
 * without draw or attachment reads. Resource association is checked ownership,
 * not a native binding/query. State is command-local; later draws reissue it. */
struct ssx3_gpu_gl_viewport_request {uint32_t x,y,width,height,min_depth_bits,max_depth_bits;};
struct ssx3_gpu_gl_viewport_receipt {
 uint64_t owner_generation,resource_generation,color_generation,depth_generation;
 uint32_t effects,complete,resource_associated,command_recorded,queue_submitted,fence_completed;
 int32_t vk_result;unsigned has_vk_result;
 int viewport[4];double depth_range[2];
};
#define SSX3_GPU_VIEWPORT_SET 2u
#define SSX3_GPU_VIEWPORT_DEPTH_SET 4u
#define SSX3_GPU_VIEWPORT_ATTEMPTED 16u
#define SSX3_GPU_VIEWPORT_RECORDED 32u
#define SSX3_GPU_VIEWPORT_SUBMITTED 64u
#define SSX3_GPU_VIEWPORT_COMPLETED 128u
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_viewport(
 ssx3_gpu_gl_surface *,ssx3_gpu_gl_resource *,const struct ssx3_gpu_gl_viewport_request *,
 struct ssx3_gpu_gl_viewport_receipt *);

/* Frozen MW1 original-registration loading dispatcher. No SOURCE TLS on MAIN. */
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_loading_bind(
 ssx3_gpu_gl_surface *,ssx3_gpu_gl_resource *,const struct ssx3_loading_registration *);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_loading_unbind(
 ssx3_gpu_gl_surface *,ssx3_gpu_gl_resource *,const struct ssx3_loading_registration *);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_loading_opcode(
 ssx3_gpu_gl_surface *,ssx3_gpu_gl_resource *,const struct ssx3_loading_registration *,
 uint64_t token,const SourceOpcodeFrameRequest *,
 const struct ssx3_loading_material_view materials[2],struct ssx3_loading_native_receipt *);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_loading_resume(
 ssx3_gpu_gl_surface *,ssx3_gpu_gl_resource *,const struct ssx3_loading_registration *,
 uint64_t token,struct ssx3_loading_native_receipt *);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_loading_discard(
 ssx3_gpu_gl_surface *,ssx3_gpu_gl_resource *,const struct ssx3_loading_registration *,
 uint64_t token);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_loading_transport_retain(
 ssx3_gpu_gl_surface *,ssx3_gpu_gl_resource *,const struct ssx3_loading_registration *,
 uint64_t token,struct ssx3_gpu_gl_resource_view *zero_original_view);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_loading_transport_copy(
 ssx3_gpu_gl_surface *,ssx3_gpu_gl_resource *,const struct ssx3_loading_registration *,
 uint64_t token,const struct ssx3_gpu_gl_resource_view *,size_t offset,
 void *output,size_t bytes,size_t *copied);

/* MAIN-owned real sampled images. A candidate survives native failure until
 * explicitly discarded; original stage contents survive until commit. */
struct ssx3_gpu_device_state { unsigned command_state,device_lost,texture_pending; };
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_device_state(ssx3_gpu_gl_surface *,struct ssx3_gpu_device_state *);
/* One actual device-stage action, executed on the real MAIN owner. */
enum { SSX3_TEXTURE_PREPARE=1, SSX3_TEXTURE_COMMIT, SSX3_TEXTURE_DISCARD, SSX3_TEXTURE_UNBIND
#ifdef SSX3_TEXTURE_TEST
, SSX3_TEXTURE_READBACK
#endif
 };
struct ssx3_texture_request { uint32_t action,stage,width,height; const void *rgba; size_t bytes; };
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_texture_prepare(ssx3_gpu_gl_surface *,uint32_t,uint32_t,uint32_t,const void *,size_t);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_texture_commit(ssx3_gpu_gl_surface *,uint32_t);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_texture_discard(ssx3_gpu_gl_surface *,uint32_t);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_texture_unbind(ssx3_gpu_gl_surface *,uint32_t);
#ifdef SSX3_TEXTURE_TEST
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_texture_readback(ssx3_gpu_gl_surface *,uint32_t,void *,size_t);
#endif

/* Runtime draw input is borrowed only until begin returns; the lower owner
 * copies it before submitting. A timeout retains the same actual attempt. */
struct ssx3_vk_runtime_draw_request;
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_draw_begin(ssx3_gpu_gl_surface *,ssx3_gpu_gl_resource *,uint32_t,uint32_t,const struct ssx3_vk_runtime_draw_request *);
/* Completes the actual prepared batch; timeout retains it for resume/discard. */
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_draw_flush(ssx3_gpu_gl_surface *,ssx3_gpu_gl_resource *);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_draw_resume(ssx3_gpu_gl_surface *,ssx3_gpu_gl_resource *);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_copy_actual(ssx3_gpu_gl_surface *,ssx3_gpu_gl_resource *,uint32_t,void *,void *,size_t);


#include "native_image_call.h"
struct ssx3_native_render_frame_version;
enum ssx3_vk_status ssx3_gpu_gl_surface_native_image(ssx3_gpu_gl_surface *, ssx3_gpu_gl_resource *, struct ssx3_native_image_call *);

#ifdef __cplusplus
}
#endif
#endif
