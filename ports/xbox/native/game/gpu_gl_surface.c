#include "host_render_limits.h"
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "gpu_gl_surface.h"
#include "gpu_vulkan_runtime_draw.h"
#include "gpu_vulkan_draw.h"
#include "gpu_vulkan_loading_ui.h"
#include "gpu_vulkan_images.h"
#include "gpu_vulkan_antialias.h"
#include "native_renderer_clear.h"
#include "native_render_frame_version.h"
#include "native_render_image_version.h"
#include <fenv.h>
#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host_thread.h"

/* Frozen Vulkan-only contract7be2770ed421ea79. Public gl_ spelling is retained
 * solely for caller compatibility. Native work is synchronous when successful;
 * interrupted work retains stable authority for explicit bounded settlement. */
struct draw_frame {
    float *depth,*packed;
    ssx3_gpu_vertex_batch *batch;
    ssx3_gpu_texture_image *image;
    struct ssx3_gpu_vertex_batch_output vertices;
    struct ssx3_gpu_texture_image_view material;
    struct ssx3_gpu_gl_draw_record record;
};
struct sequence_frame {
    struct draw_frame *draws[8];
    struct ssx3_gpu_gl_draw_record records[8];
    uint32_t count;
};
struct frame {
    struct ssx3_vk_image texture;
    struct ssx3_vk_transfer transfer;
    struct ssx3_vk_draw *native_draw;
    unsigned char *bytes;
    ssx3_gpu_draw_pipeline *pipeline;
    struct ssx3_gpu_draw_pipeline_view input;
    struct ssx3_gpu_gl_request source;
    struct ssx3_gpu_sample_surface_identity surface;
    uint32_t draw_count;
    struct ssx3_gpu_draw_compose_sample_record records[SSX3_GPU_DRAW_PIPELINE_DRAWS];
    struct draw_frame *draw;
    struct sequence_frame *sequence;
};
struct reader {struct ssx3_gpu_gl_view *slot;struct ssx3_gpu_gl_view exact;};
struct draw_reader {struct ssx3_gpu_gl_draw_view *slot;struct ssx3_gpu_gl_draw_view exact;};
struct sequence_reader {struct ssx3_gpu_gl_sequence_view *slot,exact;};
struct resource_reader {struct ssx3_gpu_gl_resource_view *slot,exact;};
struct ssx3_native_default_parent;
struct ssx3_gpu_gl_resource {
    struct ssx3_gpu_gl_resource *next;
    ssx3_gpu_gl_resource **slot;
    struct ssx3_gpu_gl_resource_info info;
    struct ssx3_vk_image color[2],depth;
    struct ssx3_vk_transfer transfer;
    unsigned color_initialized[2];
    unsigned native_image_holds;
    struct ssx3_gpu_present_loan *present_loan;
    unsigned present_preparing;
    unsigned native_depth_defined;
    struct ssx3_native_default_parent *native_parents;
    const struct ssx3_loading_registration *loading;
    uint64_t loading_token;
    SourceOpcodeFrameRequest loading_request;
    struct ssx3_loading_native_receipt loading_receipt;
    struct ssx3_vk_loading_ui *loading_ui;
    struct ssx3_vk_runtime_draw *runtime_draw;
    struct ssx3_vk_runtime_draw_batch *runtime_batch;
    struct native_texture *batch_texture;
    unsigned batch_color,batch_stage,batch_count,batch_phase;
    unsigned loading_complete,loading_resumable;
    uint32_t loading_state[5];
    unsigned char *rgba,*packed,*candidate_rgba,*candidate_packed;
    struct ssx3_gpu_gl_resource_clear pending_clear;
    struct ssx3_gpu_gl_viewport_request pending_viewport;
    uint32_t pending_color;
    unsigned draw_snapshot_pending,draw_snapshot_ready;
    uint64_t next_lease;
    struct resource_reader readers[SSX3_GPU_GL_SURFACE_VIEWS];
};
struct native_texture {
 struct ssx3_vk_image image;
 struct ssx3_vk_transfer transfer;
 uint32_t width,height;
 unsigned prepared;
};
/* One real native operation can write a default color and a default depth
 * owned by different resources. Retain their native identity until its exact
 * fence finishes; these are presentation-cache invalidations, not audits. */
struct native_default_effect {
 ssx3_gpu_gl_resource *resources[2];
 unsigned planes[2],count,is_clear,committed;
};
#define PACKET_TEX_SEEN_SLOTS 16384u
struct ssx3_gpu_gl_surface {
    pthread_mutex_t lock;pthread_t thread;
    ssx3_gpu_gl_surface **slot;
    struct ssx3_gpu_gl_options options;
    struct ssx3_gpu_gl_capabilities caps;
    struct ssx3_gpu_gl_error error;
    struct ssx3_vk_context *vk;unsigned vk_borrowed;
    struct ssx3_vk_runtime_pipeline_cache *runtime_pipeline_cache;
    struct ssx3_vk_runtime_draw *native_draw;
    struct ssx3_vk_transfer *native_readback;
    struct ssx3_vk_runtime_draw_batch *native_packet_batch;
    struct ssx3_native_image_clear packet_clear;
    struct ssx3_native_surface *packet_color,*packet_depth;
    struct ssx3_native_texture *packet_textures[SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT*3u];
    unsigned packet_texture_count,packet_pending_count,packet_pending_queries;
    struct ssx3_native_texture *packet_tex_seen_key[PACKET_TEX_SEEN_SLOTS];
    uint32_t packet_tex_seen_gen[PACKET_TEX_SEEN_SLOTS];
    uint32_t packet_tex_gen;
    struct ssx3_native_image_clear *native_clear;
    struct ssx3_native_texture *native_upload;
    struct ssx3_native_render_frame_version **capture_slot;
    unsigned capture_pending,capture_count,capture_failed;
    struct ssx3_vk_antialias *aa_cache[2];
    struct ssx3_vk_image *aa_source;
    struct native_default_effect aa_effect;
    uint32_t aa_viewport[4];
    unsigned aa_phase,aa_index,aa_mode,aa_attempted,aa_invalidate_pending;
    struct native_default_effect native_draw_effect,native_clear_effect,native_copy_effect,native_packet_effect[SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT];
    unsigned backend_ready,ready,current,closing;
    uint64_t generation,publication,next_lease;
    struct frame frames[2];
    struct reader readers[SSX3_GPU_GL_SURFACE_VIEWS];
    struct draw_reader draw_readers[SSX3_GPU_GL_SURFACE_VIEWS];
    struct sequence_reader sequence_readers[SSX3_GPU_GL_SURFACE_VIEWS];
    struct native_texture *textures[4],*texture_candidates[4];
    unsigned resource_count;
    ssx3_gpu_gl_resource *resources,*pending_resource,*batch_resource;
};
static atomic_flag exclusive=ATOMIC_FLAG_INIT;
static atomic_uint_fast64_t generations=1;
/* Current-request diagnostics only. Ownership, first cause, actual effect and
 * retirement counters are unchanged. Pure getters/CPU leases never call this. */
static void wait_report_begin(ssx3_gpu_gl_surface *s){
    s->error.retirement_result=0;s->error.has_retirement_result=0;
    s->vk->retirement_result=VK_SUCCESS;s->vk->has_retirement_result=0;
}
static void wait_report_copy(ssx3_gpu_gl_surface *s){
    s->error.has_retirement_result=s->vk->has_retirement_result;
    s->error.retirement_result=s->vk->has_retirement_result?(int32_t)s->vk->retirement_result:0;
}
static enum ssx3_gpu_gl_status fail(ssx3_gpu_gl_surface *s,enum ssx3_gpu_gl_status status,enum ssx3_gpu_gl_stage stage){
    memset(&s->error,0,sizeof s->error);s->error.sequence_draw=UINT32_MAX;s->error.element=UINT32_MAX;
    s->error.status=status;s->error.stage=stage;s->error.actual=s->caps;wait_report_copy(s);return status;
}
static enum ssx3_gpu_gl_status native_status(ssx3_gpu_gl_surface *s,enum ssx3_vk_status v,enum ssx3_gpu_gl_stage stage){
    if(v==SSX3_VK_OK){wait_report_copy(s);return SSX3_GPU_GL_OK;}
    enum ssx3_gpu_gl_status status=SSX3_GPU_GL_VULKAN;
    switch(v){
    case SSX3_VK_ARGUMENT:status=SSX3_GPU_GL_ARGUMENT;break;
    case SSX3_VK_PROFILE:status=SSX3_GPU_GL_PROFILE;break;
    case SSX3_VK_LIMIT:status=SSX3_GPU_GL_LIMIT;break;
    case SSX3_VK_NOMEM:status=SSX3_GPU_GL_NOMEM;break;
    case SSX3_VK_SOFTWARE:status=SSX3_GPU_GL_SOFTWARE;break;
    case SSX3_VK_ADAPTER:status=SSX3_GPU_GL_ADAPTER;break;
    case SSX3_VK_VERSION:status=SSX3_GPU_GL_VERSION;break;
    case SSX3_VK_EXTENSION:status=SSX3_GPU_GL_UNSUPPORTED;break;
    case SSX3_VK_BUSY:status=SSX3_GPU_GL_BUSY;break;
    case SSX3_VK_THREAD:status=SSX3_GPU_GL_THREAD;break;
    case SSX3_VK_NOT_READY:status=SSX3_GPU_GL_NOT_READY;break;
    case SSX3_VK_TIMEOUT:status=SSX3_GPU_GL_TIMEOUT;break;
    case SSX3_VK_DEVICE_LOST:status=SSX3_GPU_GL_DEVICE_LOST;break;
    case SSX3_VK_PIXELS:status=SSX3_GPU_GL_PIXELS;break;
    default:break;
    }
    const struct ssx3_vk_error *e=&s->vk->error;
    if(strstr(e->operation,"WaitForFences"))stage=SSX3_GPU_GL_WAIT;
    else if(strstr(e->operation,"QueueSubmit"))stage=SSX3_GPU_GL_SUBMIT;
    fail(s,status,stage);s->error.vk_result=(int32_t)e->result;s->error.has_vk_result=e->has_result;
    snprintf(s->error.operation,sizeof s->error.operation,"%s",e->operation);
    snprintf(s->error.detail,sizeof s->error.detail,"%.191s",e->detail);return status;
}
/* Policy preflight is outside getters and precedes all depth conversion/native
 * effects. Capture once so the refusal identifies the actual failed predicate. */
static enum ssx3_gpu_gl_status rounding_preflight(ssx3_gpu_gl_surface *s,enum ssx3_gpu_gl_stage stage){
    int actual=fegetround();if(actual==FE_TONEAREST)return SSX3_GPU_GL_OK;
    fail(s,SSX3_GPU_GL_NUMERIC,stage);
    snprintf(s->error.operation,sizeof s->error.operation,"logical-depth-rounding");
    snprintf(s->error.detail,sizeof s->error.detail,"predicate=FE_TONEAREST actual_round=%d required_round=%d",actual,FE_TONEAREST);
    return s->error.status;
}
static void capabilities(ssx3_gpu_gl_surface *s){
    const VkPhysicalDeviceProperties *p=&s->vk->properties;
    s->caps.adapter=s->options.adapter;s->caps.api_version=p->apiVersion;s->caps.driver_version=p->driverVersion;
    s->caps.vendor_id=p->vendorID;s->caps.device_id=p->deviceID;s->caps.device_type=(uint32_t)p->deviceType;
    s->caps.driver_id=(uint32_t)s->vk->driver.driverID;s->caps.queue_family=s->vk->queue_family;
    s->caps.sub_pixel_precision_bits=p->limits.subPixelPrecisionBits;s->caps.sub_texel_precision_bits=p->limits.subTexelPrecisionBits;
    snprintf(s->caps.device_name,sizeof s->caps.device_name,"%s",p->deviceName);
    snprintf(s->caps.driver_name,sizeof s->caps.driver_name,"%s",s->vk->driver.driverName);
    snprintf(s->caps.driver_info,sizeof s->caps.driver_info,"%s",s->vk->driver.driverInfo);
}
static enum ssx3_gpu_gl_status available(ssx3_gpu_gl_surface *s){
    if(s->vk->device_lost)return native_status(s,SSX3_VK_DEVICE_LOST,SSX3_GPU_GL_DEVICE);
    if(s->pending_resource||s->vk->command_state!=SSX3_VK_IDLE){
        fail(s,SSX3_GPU_GL_BUSY,SSX3_GPU_GL_COMMAND);
        snprintf(s->error.detail,sizeof s->error.detail,"Required no pending resource/command; resource_operation=%u command_state=%u submitted=%llu completed=%llu",
            s->pending_resource?s->pending_resource->info.pending_operation:0,(unsigned)s->vk->command_state,
            (unsigned long long)s->vk->submitted,(unsigned long long)s->vk->completed);return s->error.status;
    }
    if(s->batch_resource)return fail(s,SSX3_GPU_GL_BATCH_FLUSH_REQUIRED,SSX3_GPU_GL_COMMAND);
    if(!s->backend_ready)return fail(s,SSX3_GPU_GL_NOT_READY,SSX3_GPU_GL_DEVICE);
    memset(&s->vk->error,0,sizeof s->vk->error);return SSX3_GPU_GL_OK;
}
static enum ssx3_gpu_gl_status enter_native_owner(ssx3_gpu_gl_surface *s){
    if(!s)return SSX3_GPU_GL_ARGUMENT;
    if(!pthread_equal(pthread_self(),s->thread))return SSX3_GPU_GL_THREAD;
    return pthread_mutex_trylock(&s->lock)?SSX3_GPU_GL_BUSY:SSX3_GPU_GL_OK;
}
static enum ssx3_gpu_gl_status enter(ssx3_gpu_gl_surface *s){
    enum ssx3_gpu_gl_status status=enter_native_owner(s);
    if(status)return status;
    /* Legacy operations cannot retire or discard a native owner's command. */
    if(s->aa_phase||s->native_readback||s->native_draw||s->native_clear||s->native_upload||s->native_packet_batch||s->packet_color||s->packet_depth||s->packet_texture_count){
        pthread_mutex_unlock(&s->lock);return SSX3_GPU_GL_BUSY;
    }
    return SSX3_GPU_GL_OK;
}
static enum ssx3_gpu_gl_status leave(ssx3_gpu_gl_surface *s,enum ssx3_gpu_gl_status status){pthread_mutex_unlock(&s->lock);return status;}
static unsigned readers(ssx3_gpu_gl_surface *s){unsigned n=0;for(unsigned i=0;i<SSX3_GPU_GL_SURFACE_VIEWS;i++)n+=s->readers[i].slot!=NULL||s->draw_readers[i].slot!=NULL||s->sequence_readers[i].slot!=NULL;return n;}
static int overlap(const void *a,size_t an,const void *b,size_t bn){return bn&&(uintptr_t)a<(uintptr_t)b+bn&&(uintptr_t)b<(uintptr_t)a+an;}
static int draw_destination(ssx3_gpu_gl_surface *s,const void *out,size_t bytes){
    for(unsigned i=0;i<2;i++){
        const struct draw_frame *d=s->frames[i].draw;if(!d)continue;
        if(overlap(out,bytes,d,sizeof *d)||overlap(out,bytes,d->depth,d->depth?(size_t)s->options.width*s->options.height*sizeof(float):0)||
           overlap(out,bytes,d->packed,d->packed?(size_t)(d->vertices.count?d->vertices.count:d->record.vertex_count)*48:0)||overlap(out,bytes,d->vertices.data,d->vertices.bytes))return 0;
        for(unsigned j=0;j<d->material.level_count;j++)if(overlap(out,bytes,d->material.levels[j].rgba,d->material.levels[j].bytes))return 0;
    }
    for(unsigned i=0;i<SSX3_GPU_GL_SURFACE_VIEWS;i++)if(s->draw_readers[i].slot&&overlap(out,bytes,s->draw_readers[i].slot,sizeof *s->draw_readers[i].slot))return 0;
    return 1;
}
static int destination(ssx3_gpu_gl_surface *s,const void *out,size_t bytes){
    if(!out||bytes>UINTPTR_MAX-(uintptr_t)out||overlap(out,bytes,s,sizeof *s)||overlap(out,bytes,s->slot,sizeof *s->slot))return 0;
    if(!draw_destination(s,out,bytes))return 0;
    for(ssx3_gpu_gl_resource *r=s->resources;r;r=r->next){
        size_t n=(size_t)r->info.width*r->info.height*4;
        if(overlap(out,bytes,r,sizeof *r)||overlap(out,bytes,r->slot,sizeof *r->slot)||
           overlap(out,bytes,r->rgba,r->rgba?n:0)||overlap(out,bytes,r->packed,r->packed?n:0)||overlap(out,bytes,r->candidate_rgba,r->candidate_rgba?n:0)||
            overlap(out,bytes,r->candidate_packed,r->candidate_packed?n:0))return 0;
        for(unsigned j=0;j<SSX3_GPU_GL_SURFACE_VIEWS;j++)if(r->readers[j].slot&&overlap(out,bytes,r->readers[j].slot,sizeof *r->readers[j].slot))return 0;
    }
    for(unsigned i=0;i<2;i++)if(s->frames[i].sequence){
        const struct sequence_frame *q=s->frames[i].sequence;
        if(overlap(out,bytes,q,sizeof *q))return 0;
        for(unsigned j=0;j<q->count;j++)if(q->draws[j]){
            const struct draw_frame *d=q->draws[j];
            if(overlap(out,bytes,d,sizeof *d)||overlap(out,bytes,d->depth,d->depth?(size_t)s->options.width*s->options.height*sizeof(float):0)||
               overlap(out,bytes,d->packed,d->packed?(size_t)(d->vertices.count?d->vertices.count:d->record.vertex_count)*48:0)||overlap(out,bytes,d->vertices.data,d->vertices.bytes))return 0;
            for(unsigned k=0;k<d->material.level_count;k++)if(overlap(out,bytes,d->material.levels[k].rgba,d->material.levels[k].bytes))return 0;
        }
    }
    for(unsigned i=0;i<SSX3_GPU_GL_SURFACE_VIEWS;i++)if(s->sequence_readers[i].slot&&overlap(out,bytes,s->sequence_readers[i].slot,sizeof *s->sequence_readers[i].slot))return 0;
    for(unsigned i=0;i<2;i++)if(overlap(out,bytes,s->frames[i].bytes,s->frames[i].bytes?(size_t)s->options.width*s->options.height*4:0))return 0;
    for(unsigned i=0;i<SSX3_GPU_GL_SURFACE_VIEWS;i++)if(s->readers[i].slot&&overlap(out,bytes,s->readers[i].slot,sizeof *s->readers[i].slot))return 0;
    return 1;
}
#ifdef SSX3_EXTERNAL_DRAW_PIPELINE
static enum ssx3_gpu_gl_status release_input(ssx3_gpu_gl_surface *s,struct frame *f){
    if(f->input.lease_id){
        enum ssx3_gpu_draw_pipeline_status status=ssx3_gpu_draw_pipeline_release(f->pipeline,&f->input);
        if(status!=SSX3_GPU_PIPELINE_OK){fail(s,SSX3_GPU_GL_SOURCE,SSX3_GPU_GL_RELEASE);s->error.pipeline=status;return s->error.status;}
    }
    f->pipeline=NULL;return SSX3_GPU_GL_OK;
}
static enum ssx3_gpu_gl_status clear_draw_frame(ssx3_gpu_gl_surface *,struct frame *);
static enum ssx3_gpu_gl_status clear_sequence(ssx3_gpu_gl_surface *s,struct frame *f){
    struct sequence_frame *q=f->sequence;if(!q)return SSX3_GPU_GL_OK;
    for(unsigned i=q->count;i>0;i--)if(q->draws[i-1]){
        struct frame shell;memset(&shell,0,sizeof shell);shell.draw=q->draws[i-1];
        enum ssx3_gpu_gl_status status=clear_draw_frame(s,&shell);q->draws[i-1]=shell.draw;
        if(status){s->error.sequence_draw=i-1;return status;}
    }
    free(q);f->sequence=NULL;return SSX3_GPU_GL_OK;
}
#endif
static enum ssx3_gpu_gl_status clear_frame(ssx3_gpu_gl_surface *s,struct frame *f){
    if(s->pending_resource)return fail(s,SSX3_GPU_GL_BUSY,SSX3_GPU_GL_DELETE);
    enum ssx3_gpu_gl_status native=SSX3_GPU_GL_OK;
    if(f->native_draw){native=native_status(s,ssx3_vk_draw_close(s->vk,&f->native_draw),SSX3_GPU_GL_DELETE);if(native)return native;}
    native=native_status(s,ssx3_vk_transfer_close(s->vk,&f->transfer),SSX3_GPU_GL_DELETE);if(native)return native;
    native=native_status(s,ssx3_vk_image_close(s->vk,&f->texture),SSX3_GPU_GL_DELETE);if(native)return native;
#ifdef SSX3_EXTERNAL_DRAW_PIPELINE
    enum ssx3_gpu_gl_status sequence_status=clear_sequence(s,f);if(sequence_status)return sequence_status;
    enum ssx3_gpu_gl_status draw_status=clear_draw_frame(s,f);if(draw_status)return draw_status;
    enum ssx3_gpu_gl_status status=release_input(s,f);if(status)return status;
#else
    if(f->sequence||f->draw||f->input.lease_id)return fail(s,SSX3_GPU_GL_SOURCE,SSX3_GPU_GL_RELEASE);
#endif
    free(f->bytes);memset(f,0,sizeof *f);return SSX3_GPU_GL_OK;
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_create(ssx3_gpu_gl_surface **out,struct ssx3_vk_context *shared,const struct ssx3_gpu_gl_options *o,struct ssx3_gpu_gl_error *error){
    if(!out||*out||!shared||!o)return SSX3_GPU_GL_ARGUMENT;
    if(!ssx3_host_is_main_thread())return SSX3_GPU_GL_THREAD;
    if(o->profile!=SSX3_GPU_VULKAN_NATIVE_V1||o->flags||(o->adapter!=SSX3_GPU_GL_AUTO&&o->adapter!=SSX3_GPU_GL_AMD))return SSX3_GPU_GL_PROFILE;
    if(!o->width||!o->height||o->width>2048||o->height>2048||!o->maximum_readback_bytes||o->maximum_readback_bytes>16u*1024u*1024u||
       (size_t)o->width*o->height*4>o->maximum_readback_bytes)return SSX3_GPU_GL_LIMIT;
    if(error&&(overlap(error,sizeof *error,out,sizeof *out)||overlap(error,sizeof *error,o,sizeof *o)))return SSX3_GPU_GL_DESTINATION;
    if(atomic_flag_test_and_set(&exclusive))return SSX3_GPU_GL_BUSY;
    ssx3_gpu_gl_surface *s=calloc(1,sizeof *s);if(!s){atomic_flag_clear(&exclusive);return SSX3_GPU_GL_NOMEM;}
    uint_fast64_t gen=atomic_load(&generations);
    do{if(gen==UINT64_MAX){free(s);atomic_flag_clear(&exclusive);return SSX3_GPU_GL_LIMIT;}}while(!atomic_compare_exchange_weak(&generations,&gen,gen+1));
    if(pthread_mutex_init(&s->lock,NULL)){free(s);atomic_flag_clear(&exclusive);return SSX3_GPU_GL_NOMEM;}
    s->slot=out;s->vk=shared;s->thread=pthread_self();s->options=*o;s->caps.adapter=o->adapter;s->generation=gen;s->next_lease=1;*out=s;
    enum ssx3_vk_status v=ssx3_vk_child_open(s->vk);
    if(!v)s->vk_borrowed=1;
    enum ssx3_gpu_gl_status status=native_status(s,v,SSX3_GPU_GL_DEVICE);
    if(!status)capabilities(s);
    if(!status){s->backend_ready=1;fail(s,SSX3_GPU_GL_OK,SSX3_GPU_GL_NONE);}
    if(error)*error=s->error;
    return status;
}
#ifdef SSX3_EXTERNAL_DRAW_PIPELINE
static int source_identity(const struct ssx3_gpu_vertex_batch_identity *a,const struct ssx3_gpu_vertex_batch_identity *b){
    return a->owner_generation==b->owner_generation&&a->snapshot_id==b->snapshot_id&&a->source_generation==b->source_generation&&
        a->program_identity==b->program_identity&&a->vertex_count==b->vertex_count&&a->index_count==b->index_count;
}
static int surface_identity(const struct ssx3_gpu_sample_surface_identity *a,const struct ssx3_gpu_sample_surface_identity *b){
    return a->surface_generation==b->surface_generation&&a->target_generation==b->target_generation&&a->texture_resource_identity==b->texture_resource_identity&&source_identity(&a->source,&b->source);
}
static int input_valid(ssx3_gpu_gl_surface *s,struct frame *f,const struct ssx3_gpu_gl_request *request){
    const struct ssx3_gpu_draw_pipeline_view *v=&f->input;const struct ssx3_gpu_sample_surface_view *p=&v->computed.samples;
    size_t pixels=(size_t)s->options.width*s->options.height;
    if(v->owner_generation!=request->pipeline_owner_generation||v->publication_id!=request->publication_id||
       !v->computed.draw_count||v->computed.draw_count>8||!v->computed.records||
       p->width!=s->options.width||p->height!=s->options.height||p->sample_count!=4||p->pattern!=1||p->profile!=2||
       p->row_stride!=(size_t)s->options.width*4||p->resolved_bytes!=pixels*4||p->rgba_sample_bytes!=pixels*16||
       p->depth_sample_bytes!=pixels*4*sizeof(double)||p->stencil_bytes!=pixels*4||p->coverage_bytes!=pixels||
       !p->resolved_rgba||!p->rgba_samples||!p->depth_samples||!p->stencil_samples||!p->coverage||
       v->readback.width!=p->width||v->readback.height!=p->height||v->readback.bytes!=pixels*4||v->readback.row_stride!=p->row_stride||!v->readback.rgba||
       v->readback.target.target_generation!=p->identity.target_generation||v->readback.target.texture_resource_identity!=p->identity.texture_resource_identity||
       !source_identity(&v->readback.target.source,&p->identity.source)||
       !surface_identity(&v->computed.records[v->computed.draw_count-1].actual,&p->identity))return 0;
    return 1;
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_submit(ssx3_gpu_gl_surface *s,ssx3_gpu_draw_pipeline *pipeline,const struct ssx3_gpu_gl_request *request){
    enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
    wait_report_begin(s);
    if(s->closing)return leave(s,SSX3_GPU_GL_CLOSING);
    if(readers(s)||s->pending_resource)return leave(s,SSX3_GPU_GL_BUSY);
    if(!pipeline||!request||!request->pipeline_owner_generation||!request->publication_id)return leave(s,SSX3_GPU_GL_ARGUMENT);
    if(s->publication==UINT64_MAX)return leave(s,SSX3_GPU_GL_LIMIT);
    struct frame *f=&s->frames[s->current^1];status=clear_frame(s,f);if(status)return leave(s,status);
    status=available(s);if(status)return leave(s,status);
    f->pipeline=pipeline;
    enum ssx3_gpu_draw_pipeline_status lower=ssx3_gpu_draw_pipeline_retain(pipeline,&f->input);
    if(lower!=SSX3_GPU_PIPELINE_OK){fail(s,SSX3_GPU_GL_SOURCE,SSX3_GPU_GL_ACQUIRE);s->error.pipeline=lower;return leave(s,s->error.status);}
    if(!input_valid(s,f,request))return leave(s,fail(s,SSX3_GPU_GL_STALE,SSX3_GPU_GL_ACQUIRE));
    size_t bytes=(size_t)s->options.width*s->options.height*4;
    f->bytes=malloc(bytes);if(!f->bytes)return leave(s,fail(s,SSX3_GPU_GL_NOMEM,SSX3_GPU_GL_UPLOAD));
    f->source=*request;f->surface=f->input.computed.samples.identity;f->draw_count=f->input.computed.draw_count;
    memcpy(f->records,f->input.computed.records,f->draw_count*sizeof *f->records);
    status=native_status(s,ssx3_vk_image_open(s->vk,&f->texture,s->options.width,s->options.height,1,VK_FORMAT_R8G8B8A8_UNORM,
        VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT,SSX3_VK_DEPTH_NONE),SSX3_GPU_GL_UPLOAD);
    if(status)return leave(s,status);
    struct ssx3_vk_image_level level={f->input.computed.samples.resolved_rgba,s->options.width,s->options.height,bytes,(size_t)s->options.width*4};
    status=native_status(s,ssx3_vk_image_upload_rgba(s->vk,&f->transfer,&f->texture,1,&level),SSX3_GPU_GL_UPLOAD);if(status)return leave(s,status);
    status=native_status(s,ssx3_vk_transfer_close(s->vk,&f->transfer),SSX3_GPU_GL_DELETE);if(status)return leave(s,status);
    status=native_status(s,ssx3_vk_images_readback(s->vk,&f->transfer,&f->texture,NULL,f->bytes,bytes,NULL,0),SSX3_GPU_GL_READBACK);if(status)return leave(s,status);
    status=native_status(s,ssx3_vk_transfer_close(s->vk,&f->transfer),SSX3_GPU_GL_DELETE);if(status)return leave(s,status);
    if(memcmp(f->bytes,f->input.computed.samples.resolved_rgba,bytes))return leave(s,fail(s,SSX3_GPU_GL_PIXELS,SSX3_GPU_GL_READBACK));
    status=release_input(s,f);
    if(!status){s->current^=1;s->ready=1;s->publication++;fail(s,SSX3_GPU_GL_OK,SSX3_GPU_GL_NONE);}
    return leave(s,status);
}
#endif
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_capabilities(ssx3_gpu_gl_surface *s,struct ssx3_gpu_gl_capabilities *out){
    enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
    if(!destination(s,out,sizeof *out))return leave(s,SSX3_GPU_GL_DESTINATION);
    memcpy(out,&s->caps,sizeof *out);return leave(s,SSX3_GPU_GL_OK);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_discard_pending(ssx3_gpu_gl_surface *s){
    enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
    wait_report_begin(s);
    if(s->batch_resource)return leave(s,SSX3_GPU_GL_BATCH_FLUSH_REQUIRED);
    if(s->closing)return leave(s,SSX3_GPU_GL_CLOSING);
    if(s->pending_resource)return leave(s,SSX3_GPU_GL_BUSY);
    status=clear_frame(s,&s->frames[s->current^1]);
    return leave(s,status);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_last_error(ssx3_gpu_gl_surface *s,struct ssx3_gpu_gl_error *out){
    enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
    if(!destination(s,out,sizeof *out))return leave(s,SSX3_GPU_GL_DESTINATION);
    memcpy(out,&s->error,sizeof *out);return leave(s,SSX3_GPU_GL_OK);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_retain(ssx3_gpu_gl_surface *s,struct ssx3_gpu_gl_view *out){
    enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
    if(s->closing)return leave(s,SSX3_GPU_GL_CLOSING);
    if(!s->ready)return leave(s,SSX3_GPU_GL_NOT_READY);
    if(s->frames[s->current].draw||s->frames[s->current].sequence)return leave(s,SSX3_GPU_GL_PROFILE);
    if(!destination(s,out,sizeof *out))return leave(s,SSX3_GPU_GL_DESTINATION);
    struct ssx3_gpu_gl_view zero;memset(&zero,0,sizeof zero);if(memcmp(out,&zero,sizeof *out))return leave(s,SSX3_GPU_GL_ARGUMENT);
    unsigned i=0;while(i<SSX3_GPU_GL_SURFACE_VIEWS&&s->readers[i].slot)i++;
    if(i==SSX3_GPU_GL_SURFACE_VIEWS||s->next_lease==UINT64_MAX)return leave(s,SSX3_GPU_GL_LIMIT);
    struct reader *r=&s->readers[i];struct frame *f=&s->frames[s->current];memset(&r->exact,0,sizeof r->exact);
    r->exact.rgba=f->bytes;r->exact.records=f->records;r->exact.width=s->options.width;r->exact.height=s->options.height;r->exact.draw_count=f->draw_count;
    r->exact.bytes=(size_t)s->options.width*s->options.height*4;r->exact.row_stride=(size_t)s->options.width*4;
    r->exact.owner_generation=s->generation;r->exact.publication_id=s->publication;r->exact.lease_id=s->next_lease++;
    r->exact.source=f->source;r->exact.source_surface=f->surface;r->slot=out;memcpy(out,&r->exact,sizeof *out);return leave(s,SSX3_GPU_GL_OK);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_release(ssx3_gpu_gl_surface *s,struct ssx3_gpu_gl_view *view){
    enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
    if(!view)return leave(s,SSX3_GPU_GL_ARGUMENT);
    for(unsigned i=0;i<SSX3_GPU_GL_SURFACE_VIEWS;i++){struct reader *r=&s->readers[i];if(r->slot==view&&!memcmp(view,&r->exact,sizeof *view)){
        memset(view,0,sizeof *view);memset(r,0,sizeof *r);return leave(s,SSX3_GPU_GL_OK);}}
    return leave(s,SSX3_GPU_GL_STALE);
}

enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_device_state(ssx3_gpu_gl_surface*s,struct ssx3_gpu_device_state*out){
 enum ssx3_gpu_gl_status st=enter(s);if(st)return st;
 if(!out)return leave(s,SSX3_GPU_GL_ARGUMENT);
 struct ssx3_gpu_device_state v={0};v.command_state=s->vk->command_state;v.device_lost=s->vk->device_lost;
 for(unsigned i=0;i<4;i++)if((s->texture_candidates[i]&&(!s->texture_candidates[i]->prepared||s->texture_candidates[i]->transfer.active))||
    (s->textures[i]&&s->textures[i]->transfer.active))v.texture_pending=1;
 *out=v;return leave(s,SSX3_GPU_GL_OK);
}
/* Texture images belong to the live device, not its replaceable framebuffer.
 * Failed uploads keep their actual Vulkan owners in the candidate slot. */
static enum ssx3_gpu_gl_status texture_close_locked(ssx3_gpu_gl_surface *s,struct native_texture **slot){
    struct native_texture *t=*slot;
    if(!t)return SSX3_GPU_GL_OK;
    enum ssx3_gpu_gl_status st=native_status(s,ssx3_vk_transfer_close(s->vk,&t->transfer),SSX3_GPU_GL_DELETE);
    if(st)return st;
    st=native_status(s,ssx3_vk_image_close(s->vk,&t->image),SSX3_GPU_GL_DELETE);
    if(st)return st;
    free(t);*slot=NULL;return SSX3_GPU_GL_OK;
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_texture_prepare(ssx3_gpu_gl_surface *s,uint32_t stage,uint32_t w,uint32_t h,const void *rgba,size_t bytes){
    enum ssx3_gpu_gl_status st=enter(s);if(st)return st;
    if(stage>=4||!w||!h||!rgba||(size_t)w>SIZE_MAX/4||h>SIZE_MAX/((size_t)w*4)||bytes!=(size_t)w*h*4)
        return leave(s,SSX3_GPU_GL_ARGUMENT);
    if(s->closing||s->texture_candidates[stage])return leave(s,SSX3_GPU_GL_BUSY);
    st=available(s);if(st)return leave(s,st);
    struct native_texture *t=calloc(1,sizeof *t);
    if(!t)return leave(s,fail(s,SSX3_GPU_GL_NOMEM,SSX3_GPU_GL_UPLOAD));
    s->texture_candidates[stage]=t;t->width=w;t->height=h;
    st=native_status(s,ssx3_vk_image_open(s->vk,&t->image,w,h,1,VK_FORMAT_R8G8B8A8_UNORM,
        VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT,SSX3_VK_DEPTH_NONE),SSX3_GPU_GL_UPLOAD);
    if(st)return leave(s,st);
    struct ssx3_vk_image_level level={rgba,w,h,bytes,(size_t)w*4};
    st=native_status(s,ssx3_vk_image_upload_rgba(s->vk,&t->transfer,&t->image,1,&level),SSX3_GPU_GL_UPLOAD);
    if(st)return leave(s,st);
    st=native_status(s,ssx3_vk_transfer_close(s->vk,&t->transfer),SSX3_GPU_GL_DELETE);
    if(!st)t->prepared=1;
    return leave(s,st);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_texture_commit(ssx3_gpu_gl_surface *s,uint32_t stage){
    enum ssx3_gpu_gl_status st=enter(s);if(st)return st;
    if(stage>=4)return leave(s,SSX3_GPU_GL_ARGUMENT);
    if(s->closing||!s->texture_candidates[stage]||!s->texture_candidates[stage]->prepared)return leave(s,SSX3_GPU_GL_BUSY);
    st=available(s);if(st)return leave(s,st);
    st=texture_close_locked(s,&s->textures[stage]);if(st)return leave(s,st);
    s->textures[stage]=s->texture_candidates[stage];s->texture_candidates[stage]=NULL;
    return leave(s,SSX3_GPU_GL_OK);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_texture_discard(ssx3_gpu_gl_surface *s,uint32_t stage){
    enum ssx3_gpu_gl_status st=enter(s);if(st)return st;
 if(s->batch_resource)return leave(s,SSX3_GPU_GL_BATCH_FLUSH_REQUIRED);
    if(stage>=4)return leave(s,SSX3_GPU_GL_ARGUMENT);
    st=texture_close_locked(s,&s->texture_candidates[stage]);return leave(s,st);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_texture_unbind(ssx3_gpu_gl_surface *s,uint32_t stage){
    enum ssx3_gpu_gl_status st=enter(s);if(st)return st;
 if(s->batch_resource)return leave(s,SSX3_GPU_GL_BATCH_FLUSH_REQUIRED);
    if(stage>=4)return leave(s,SSX3_GPU_GL_ARGUMENT);
    if(s->pending_resource&&s->pending_resource->runtime_draw)return leave(s,SSX3_GPU_GL_BUSY);
    /* Disposal uses real transfer/image close, including its finite wait and
     * lost-device retirement rules; ordinary availability is not cleanup authority. */
    st=texture_close_locked(s,&s->textures[stage]);return leave(s,st);
}
#ifdef SSX3_TEXTURE_TEST
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_texture_readback(ssx3_gpu_gl_surface *s,uint32_t stage,void *out,size_t bytes){
    enum ssx3_gpu_gl_status st=enter(s);if(st)return st;
    if(stage>=4||!out||!s->textures[stage])return leave(s,SSX3_GPU_GL_ARGUMENT);
    struct native_texture *t=s->textures[stage];
    if(bytes!=(size_t)t->width*t->height*4)return leave(s,SSX3_GPU_GL_ARGUMENT);
    st=available(s);if(st)return leave(s,st);
    st=native_status(s,ssx3_vk_images_readback(s->vk,&t->transfer,&t->image,NULL,out,bytes,NULL,0),SSX3_GPU_GL_READBACK);
    if(!st)st=native_status(s,ssx3_vk_transfer_close(s->vk,&t->transfer),SSX3_GPU_GL_DELETE);
    return leave(s,st);
}
#endif

static enum ssx3_vk_status native_aa_close(ssx3_gpu_gl_surface *s);
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_destroy(ssx3_gpu_gl_surface **slot){
    if(!slot||!*slot)return SSX3_GPU_GL_ARGUMENT;
    ssx3_gpu_gl_surface *s=*slot;enum ssx3_gpu_gl_status status=enter_native_owner(s);if(status)return status;
    if(s->native_readback||s->native_draw||s->native_clear||s->native_upload||s->native_packet_batch||s->packet_color||s->packet_depth||s->packet_texture_count)return leave(s,SSX3_GPU_GL_BUSY);
 if(s->batch_resource)return leave(s,SSX3_GPU_GL_BATCH_FLUSH_REQUIRED);
    wait_report_begin(s);
    if(slot!=s->slot)return leave(s,SSX3_GPU_GL_STALE);
    if(readers(s)||s->resource_count||s->pending_resource||s->capture_slot)return leave(s,SSX3_GPU_GL_BUSY);
    for(unsigned i=0;i<4;i++)if(s->textures[i]||s->texture_candidates[i])return leave(s,SSX3_GPU_GL_BUSY);
    s->closing=1;
    status=native_status(s,native_aa_close(s),SSX3_GPU_GL_DELETE);if(status)return leave(s,status);
    for(unsigned i=0;i<2;i++){unsigned index=i?s->current:(s->current^1);status=clear_frame(s,&s->frames[index]);if(status)return leave(s,status);}
    if(s->vk_borrowed){
        status=native_status(s,ssx3_vk_runtime_pipeline_cache_close(s->vk,&s->runtime_pipeline_cache),SSX3_GPU_GL_DELETE);if(status)return leave(s,status);
        status=native_status(s,ssx3_vk_child_close(s->vk),SSX3_GPU_GL_DELETE);if(status)return leave(s,status);
        s->vk_borrowed=0;
    }
    pthread_mutex_unlock(&s->lock);pthread_mutex_destroy(&s->lock);free(s);*slot=NULL;atomic_flag_clear(&exclusive);return SSX3_GPU_GL_OK;
}
#ifdef SSX3_EXTERNAL_DRAW_PIPELINE
static enum ssx3_gpu_gl_status release_draw_inputs(ssx3_gpu_gl_surface *s,struct draw_frame *d){
    if(d->material.lease_id){enum ssx3_gpu_texture_image_status status=ssx3_gpu_texture_image_release(d->image,&d->material);
        if(status!=SSX3_GPU_TEXTURE_IMAGE_OK){fail(s,SSX3_GPU_GL_TEXTURE,SSX3_GPU_GL_RELEASE);s->error.texture=status;return s->error.status;}}
    d->image=NULL;
    if(d->vertices.output_id){enum ssx3_gpu_vertex_batch_status status=ssx3_gpu_vertex_batch_release(d->batch,&d->vertices);
        if(status!=SSX3_GPU_VERTEX_BATCH_OK){fail(s,SSX3_GPU_GL_VERTEX,SSX3_GPU_GL_RELEASE);s->error.batch=status;return s->error.status;}}
    d->batch=NULL;return SSX3_GPU_GL_OK;
}
static enum ssx3_gpu_gl_status clear_draw_frame(ssx3_gpu_gl_surface *s,struct frame *f){
    struct draw_frame *d=f->draw;if(!d)return SSX3_GPU_GL_OK;
    enum ssx3_gpu_gl_status status=release_draw_inputs(s,d);if(status)return status;
    free(d->depth);free(d->packed);free(d);f->draw=NULL;return SSX3_GPU_GL_OK;
}
static int draw_options_valid(ssx3_gpu_gl_surface *s,const struct ssx3_gpu_gl_draw_options *o,const struct ssx3_gpu_vertex_batch_request *r){
    if(o&&(o->texture_mode>1||!isfinite(o->texture_lod)||o->texture_lod<0||
       (!o->texture_mode&&o->texture_lod!=0)||(o->texture_mode&&o->texture_level)))return 0;
    if(!o||!r||o->profile!=1||o->pixel_profile!=1||o->clip_policy!=1||o->sample_count!=1||o->stencil_enabled||o->flags&~7u||
       o->position_slot||o->color_slot<3||o->color_slot>12||o->uv_slot<3||o->uv_slot>12||o->color_slot==o->uv_slot||o->texture_level>=16||
       !o->texture_resource_identity||r->topology!=SSX3_GPU_DRAW_TRIANGLE_LIST||
       (r->mode!=SSX3_GPU_VERTEX_BATCH_INDEXED&&r->mode!=SSX3_GPU_VERTEX_BATCH_NONINDEXED))return 0;
    if(!r->count||r->count>4096||r->count%3||r->first%3||!o->viewport_width||!o->viewport_height||
       o->viewport_x>=s->options.width||o->viewport_y>=s->options.height||o->viewport_width>s->options.width-o->viewport_x||o->viewport_height>s->options.height-o->viewport_y||
       !o->maximum_vertex_bytes||o->maximum_vertex_bytes>1024*1024||r->count*48u>o->maximum_vertex_bytes||
       !o->maximum_texture_bytes||o->maximum_texture_bytes>64u*1024u*1024u||!isfinite(o->clear_depth)||o->clear_depth<0||o->clear_depth>1)return 0;
    return 1;
}
static enum ssx3_gpu_gl_status pack_vertices(ssx3_gpu_gl_surface *s,struct draw_frame *d,const struct ssx3_gpu_vertex_batch_request *r,const struct ssx3_gpu_gl_draw_options *o){
    const struct ssx3_gpu_vertex_batch_output *v=&d->vertices;
    if(v->count!=r->count||v->first!=r->first||v->mode!=r->mode||v->bytes!=(size_t)v->count*sizeof *v->data||!v->data||!source_identity(&v->source,&r->expected))return fail(s,SSX3_GPU_GL_STALE,SSX3_GPU_GL_GEOMETRY);
    d->packed=malloc((size_t)v->count*48);if(!d->packed)return fail(s,SSX3_GPU_GL_NOMEM,SSX3_GPU_GL_GEOMETRY);
    const unsigned slots[3]={o->position_slot,o->color_slot,o->uv_slot};
    for(unsigned i=0;i<v->count;i++){
        const struct ssx3_gpu_vertex_result *value=&v->data[i];
        if(value->source_generation!=v->source.source_generation||value->program_identity!=v->source.program_identity||value->snapshot_id!=v->source.snapshot_id||value->vertex>=v->source.vertex_count)return fail(s,SSX3_GPU_GL_STALE,SSX3_GPU_GL_GEOMETRY);
        for(unsigned slot=0;slot<3;slot++){
            unsigned xy_only=slot==2&&(o->flags&SSX3_GPU_GL_DRAW_UV_XY);
            unsigned mask=value->output_written[slots[slot]];
            if(xy_only?(mask&12u)!=12u:mask!=15u){fail(s,SSX3_GPU_GL_VERTEX,SSX3_GPU_GL_GEOMETRY);s->error.element=i;return s->error.status;}
            for(unsigned lane=0;lane<4;lane++){
                /* Native shader consumes UV.xy only. Do not read/mark undefined source ZW. */
                float f=xy_only&&lane>=2?0.0f:value->output[slots[slot]][lane];
                if(!isfinite(f)||fabsf(f)>65536){fail(s,SSX3_GPU_GL_NUMERIC,SSX3_GPU_GL_GEOMETRY);s->error.element=i;return s->error.status;}
                d->packed[(size_t)i*12+slot*4+lane]=f;
            }
        }
        if(d->packed[(size_t)i*12+3]<1.0f/65536){fail(s,SSX3_GPU_GL_NUMERIC,SSX3_GPU_GL_GEOMETRY);s->error.element=i;return s->error.status;}
    }
    return SSX3_GPU_GL_OK;
}
static enum ssx3_gpu_gl_status acquire_draw(ssx3_gpu_gl_surface *s,struct draw_frame *d,ssx3_gpu_vertex_batch *batch,ssx3_gpu_texture_image *image,
    const struct ssx3_gpu_vertex_batch_request *request,const struct ssx3_gpu_gl_draw_options *options){
    d->batch=batch;d->image=image;
    enum ssx3_gpu_vertex_batch_status b=ssx3_gpu_vertex_batch_run(batch,request,&d->vertices);
    if(b!=SSX3_GPU_VERTEX_BATCH_OK){fail(s,SSX3_GPU_GL_VERTEX,SSX3_GPU_GL_ACQUIRE);s->error.batch=b;return s->error.status;}
    enum ssx3_gpu_gl_status status=pack_vertices(s,d,request,options);if(status)return status;
    enum ssx3_gpu_texture_image_status t=ssx3_gpu_texture_image_retain(image,&d->material);
    if(t!=SSX3_GPU_TEXTURE_IMAGE_OK){fail(s,SSX3_GPU_GL_TEXTURE,SSX3_GPU_GL_ACQUIRE);s->error.texture=t;return s->error.status;}
    const struct ssx3_gpu_texture_image_view *m=&d->material;const struct ssx3_gpu_vertex_batch_identity *source=&d->vertices.source;
    if(m->owner_generation!=source->owner_generation||m->snapshot_id!=source->snapshot_id||m->source_generation!=source->source_generation||m->program_identity!=source->program_identity||
       options->texture_level>=m->level_count||!m->levels)return fail(s,SSX3_GPU_GL_STALE,SSX3_GPU_GL_ACQUIRE);
    const struct ssx3_gpu_texture_image_level *level=&m->levels[options->texture_level];
    if(level->resource_identity!=options->texture_resource_identity||!level->width||!level->height||level->width>8192||level->height>8192||
       level->row_stride!=(size_t)level->width*4||level->bytes!=(size_t)level->width*level->height*4||level->bytes>options->maximum_texture_bytes||!level->rgba)return fail(s,SSX3_GPU_GL_STALE,SSX3_GPU_GL_ACQUIRE);
    if(options->texture_mode){
        if(m->level_count>16||options->texture_lod>(float)(m->level_count-1))return fail(s,SSX3_GPU_GL_TEXTURE,SSX3_GPU_GL_ACQUIRE);
        size_t total=0;uint32_t w=level->width,h=level->height;
        for(unsigned i=0;i<m->level_count;i++){
            const struct ssx3_gpu_texture_image_level *p=&m->levels[i];
            size_t n=(size_t)w*h*4;
            if(p->width!=w||p->height!=h||p->bytes!=n||p->row_stride!=(size_t)w*4||!p->rgba||!p->resource_identity||
               n>options->maximum_texture_bytes-total)return fail(s,SSX3_GPU_GL_TEXTURE,SSX3_GPU_GL_ACQUIRE);
            for(unsigned j=0;j<i;j++)if(p->resource_identity==m->levels[j].resource_identity)return fail(s,SSX3_GPU_GL_STALE,SSX3_GPU_GL_ACQUIRE);
            total+=n;
            if(i+1<m->level_count&&w==1&&h==1)return fail(s,SSX3_GPU_GL_TEXTURE,SSX3_GPU_GL_ACQUIRE);
            w=w>1?w/2:1;h=h>1?h/2:1;
        }
        if(total!=m->rgba_bytes)return fail(s,SSX3_GPU_GL_TEXTURE,SSX3_GPU_GL_ACQUIRE);
    }
    d->record.request=*request;d->record.options=*options;d->record.source=*source;d->record.batch_generation=d->vertices.batch_generation;d->record.output_id=d->vertices.output_id;
    d->record.image_generation=m->image_generation;d->record.texture_resource_identity=level->resource_identity;d->record.vertex_count=d->vertices.count;
    d->record.texture_width=level->width;d->record.texture_height=level->height;return SSX3_GPU_GL_OK;
}
static void draw_input(struct draw_frame *d,struct ssx3_vk_draw_input *v){
    const struct ssx3_gpu_gl_draw_options *o=&d->record.options;memset(v,0,sizeof *v);
    v->vertices=d->packed;v->vertex_count=d->vertices.count;v->levels=&d->material.levels[o->texture_mode?0:o->texture_level];
    v->level_count=o->texture_mode?d->material.level_count:1;v->texture_mode=o->texture_mode;v->texture_lod=o->texture_lod;
    v->flags=o->flags&3u;v->viewport_x=o->viewport_x;v->viewport_y=o->viewport_y;
    v->viewport_width=o->viewport_width;v->viewport_height=o->viewport_height;
}
static enum ssx3_gpu_gl_status execute_draws(ssx3_gpu_gl_surface *s,struct frame *f,uint32_t count,struct draw_frame **draws){
    struct ssx3_vk_draw_input inputs[8];for(unsigned i=0;i<count;i++)draw_input(draws[i],&inputs[i]);
    const struct ssx3_gpu_gl_draw_options *o=&draws[0]->record.options;
    struct ssx3_vk_draw_target target={.width=s->options.width,.height=s->options.height,.clear_depth=o->clear_depth};
    memcpy(target.clear_rgba,o->clear_rgba,4);
    struct ssx3_vk_draw_diagnostic diagnostic={UINT32_MAX,UINT32_MAX};
    enum ssx3_gpu_gl_status status=native_status(s,ssx3_vk_draw_render(s->vk,&f->native_draw,&target,count,inputs,&diagnostic),SSX3_GPU_GL_DRAW);
    if(status){s->error.sequence_draw=diagnostic.draw;s->error.element=diagnostic.element;return status;}
    struct ssx3_vk_draw_output out;
    status=native_status(s,ssx3_vk_draw_output(s->vk,f->native_draw,&out),SSX3_GPU_GL_READBACK);if(status)return status;
    size_t pixels=(size_t)s->options.width*s->options.height;
    if(!out.rgba||!out.depth||out.width!=s->options.width||out.height!=s->options.height||out.draw_count!=count||
       out.rgba_bytes!=pixels*4||out.depth_bytes!=pixels*sizeof(float)||out.row_stride!=(size_t)s->options.width*4)
        return fail(s,SSX3_GPU_GL_PIXELS,SSX3_GPU_GL_READBACK);
    f->bytes=malloc(pixels*4);draws[0]->depth=malloc(pixels*sizeof(float));
    if(!f->bytes||!draws[0]->depth)return fail(s,SSX3_GPU_GL_NOMEM,SSX3_GPU_GL_READBACK);
    memcpy(f->bytes,out.rgba,pixels*4);memcpy(draws[0]->depth,out.depth,pixels*sizeof(float));
    for(size_t i=0;i<pixels;i++)if(!isfinite(draws[0]->depth[i])||draws[0]->depth[i]<0||draws[0]->depth[i]>1)
        return fail(s,SSX3_GPU_GL_NUMERIC,SSX3_GPU_GL_READBACK);
    for(unsigned i=0;i<count;i++){
        const struct ssx3_vk_draw_facts *v=&out.facts[i];struct ssx3_gpu_gl_draw_record *r=&draws[i]->record;
        r->vertex_module_created=v->vertex_module_created;r->fragment_module_created=v->fragment_module_created;r->pipeline_created=v->pipeline_created;
        r->recorded=v->recorded;r->submitted=v->submitted;r->completed=v->completed;
        if(!r->vertex_module_created||!r->fragment_module_created||!r->pipeline_created||!r->recorded||!r->submitted||!r->completed)
            return fail(s,SSX3_GPU_GL_NOT_READY,SSX3_GPU_GL_READBACK);
    }
    for(unsigned i=count;i>0;i--){status=release_draw_inputs(s,draws[i-1]);if(status){s->error.sequence_draw=i-1;return status;}}
    return SSX3_GPU_GL_OK;
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_submit_vertices(ssx3_gpu_gl_surface *s,ssx3_gpu_vertex_batch *batch,ssx3_gpu_texture_image *image,
    const struct ssx3_gpu_vertex_batch_request *request,const struct ssx3_gpu_gl_draw_options *options){
    enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
    wait_report_begin(s);
    if(s->closing)return leave(s,SSX3_GPU_GL_CLOSING);
    if(readers(s)||s->pending_resource)return leave(s,SSX3_GPU_GL_BUSY);
    if(!batch||!image||!request||!options)return leave(s,SSX3_GPU_GL_ARGUMENT);
    if(!draw_options_valid(s,options,request))return leave(s,fail(s,SSX3_GPU_GL_PROFILE,SSX3_GPU_GL_GEOMETRY));
    if(s->publication==UINT64_MAX)return leave(s,SSX3_GPU_GL_LIMIT);
    struct frame *f=&s->frames[s->current^1];status=clear_frame(s,f);if(status)return leave(s,status);
    status=available(s);if(status)return leave(s,status);
    f->draw=calloc(1,sizeof *f->draw);if(!f->draw)return leave(s,fail(s,SSX3_GPU_GL_NOMEM,SSX3_GPU_GL_GEOMETRY));
    status=acquire_draw(s,f->draw,batch,image,request,options);
    if(!status){struct draw_frame *draw=f->draw;status=execute_draws(s,f,1,&draw);}
    if(!status){s->current^=1;s->ready=1;s->publication++;fail(s,SSX3_GPU_GL_OK,SSX3_GPU_GL_NONE);}
    return leave(s,status);
}
#endif
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_retain_vertices(ssx3_gpu_gl_surface *s,struct ssx3_gpu_gl_draw_view *out){
    enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
    if(s->closing)return leave(s,SSX3_GPU_GL_CLOSING);
    if(!s->ready)return leave(s,SSX3_GPU_GL_NOT_READY);
    struct frame *f=&s->frames[s->current];if(!f->draw)return leave(s,SSX3_GPU_GL_PROFILE);
    if(!destination(s,out,sizeof *out))return leave(s,SSX3_GPU_GL_DESTINATION);
    struct ssx3_gpu_gl_draw_view zero;memset(&zero,0,sizeof zero);if(memcmp(out,&zero,sizeof *out))return leave(s,SSX3_GPU_GL_ARGUMENT);
    unsigned i=0;while(i<SSX3_GPU_GL_SURFACE_VIEWS&&s->draw_readers[i].slot)i++;
    if(i==SSX3_GPU_GL_SURFACE_VIEWS||s->next_lease==UINT64_MAX)return leave(s,SSX3_GPU_GL_LIMIT);
    struct draw_reader *r=&s->draw_readers[i];memset(&r->exact,0,sizeof r->exact);r->slot=out;
    r->exact.rgba=f->bytes;r->exact.depth=f->draw->depth;r->exact.record=&f->draw->record;r->exact.width=s->options.width;r->exact.height=s->options.height;
    r->exact.rgba_bytes=(size_t)s->options.width*s->options.height*4;r->exact.depth_bytes=(size_t)s->options.width*s->options.height*sizeof(float);r->exact.row_stride=(size_t)s->options.width*4;
    r->exact.owner_generation=s->generation;r->exact.publication_id=s->publication;r->exact.lease_id=s->next_lease++;memcpy(out,&r->exact,sizeof *out);return leave(s,SSX3_GPU_GL_OK);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_release_vertices(ssx3_gpu_gl_surface *s,struct ssx3_gpu_gl_draw_view *view){
    enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
    if(!view)return leave(s,SSX3_GPU_GL_ARGUMENT);
    for(unsigned i=0;i<SSX3_GPU_GL_SURFACE_VIEWS;i++){struct draw_reader *r=&s->draw_readers[i];if(r->slot==view&&!memcmp(view,&r->exact,sizeof *view)){
        memset(view,0,sizeof *view);memset(r,0,sizeof *r);return leave(s,SSX3_GPU_GL_OK);}}
    return leave(s,SSX3_GPU_GL_STALE);
}
#ifdef SSX3_EXTERNAL_DRAW_PIPELINE
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_submit_sequence(ssx3_gpu_gl_surface *s,uint32_t count,
    const struct ssx3_gpu_gl_sequence_draw *draws,const struct ssx3_gpu_gl_sequence_budget *budget){
    enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
    wait_report_begin(s);
    if(s->closing)return leave(s,SSX3_GPU_GL_CLOSING);
    if(readers(s)||s->pending_resource)return leave(s,SSX3_GPU_GL_BUSY);
    if(!draws||!budget||!count||count>8)return leave(s,SSX3_GPU_GL_ARGUMENT);
    if(budget->profile!=1||budget->flags||!budget->maximum_vertex_bytes||budget->maximum_vertex_bytes>8u*1024u*1024u||
       !budget->maximum_texture_bytes||budget->maximum_texture_bytes>64u*1024u*1024u)return leave(s,SSX3_GPU_GL_PROFILE);
    size_t vertices=0;
    for(unsigned i=0;i<count;i++){
        const struct ssx3_gpu_gl_sequence_draw *d=&draws[i];
        if(!d->batch||!d->image||!draw_options_valid(s,&d->options,&d->request)||
           memcmp(d->options.clear_rgba,draws[0].options.clear_rgba,4)||d->options.clear_depth!=draws[0].options.clear_depth){
            fail(s,SSX3_GPU_GL_PROFILE,SSX3_GPU_GL_GEOMETRY);s->error.sequence_draw=i;return leave(s,s->error.status);}
        size_t n=(size_t)d->request.count*48;
        if(n>budget->maximum_vertex_bytes-vertices){fail(s,SSX3_GPU_GL_LIMIT,SSX3_GPU_GL_GEOMETRY);s->error.sequence_draw=i;return leave(s,s->error.status);}
        vertices+=n;
    }
    if(s->publication==UINT64_MAX)return leave(s,SSX3_GPU_GL_LIMIT);
    struct frame *f=&s->frames[s->current^1];status=clear_frame(s,f);if(status)return leave(s,status);
    status=available(s);if(status)return leave(s,status);
    f->sequence=calloc(1,sizeof *f->sequence);if(!f->sequence){status=fail(s,SSX3_GPU_GL_NOMEM,SSX3_GPU_GL_ACQUIRE);goto end_sequence;}
    struct sequence_frame *q=f->sequence;q->count=count;size_t texture_bytes=0;
    for(unsigned i=0;i<count;i++){
        q->draws[i]=calloc(1,sizeof *q->draws[i]);if(!q->draws[i]){status=fail(s,SSX3_GPU_GL_NOMEM,SSX3_GPU_GL_ACQUIRE);s->error.sequence_draw=i;goto end_sequence;}
        const struct ssx3_gpu_gl_sequence_draw *d=&draws[i];
        status=acquire_draw(s,q->draws[i],d->batch,d->image,&d->request,&d->options);
        if(status){s->error.sequence_draw=i;goto end_sequence;}
        size_t n=d->options.texture_mode?q->draws[i]->material.rgba_bytes:q->draws[i]->material.levels[d->options.texture_level].bytes;
        if(n>budget->maximum_texture_bytes-texture_bytes){status=fail(s,SSX3_GPU_GL_LIMIT,SSX3_GPU_GL_ACQUIRE);s->error.sequence_draw=i;goto end_sequence;}
        texture_bytes+=n;
    }
    status=execute_draws(s,f,count,q->draws);if(status)goto end_sequence;
    for(unsigned i=0;i<count;i++)q->records[i]=q->draws[i]->record;
end_sequence:
    if(!status){s->current^=1;s->ready=1;s->publication++;fail(s,SSX3_GPU_GL_OK,SSX3_GPU_GL_NONE);}
    return leave(s,status);
}
#endif
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_retain_sequence(ssx3_gpu_gl_surface *s,struct ssx3_gpu_gl_sequence_view *out){
    enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
    if(s->closing)return leave(s,SSX3_GPU_GL_CLOSING);
    if(!s->ready)return leave(s,SSX3_GPU_GL_NOT_READY);
    struct frame *f=&s->frames[s->current];struct sequence_frame *q=f->sequence;if(!q)return leave(s,SSX3_GPU_GL_PROFILE);
    if(!destination(s,out,sizeof *out))return leave(s,SSX3_GPU_GL_DESTINATION);
    struct ssx3_gpu_gl_sequence_view zero={0};if(memcmp(out,&zero,sizeof *out))return leave(s,SSX3_GPU_GL_ARGUMENT);
    unsigned i=0;while(i<SSX3_GPU_GL_SURFACE_VIEWS&&s->sequence_readers[i].slot)i++;
    if(i==SSX3_GPU_GL_SURFACE_VIEWS||s->next_lease==UINT64_MAX)return leave(s,SSX3_GPU_GL_LIMIT);
    struct sequence_reader *r=&s->sequence_readers[i];r->slot=out;memset(&r->exact,0,sizeof r->exact);
    r->exact.rgba=f->bytes;r->exact.depth=q->draws[0]->depth;r->exact.records=q->records;r->exact.draw_count=q->count;
    r->exact.width=s->options.width;r->exact.height=s->options.height;r->exact.rgba_bytes=(size_t)s->options.width*s->options.height*4;
    r->exact.depth_bytes=(size_t)s->options.width*s->options.height*sizeof(float);r->exact.row_stride=(size_t)s->options.width*4;
    r->exact.owner_generation=s->generation;r->exact.publication_id=s->publication;r->exact.lease_id=s->next_lease++;
    memcpy(out,&r->exact,sizeof *out);return leave(s,SSX3_GPU_GL_OK);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_release_sequence(ssx3_gpu_gl_surface *s,struct ssx3_gpu_gl_sequence_view *out){
    enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
    if(!out)return leave(s,SSX3_GPU_GL_ARGUMENT);
    for(unsigned i=0;i<SSX3_GPU_GL_SURFACE_VIEWS;i++){struct sequence_reader *r=&s->sequence_readers[i];if(r->slot==out&&!memcmp(out,&r->exact,sizeof *out)){
        memset(out,0,sizeof *out);memset(r,0,sizeof *r);return leave(s,SSX3_GPU_GL_OK);}}
    return leave(s,SSX3_GPU_GL_STALE);
}
static ssx3_gpu_gl_resource *resource_find(ssx3_gpu_gl_surface *s,const ssx3_gpu_gl_resource *p){
 for(ssx3_gpu_gl_resource*r=s->resources;r;r=r->next){if(r==p)return r;}return NULL;
}
static uint64_t resource_generation(void){
 uint_fast64_t g=atomic_load(&generations);
 while(g<UINT64_MAX){if(atomic_compare_exchange_weak(&generations,&g,g+1))return g;}return 0;
}
static void resource_error(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*r,enum ssx3_gpu_gl_status status){
    if(status&&!r->info.first_error.status)r->info.first_error=s->error;
}
static int native_image_layout_known(const struct ssx3_vk_image *image)
{return image->layout_known&&(!image->resolve||image->resolve->layout_known);}
static int native_resource_layout_known(const ssx3_gpu_gl_resource *r)
{return native_image_layout_known(&r->color[0])&&native_image_layout_known(&r->color[1])&&native_image_layout_known(&r->depth);}
static void resource_counts(ssx3_gpu_gl_resource *r){
    r->info.color_live=(r->color[0].image!=VK_NULL_HANDLE)+(r->color[1].image!=VK_NULL_HANDLE);
    r->info.depth_live=r->depth.image!=VK_NULL_HANDLE;r->info.framebuffers_live=0;
    r->info.actual_color_format=r->color[0].image?(uint32_t)r->color[0].format:(r->color[1].image?(uint32_t)r->color[1].format:0);
    r->info.actual_depth_format=r->depth.image?(uint32_t)r->depth.format:0;
    r->info.color_views_live=(r->color[0].view!=VK_NULL_HANDLE)+(r->color[1].view!=VK_NULL_HANDLE);
    r->info.depth_view_live=r->depth.view!=VK_NULL_HANDLE;r->info.color_initialized[0]=r->color_initialized[0];r->info.color_initialized[1]=r->color_initialized[1];
    r->info.actual_allocation_bytes=(size_t)(r->color[0].allocation_size+r->color[1].allocation_size+r->depth.allocation_size);
    if(r->color[0].resolve)r->info.actual_allocation_bytes+=(size_t)r->color[0].resolve->allocation_size;
    if(r->color[1].resolve)r->info.actual_allocation_bytes+=(size_t)r->color[1].resolve->allocation_size;
    if(r->depth.resolve)r->info.actual_allocation_bytes+=(size_t)r->depth.resolve->allocation_size;
    r->info.actual_staging_bytes=(size_t)r->transfer.staging.allocation_size;
    size_t ui_alloc=0,ui_staging=0;unsigned ui_fb=0;ssx3_vk_loading_ui_usage(r->loading_ui,&ui_alloc,&ui_staging,&ui_fb);
    r->info.actual_allocation_bytes+=ui_alloc;r->info.actual_staging_bytes+=ui_staging;r->info.framebuffers_live=ui_fb;
    size_t draw_bytes=0;unsigned draw_fb=0;ssx3_vk_runtime_draw_info(r->runtime_draw,NULL,NULL,&draw_bytes,&draw_fb);
    r->info.actual_allocation_bytes+=draw_bytes;r->info.framebuffers_live+=draw_fb;
    draw_bytes=0;draw_fb=0;ssx3_vk_runtime_draw_batch_info(r->runtime_batch,NULL,NULL,NULL,&draw_bytes,&draw_fb);
    r->info.actual_allocation_bytes+=draw_bytes;r->info.framebuffers_live+=draw_fb;
}
static enum ssx3_gpu_gl_status resource_result(ssx3_gpu_gl_surface *s,ssx3_gpu_gl_resource *r,enum ssx3_vk_status v,enum ssx3_gpu_gl_stage stage){
    enum ssx3_gpu_gl_status status=native_status(s,v,stage);resource_counts(r);resource_error(s,r,status);return status;
}
static void resource_pending(ssx3_gpu_gl_surface *s,ssx3_gpu_gl_resource *r,unsigned operation){
    r->info.pending_operation=operation;
    if(operation==SSX3_GPU_RESOURCE_PENDING_DRAW){
        if(r->runtime_batch)ssx3_vk_runtime_draw_batch_info(r->runtime_batch,&r->info.pending_attempt,&r->info.pending_submission,NULL,NULL,NULL);
        else ssx3_vk_runtime_draw_info(r->runtime_draw,&r->info.pending_attempt,&r->info.pending_submission,NULL,NULL);
        r->info.gpu_state_uncertain=r->info.pending_attempt!=0;s->pending_resource=r;return;
    }
    r->info.pending_submission=r->transfer.submitted?r->transfer.submission:
        (s->vk->command_state==SSX3_VK_PENDING?s->vk->submitted:0);
    r->info.pending_attempt=r->transfer.attempt?r->transfer.attempt:(s->vk->submission_in_use?s->vk->attempted:0);
    r->info.gpu_state_uncertain=1;s->pending_resource=r;
}
static enum ssx3_gpu_gl_status resource_discard(ssx3_gpu_gl_surface *s,ssx3_gpu_gl_resource *r){
    if(r->loading)return SSX3_GPU_GL_BUSY;
    if(r->info.views)return SSX3_GPU_GL_BUSY;
    if(s->pending_resource&&s->pending_resource!=r)return SSX3_GPU_GL_BUSY;
    if(!r->info.pending_operation)return SSX3_GPU_GL_OK;
    enum ssx3_vk_status v;
    if(r->info.pending_operation==SSX3_GPU_RESOURCE_PENDING_DRAW){
        if(r->runtime_batch)v=ssx3_vk_runtime_draw_batch_close(s->vk,&r->runtime_batch);
        else v=ssx3_vk_runtime_draw_close(s->vk,&r->runtime_draw);
    }else if(r->info.pending_operation==SSX3_GPU_RESOURCE_PENDING_VIEWPORT){
        /* A QueueSubmit returning LOSS may own in-use work without accepted
         * submission. Only its exact attempt's actual fence can permit disposal. */
        if(s->vk->submission_in_use&&(!r->info.pending_attempt||r->info.pending_attempt!=s->vk->attempted)){
            fail(s,SSX3_GPU_GL_STALE,SSX3_GPU_GL_WAIT);
            snprintf(s->error.detail,sizeof s->error.detail,"Pending viewport attempt actual=%llu required=%llu",
                (unsigned long long)s->vk->attempted,(unsigned long long)r->info.pending_attempt);
            resource_error(s,r,s->error.status);return s->error.status;
        }
        v=ssx3_vk_retire_for_cleanup(s->vk);
        if(v)return resource_result(s,r,v,SSX3_GPU_GL_WAIT);
        /* CleanupOK is disposal permission only. Never reset/record work on a
         * lost device, and never turn a disposal wait into completed output. */
        v=s->vk->device_lost?SSX3_VK_OK:ssx3_vk_command_discard(s->vk);
    }else v=ssx3_vk_transfer_close(s->vk,&r->transfer);
    enum ssx3_gpu_gl_status status=resource_result(s,r,v,SSX3_GPU_GL_DELETE);if(status)return status;
    free(r->candidate_rgba);free(r->candidate_packed);r->candidate_rgba=NULL;r->candidate_packed=NULL;r->draw_snapshot_pending=0;
    if(s->batch_resource==r){s->batch_resource=NULL;r->batch_count=0;r->batch_phase=0;r->batch_texture=NULL;}
    r->info.pending_operation=0;r->info.pending_submission=0;r->info.pending_attempt=0;s->pending_resource=NULL;
    /* Settlement never retroactively publishes or asserts rollback. */
    r->info.gpu_state_uncertain=1;return SSX3_GPU_GL_OK;
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_discard_pending(ssx3_gpu_gl_surface *s,ssx3_gpu_gl_resource *p){
    enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
    wait_report_begin(s);
    ssx3_gpu_gl_resource *r=resource_find(s,p);if(!r)return leave(s,SSX3_GPU_GL_STALE);
    if(s->batch_resource&&!r->info.pending_operation)return leave(s,SSX3_GPU_GL_BATCH_FLUSH_REQUIRED);
    status=resource_discard(s,r);return leave(s,status);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_create(ssx3_gpu_gl_surface*s,
    ssx3_gpu_gl_resource **out,const struct ssx3_gpu_gl_resource_options *o){
    enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
    wait_report_begin(s);
    if(s->closing)return leave(s,SSX3_GPU_GL_CLOSING);
    if(!out||!destination(s,out,sizeof *out)||*out||!o)return leave(s,SSX3_GPU_GL_ARGUMENT);
    if(o->profile!=1||o->color_format!=SSX3_GPU_GL_RESOURCE_RGBA8||o->depth_format!=SSX3_GPU_GL_RESOURCE_D24S8||(o->samples!=1&&o->samples!=2&&o->samples!=4))return leave(s,SSX3_GPU_GL_PROFILE);
    uint64_t packed=(uint64_t)o->width*o->height*4u;
    if(!o->width||!o->height||o->width>SSX3_HOST_RENDER_MAX_AXIS||o->height>SSX3_HOST_RENDER_MAX_AXIS||packed>SSX3_HOST_RENDER_MAX_BYTES||packed>SIZE_MAX/(4u*(o->samples==1?1u:o->samples+1u)))return leave(s,SSX3_GPU_GL_LIMIT);
    size_t n=(size_t)packed;
    size_t gpu=n*4u*(o->samples==1?1u:o->samples+1u);
    if(o->maximum_gpu_bytes<gpu||o->maximum_readback_bytes<n*4||s->resource_count==4)return leave(s,SSX3_GPU_GL_LIMIT);
    if(o->samples!=1){
        const VkFormat formats[2]={VK_FORMAT_R8G8B8A8_UNORM,VK_FORMAT_D32_SFLOAT_S8_UINT};
        const VkImageUsageFlags usages[2]={VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,
            VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT};
        for(unsigned i=0;i<2;i++){VkImageFormatProperties properties;
            VkResult v=vkGetPhysicalDeviceImageFormatProperties(s->vk->physical,formats[i],VK_IMAGE_TYPE_2D,VK_IMAGE_TILING_OPTIMAL,usages[i],0,&properties);
            if(v==VK_ERROR_FORMAT_NOT_SUPPORTED)return leave(s,SSX3_GPU_GL_UNSUPPORTED);
            if(v!=VK_SUCCESS)return leave(s,native_status(s,ssx3_vk_native_error(s->vk,v,"resource samples","image format capability query"),SSX3_GPU_GL_UPLOAD));
            if(!(properties.sampleCounts&(VkSampleCountFlagBits)o->samples))return leave(s,SSX3_GPU_GL_UNSUPPORTED);
            if(o->width>properties.maxExtent.width||o->height>properties.maxExtent.height)return leave(s,SSX3_GPU_GL_LIMIT);
        }
    }
    for(ssx3_gpu_gl_resource *q=s->resources;q;q=q->next)if(q->info.closing)return leave(s,SSX3_GPU_GL_CLOSING);
    status=available(s);if(status)return leave(s,status);
    uint64_t g=resource_generation();if(!g)return leave(s,SSX3_GPU_GL_LIMIT);
    ssx3_gpu_gl_resource *r=calloc(1,sizeof *r);if(!r)return leave(s,SSX3_GPU_GL_NOMEM);
    r->slot=out;r->next_lease=1;r->info.owner_generation=s->generation;r->info.resource_generation=g;
    r->info.width=o->width;r->info.height=o->height;r->info.color_format=o->color_format;r->info.depth_format=o->depth_format;r->info.samples=o->samples;
    r->info.depth_readback_conversion=SSX3_GPU_DEPTH_READBACK_F32_TO_D24;
    r->info.gpu_bytes=gpu;r->info.readback_bytes=n*2;r->next=s->resources;s->resources=r;s->resource_count++;*out=r;
    for(unsigned i=0;i<2;i++){
        status=resource_result(s,r,ssx3_vk_image_open_samples(s->vk,&r->color[i],o->width,o->height,1,VK_FORMAT_R8G8B8A8_UNORM,
            VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|
            VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT,SSX3_VK_DEPTH_NONE,(VkSampleCountFlagBits)o->samples),SSX3_GPU_GL_UPLOAD);
        if(status)return leave(s,status);
        r->info.color_generation[i]=resource_generation();if(!r->info.color_generation[i]){status=fail(s,SSX3_GPU_GL_LIMIT,SSX3_GPU_GL_UPLOAD);resource_error(s,r,status);return leave(s,status);}
    }
    status=resource_result(s,r,ssx3_vk_image_open_samples(s->vk,&r->depth,o->width,o->height,1,VK_FORMAT_D32_SFLOAT_S8_UINT,
        VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
        VK_IMAGE_ASPECT_DEPTH_BIT|VK_IMAGE_ASPECT_STENCIL_BIT,SSX3_VK_DEPTH_LOGICAL_D24S8_FROM_F32,(VkSampleCountFlagBits)o->samples),SSX3_GPU_GL_UPLOAD);
    if(status)return leave(s,status);
    r->info.depth_generation=resource_generation();if(!r->info.depth_generation){status=fail(s,SSX3_GPU_GL_LIMIT,SSX3_GPU_GL_UPLOAD);resource_error(s,r,status);return leave(s,status);}
    r->info.ready=1;fail(s,SSX3_GPU_GL_OK,SSX3_GPU_GL_NONE);return leave(s,SSX3_GPU_GL_OK);
}

static enum ssx3_gpu_gl_status runtime_draw_finish(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*r,enum ssx3_vk_status v){
 enum ssx3_gpu_gl_status status=resource_result(s,r,v,SSX3_GPU_GL_WAIT);
 if(status){resource_pending(s,r,SSX3_GPU_RESOURCE_PENDING_DRAW);return status;}
 if(r->draw_snapshot_pending){
  status=rounding_preflight(s,SSX3_GPU_GL_READBACK);
  if(status){resource_pending(s,r,SSX3_GPU_RESOURCE_PENDING_DRAW);return status;}
  size_t n=(size_t)r->info.width*r->info.height*4u;
  v=ssx3_vk_runtime_draw_readback(s->vk,r->runtime_draw,r->candidate_rgba,r->candidate_packed,n);
  status=resource_result(s,r,v,SSX3_GPU_GL_READBACK);
  if(status){resource_pending(s,r,SSX3_GPU_RESOURCE_PENDING_DRAW);return status;}
 }
 status=resource_result(s,r,ssx3_vk_runtime_draw_close(s->vk,&r->runtime_draw),SSX3_GPU_GL_DELETE);
 if(status){resource_pending(s,r,SSX3_GPU_RESOURCE_PENDING_DRAW);return status;}
 r->info.pending_operation=0;r->info.pending_attempt=0;r->info.pending_submission=0;
 if(s->pending_resource==r)s->pending_resource=NULL;
 r->info.content_epoch++;if(r->info.draw_generation!=UINT64_MAX)r->info.draw_generation++;
 r->info.color_content_epoch[r->pending_color]=r->info.content_epoch;
 r->info.depth_content_epoch=r->info.content_epoch;r->info.readback_ready=0;
 if(r->draw_snapshot_pending){
  free(r->rgba);free(r->packed);r->rgba=r->candidate_rgba;r->packed=r->candidate_packed;
  r->candidate_rgba=r->candidate_packed=NULL;r->draw_snapshot_pending=0;r->draw_snapshot_ready=1;
  r->info.publication_id++;r->info.readback_ready=1;r->info.readback_color=r->pending_color;
  r->info.pixel_defined=1;r->info.pixel_oracle_checked=0;r->info.source_transport_completed=1;
  r->info.present_content_policy=SSX3_LOADING_DEFINED_CONTENT;r->info.readback_content_epoch=r->info.content_epoch;
  r->info.readback_color_epoch=r->info.color_content_epoch[r->pending_color];r->info.readback_depth_epoch=r->info.depth_content_epoch;
 }else r->draw_snapshot_ready=0;
 r->info.gpu_state_uncertain=0;return SSX3_GPU_GL_OK;
}
/* Requires surface lock. No prepared batch is reported as completed. */
static enum ssx3_gpu_gl_status runtime_batch_flush_locked(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*r){
 if(!r->runtime_batch||s->batch_resource!=r)return SSX3_GPU_GL_STALE;
 enum ssx3_vk_status v=SSX3_VK_OK;
 if(r->batch_phase==0){v=ssx3_vk_runtime_draw_batch_submit(s->vk,r->runtime_batch);
  if(v){r->batch_phase=3;resource_pending(s,r,SSX3_GPU_RESOURCE_PENDING_DRAW);return resource_result(s,r,v,SSX3_GPU_GL_SUBMIT);}
  r->batch_phase=1;
 }
 if(r->batch_phase==1){v=ssx3_vk_runtime_draw_batch_wait(s->vk,r->runtime_batch);
  if(v){resource_pending(s,r,SSX3_GPU_RESOURCE_PENDING_DRAW);return resource_result(s,r,v,SSX3_GPU_GL_WAIT);}
  r->batch_phase=2;
 }
 if(r->batch_phase!=2)return SSX3_GPU_GL_BUSY;
 v=ssx3_vk_runtime_draw_batch_close(s->vk,&r->runtime_batch);
 if(v){resource_pending(s,r,SSX3_GPU_RESOURCE_PENDING_DRAW);return resource_result(s,r,v,SSX3_GPU_GL_DELETE);}
 r->info.pending_operation=0;r->info.pending_attempt=0;r->info.pending_submission=0;
 if(s->pending_resource==r)s->pending_resource=NULL;
 r->info.content_epoch+=r->batch_count;
 if(UINT64_MAX-r->info.draw_generation<r->batch_count)r->info.draw_generation=UINT64_MAX;
 else r->info.draw_generation+=r->batch_count;
 r->info.color_content_epoch[r->batch_color]=r->info.content_epoch;
 r->info.depth_content_epoch=r->info.content_epoch;r->info.readback_ready=0;
 r->info.pixel_defined=0;r->info.pixel_oracle_checked=0;r->info.source_transport_completed=0;
 r->draw_snapshot_ready=0;r->info.gpu_state_uncertain=0;
 r->batch_count=0;r->batch_phase=0;r->batch_texture=NULL;s->batch_resource=NULL;
 return resource_result(s,r,SSX3_VK_OK,SSX3_GPU_GL_WAIT);
}
static enum ssx3_gpu_gl_status runtime_batch_enqueue_locked(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*r,
 uint32_t color,uint32_t stage,const struct ssx3_vk_runtime_draw_request*q){
 if(q->source_readback||!ssx3_vk_runtime_draw_request_supported(q))return SSX3_GPU_GL_PROFILE;
 if(s->batch_resource&&s->batch_resource!=r)return SSX3_GPU_GL_BATCH_FLUSH_REQUIRED;
 struct native_texture*texture=q->fragment_kind?NULL:s->textures[stage];
 if(r->runtime_batch&&(r->batch_count>=SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT||r->batch_color!=color||
    r->batch_stage!=stage||r->batch_texture!=texture))return SSX3_GPU_GL_BATCH_FLUSH_REQUIRED;
 if(s->pending_resource||s->vk->command_state!=SSX3_VK_IDLE||s->vk->submission_in_use)return SSX3_GPU_GL_BUSY;
 if(s->vk->device_lost)return native_status(s,SSX3_VK_DEVICE_LOST,SSX3_GPU_GL_DEVICE);
 if(!s->backend_ready)return SSX3_GPU_GL_NOT_READY;
 if(r->info.content_epoch>UINT64_MAX-(uint64_t)(r->batch_count+1u))return SSX3_GPU_GL_LIMIT;
 if(!r->runtime_batch){
  struct ssx3_vk_runtime_draw_target t={&r->color[color],&r->depth,texture?&texture->image:NULL};
  enum ssx3_vk_status v=ssx3_vk_runtime_draw_batch_open(s->vk,&s->runtime_pipeline_cache,&r->runtime_batch,&t);
  if(v)return resource_result(s,r,v,SSX3_GPU_GL_DRAW);
  r->batch_color=color;r->batch_stage=stage;r->batch_texture=texture;r->batch_phase=0;s->batch_resource=r;
 }
 enum ssx3_vk_status v=ssx3_vk_runtime_draw_batch_append(s->vk,r->runtime_batch,q);
 if(v){
  unsigned n=0;ssx3_vk_runtime_draw_batch_info(r->runtime_batch,NULL,NULL,&n,NULL,NULL);
  if(!n){enum ssx3_vk_status close=ssx3_vk_runtime_draw_batch_close(s->vk,&r->runtime_batch);
   if(!close){s->batch_resource=NULL;r->batch_texture=NULL;}
   else{r->batch_phase=3;resource_pending(s,r,SSX3_GPU_RESOURCE_PENDING_DRAW);return resource_result(s,r,close,SSX3_GPU_GL_DELETE);}}
  else if(n!=r->batch_count){r->batch_phase=3;resource_pending(s,r,SSX3_GPU_RESOURCE_PENDING_DRAW);}
  return resource_result(s,r,v,SSX3_GPU_GL_DRAW);
 }
 ++r->batch_count;return resource_result(s,r,SSX3_VK_OK,SSX3_GPU_GL_DRAW);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_draw_flush(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*p){
 enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
 wait_report_begin(s);ssx3_gpu_gl_resource*r=resource_find(s,p);
 if(!r)return leave(s,SSX3_GPU_GL_STALE);
 if(!r->runtime_batch||s->batch_resource!=r)return leave(s,SSX3_GPU_GL_STALE);
 status=runtime_batch_flush_locked(s,r);return leave(s,status);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_draw_begin(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*p,uint32_t color,uint32_t stage,const struct ssx3_vk_runtime_draw_request*q){
 enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
 wait_report_begin(s);ssx3_gpu_gl_resource*r=resource_find(s,p);
 if(!r)return leave(s,SSX3_GPU_GL_STALE);
 if(s->closing||r->info.closing)return leave(s,SSX3_GPU_GL_CLOSING);
 if(!r->info.ready||r->info.gpu_state_uncertain)return leave(s,SSX3_GPU_GL_NOT_READY);
 if(color>1||stage>=4||!q||(!q->fragment_kind&&(!s->textures[stage]||!s->textures[stage]->prepared))||
    !r->color_initialized[color]||!r->info.depth_initialized||q->width!=r->info.width||q->height!=r->info.height)
  return leave(s,SSX3_GPU_GL_PROFILE);
 if(r->info.views||r->loading||r->runtime_draw||s->pending_resource)return leave(s,SSX3_GPU_GL_BUSY);
 if(r->info.content_epoch==UINT64_MAX)return leave(s,SSX3_GPU_GL_LIMIT);
 if(q->defer_submit){status=runtime_batch_enqueue_locked(s,r,color,stage,q);return leave(s,status);}
 status=available(s);if(status)return leave(s,status);
 if(q->source_readback&&r->info.publication_id!=UINT64_MAX){
  size_t n=(size_t)r->info.width*r->info.height*4u;
  r->candidate_rgba=malloc(n);r->candidate_packed=malloc(n);
  if(!r->candidate_rgba||!r->candidate_packed){
   free(r->candidate_rgba);free(r->candidate_packed);r->candidate_rgba=r->candidate_packed=NULL;
  }else r->draw_snapshot_pending=1;
 }
 struct ssx3_vk_runtime_draw_request ordinary=*q;
 if(q->source_readback&&!r->draw_snapshot_pending){ordinary.source_readback=0;q=&ordinary;}
 r->draw_snapshot_ready=0;
 struct ssx3_vk_runtime_draw_target t={&r->color[color],&r->depth,q->fragment_kind?NULL:&s->textures[stage]->image};
 r->pending_color=color;
 enum ssx3_vk_status v=ssx3_vk_runtime_draw_begin_cached(s->vk,&s->runtime_pipeline_cache,&r->runtime_draw,&t,q);
 if(v&&r->draw_snapshot_pending&&ssx3_vk_runtime_draw_capture_setup_failed(r->runtime_draw)){
  enum ssx3_vk_status closed=ssx3_vk_runtime_draw_close(s->vk,&r->runtime_draw);
  if(closed){
   status=resource_result(s,r,closed,SSX3_GPU_GL_DELETE);
   resource_pending(s,r,SSX3_GPU_RESOURCE_PENDING_DRAW);return leave(s,status);
  }
  free(r->candidate_rgba);free(r->candidate_packed);r->candidate_rgba=r->candidate_packed=NULL;r->draw_snapshot_pending=0;
  ordinary.source_readback=0;q=&ordinary;
  v=ssx3_vk_runtime_draw_begin_cached(s->vk,&s->runtime_pipeline_cache,&r->runtime_draw,&t,q);
 }
 if(v&&!r->runtime_draw){free(r->candidate_rgba);free(r->candidate_packed);r->candidate_rgba=r->candidate_packed=NULL;r->draw_snapshot_pending=0;return leave(s,resource_result(s,r,v,SSX3_GPU_GL_DRAW));}
 uint64_t attempt=0;ssx3_vk_runtime_draw_info(r->runtime_draw,&attempt,NULL,NULL,NULL);
 if(v&&!attempt){
  status=resource_result(s,r,v,SSX3_GPU_GL_DRAW);
  enum ssx3_vk_status close=ssx3_vk_runtime_draw_close(s->vk,&r->runtime_draw);
  if(close)resource_pending(s,r,SSX3_GPU_RESOURCE_PENDING_DRAW);
  else {free(r->candidate_rgba);free(r->candidate_packed);r->candidate_rgba=r->candidate_packed=NULL;r->draw_snapshot_pending=0;}
  return leave(s,status);
 }
 r->info.gpu_state_uncertain=1;r->info.readback_ready=0;
 r->info.pixel_defined=0;r->info.pixel_oracle_checked=0;r->info.source_transport_completed=0;
 status=runtime_draw_finish(s,r,v);return leave(s,status);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_draw_resume(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*p){
 enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
 wait_report_begin(s);ssx3_gpu_gl_resource*r=resource_find(s,p);
 if(!r)return leave(s,SSX3_GPU_GL_STALE);
 if(s->pending_resource!=r||r->info.pending_operation!=SSX3_GPU_RESOURCE_PENDING_DRAW)
  return leave(s,SSX3_GPU_GL_STALE);
 if(r->runtime_batch){status=runtime_batch_flush_locked(s,r);return leave(s,status);}
 if(!r->runtime_draw)return leave(s,SSX3_GPU_GL_STALE);
 status=runtime_draw_finish(s,r,ssx3_vk_runtime_draw_resume(s->vk,r->runtime_draw));return leave(s,status);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_info(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*p,struct ssx3_gpu_gl_resource_info*out){
 enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
 ssx3_gpu_gl_resource*r=resource_find(s,p);if(!r)return leave(s,SSX3_GPU_GL_STALE);
 if(!destination(s,out,sizeof*out))return leave(s,SSX3_GPU_GL_DESTINATION);
 r->info.color_initialized[0]=r->color_initialized[0];r->info.color_initialized[1]=r->color_initialized[1];*out=r->info;out->device_lost=s->vk->device_lost;return leave(s,SSX3_GPU_GL_OK);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_clear(ssx3_gpu_gl_surface *s,ssx3_gpu_gl_resource *p,const struct ssx3_gpu_gl_resource_clear *c){
    enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
    wait_report_begin(s);
    ssx3_gpu_gl_resource *r=resource_find(s,p);if(!r)return leave(s,SSX3_GPU_GL_STALE);
    if(s->closing||r->info.closing)return leave(s,SSX3_GPU_GL_CLOSING);
    if(!r->info.ready)return leave(s,SSX3_GPU_GL_NOT_READY);
    if(r->info.views||r->loading)return leave(s,SSX3_GPU_GL_BUSY);
    if(!c||c->color_index>1||!isfinite(c->depth)||c->depth<0||c->depth>1||c->stencil>255)return leave(s,SSX3_GPU_GL_PROFILE);
    if(r->info.clear_generation==UINT64_MAX||r->info.content_epoch==UINT64_MAX)return leave(s,SSX3_GPU_GL_LIMIT);
    status=rounding_preflight(s,SSX3_GPU_GL_CLEAR);if(status)return leave(s,status);
    status=available(s);if(status)return leave(s,status);
    r->pending_clear=*c;r->info.gpu_state_uncertain=1;r->color_initialized[c->color_index]=0;r->info.depth_initialized=0;r->info.readback_ready=0;
    status=resource_result(s,r,ssx3_vk_images_clear(s->vk,&r->transfer,&r->color[c->color_index],&r->depth,c->rgba,c->depth,c->stencil),SSX3_GPU_GL_CLEAR);
    if(!status)status=resource_result(s,r,ssx3_vk_transfer_close(s->vk,&r->transfer),SSX3_GPU_GL_DELETE);
    if(status){resource_pending(s,r,SSX3_GPU_RESOURCE_PENDING_CLEAR);return leave(s,status);}
    r->info.clear_generation++;r->info.content_epoch++;r->info.color_content_epoch[c->color_index]=r->info.depth_content_epoch=r->info.content_epoch;r->info.depth_initialized=1;r->info.gpu_state_uncertain=!native_resource_layout_known(r);r->color_initialized[c->color_index]=1;
    fail(s,SSX3_GPU_GL_OK,SSX3_GPU_GL_NONE);return leave(s,SSX3_GPU_GL_OK);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_clear_depth(ssx3_gpu_gl_surface *s,ssx3_gpu_gl_resource *p,uint32_t color){
 enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
 wait_report_begin(s);ssx3_gpu_gl_resource *r=resource_find(s,p);if(!r)return leave(s,SSX3_GPU_GL_STALE);
 if(s->closing||r->info.closing)return leave(s,SSX3_GPU_GL_CLOSING);
 if(!r->info.ready)return leave(s,SSX3_GPU_GL_NOT_READY);
 if(r->info.views||r->loading)return leave(s,SSX3_GPU_GL_BUSY);
 if(color>1)return leave(s,SSX3_GPU_GL_ARGUMENT);
 if(r->info.clear_generation==UINT64_MAX||r->info.content_epoch==UINT64_MAX)return leave(s,SSX3_GPU_GL_LIMIT);
 status=rounding_preflight(s,SSX3_GPU_GL_CLEAR);if(status)return leave(s,status);
 status=available(s);if(status)return leave(s,status);
 static const unsigned char unused_rgba[4]={0,0,0,0};
 r->info.gpu_state_uncertain=1;r->info.depth_initialized=0;r->info.readback_ready=0;
 status=resource_result(s,r,ssx3_vk_images_clear_selected(s->vk,&r->transfer,&r->color[color],&r->depth,3,unused_rgba,1.0,0),SSX3_GPU_GL_CLEAR);
 if(!status)status=resource_result(s,r,ssx3_vk_transfer_close(s->vk,&r->transfer),SSX3_GPU_GL_DELETE);
 if(status){resource_pending(s,r,SSX3_GPU_RESOURCE_PENDING_CLEAR);return leave(s,status);}
 r->info.clear_generation++;r->info.content_epoch++;r->info.depth_content_epoch=r->info.content_epoch;
 r->info.depth_initialized=1;r->info.gpu_state_uncertain=!native_resource_layout_known(r);
 fail(s,SSX3_GPU_GL_OK,SSX3_GPU_GL_NONE);return leave(s,SSX3_GPU_GL_OK);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_import_initial(
 ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*p,uint32_t color,const void*rgba,size_t bytes){
 enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
 wait_report_begin(s);ssx3_gpu_gl_resource*r=resource_find(s,p);
 if(!r)return leave(s,SSX3_GPU_GL_STALE);
 if(s->closing||r->info.closing)return leave(s,SSX3_GPU_GL_CLOSING);
 if(!r->info.ready||r->info.gpu_state_uncertain)return leave(s,SSX3_GPU_GL_NOT_READY);
 if(r->info.views||r->loading||s->pending_resource)return leave(s,SSX3_GPU_GL_BUSY);
 if(color>1||!rgba||bytes!=(size_t)r->info.width*r->info.height*4||
    r->color_initialized[color]||r->info.color_content_epoch[color]||
    !r->color[color].layout_known||r->color[color].layout!=VK_IMAGE_LAYOUT_UNDEFINED)
  return leave(s,SSX3_GPU_GL_PROFILE);
 if(r->info.content_epoch==UINT64_MAX)return leave(s,SSX3_GPU_GL_LIMIT);
 status=available(s);if(status)return leave(s,status);
 r->info.gpu_state_uncertain=1;r->info.readback_ready=0;
 status=resource_result(s,r,ssx3_vk_image_upload_initial_color(s->vk,&r->transfer,
  &r->color[color],rgba,bytes),SSX3_GPU_GL_UPLOAD);
 if(!status)status=resource_result(s,r,ssx3_vk_transfer_close(s->vk,&r->transfer),SSX3_GPU_GL_DELETE);
 if(status){resource_pending(s,r,SSX3_GPU_RESOURCE_PENDING_IMPORT);return leave(s,status);}
 r->info.content_epoch++;r->info.color_content_epoch[color]=r->info.content_epoch;
 r->color_initialized[color]=1;r->info.gpu_state_uncertain=0;
 fail(s,SSX3_GPU_GL_OK,SSX3_GPU_GL_NONE);return leave(s,SSX3_GPU_GL_OK);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_present_acquire(ssx3_gpu_gl_surface *s,ssx3_gpu_gl_resource *p,uint32_t color,struct ssx3_gpu_present_loan *out){
 enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
 ssx3_gpu_gl_resource *r=resource_find(s,p);
 if(!r)return leave(s,SSX3_GPU_GL_STALE);
 if(!out||color>1)return leave(s,SSX3_GPU_GL_ARGUMENT);
 int resuming=r->present_preparing&&r->present_loan==out;
 if(out->surface&&!resuming)return leave(s,SSX3_GPU_GL_ARGUMENT);
 if(resuming&&(out->surface!=s||out->resource!=r||out->device!=s->vk||out->image!=ssx3_vk_image_resolved(&r->color[color])||
    out->color!=color||!out->captured_slot||out->captured_slot!=s->capture_slot||!*out->captured_slot))return leave(s,SSX3_GPU_GL_STALE);
 if(s->closing||r->info.closing)return leave(s,SSX3_GPU_GL_CLOSING);
 if(s->vk->device_lost)return leave(s,native_status(s,SSX3_VK_DEVICE_LOST,SSX3_GPU_GL_DEVICE));
 if(!r->info.ready||r->info.gpu_state_uncertain)return leave(s,SSX3_GPU_GL_NOT_READY);
 if(s->batch_resource)return leave(s,SSX3_GPU_GL_BATCH_FLUSH_REQUIRED);
 if(r->loading||r->info.pending_operation||s->pending_resource)return leave(s,SSX3_GPU_GL_BUSY);
 if(resuming){if(r->info.views!=1)return leave(s,SSX3_GPU_GL_BUSY);}
 else {
  if(r->present_loan||r->info.views||s->vk->command_state!=SSX3_VK_IDLE||s->vk->submission_in_use)return leave(s,SSX3_GPU_GL_BUSY);
  if(s->capture_slot&&(s->capture_pending||s->capture_failed))return leave(s,SSX3_GPU_GL_BUSY);
  r->present_loan=out;r->info.views++;
  *out=(struct ssx3_gpu_present_loan){.surface=s,.resource=r,.device=s->vk,.image=ssx3_vk_image_resolved(&r->color[color]),
   .width=r->info.width,.height=r->info.height,.color=color,.defined=r->color_initialized[color],.captured_slot=s->capture_slot};
  r->present_preparing=s->capture_slot!=NULL;
 }
 if(r->present_preparing){
  if(s->capture_pending||s->capture_failed)return leave(s,SSX3_GPU_GL_BUSY);
  enum ssx3_vk_status v=ssx3_native_render_frame_prepare_output(*s->capture_slot,&r->color[color]);
  if(v)return leave(s,native_status(s,v,SSX3_GPU_GL_RELEASE));
  if(!ssx3_native_render_frame_version_seal(*s->capture_slot))return leave(s,SSX3_GPU_GL_BUSY);
  r->present_preparing=0;s->capture_slot=NULL;
 }
 out->ready=1;return leave(s,SSX3_GPU_GL_OK);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_present_release(struct ssx3_gpu_present_loan *loan){
 if(!loan||!loan->surface)return SSX3_GPU_GL_ARGUMENT;
 ssx3_gpu_gl_surface *s=loan->surface;enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
 ssx3_gpu_gl_resource *r=resource_find(s,loan->resource);
 if(!r||r->present_loan!=loan)return leave(s,SSX3_GPU_GL_STALE);
 if(r->present_preparing&&loan->captured_slot&&*loan->captured_slot){
  if(s->capture_slot!=loan->captured_slot)return leave(s,SSX3_GPU_GL_STALE);
  enum ssx3_vk_status v=ssx3_native_render_frame_version_close(loan->captured_slot);
  if(v)return leave(s,native_status(s,v,SSX3_GPU_GL_RELEASE));
  s->capture_slot=NULL;s->capture_pending=s->capture_count=s->capture_failed=0;
 }
 r->present_preparing=0;r->present_loan=NULL;r->info.views--;memset(loan,0,sizeof *loan);
 return leave(s,SSX3_GPU_GL_OK);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_readback(ssx3_gpu_gl_surface *s,ssx3_gpu_gl_resource *p,uint32_t color){
    enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
    wait_report_begin(s);
    ssx3_gpu_gl_resource *r=resource_find(s,p);if(!r)return leave(s,SSX3_GPU_GL_STALE);
    if(s->closing||r->info.closing)return leave(s,SSX3_GPU_GL_CLOSING);
    if(r->info.views||r->loading)return leave(s,SSX3_GPU_GL_BUSY);
    if(s->pending_resource)return leave(s,SSX3_GPU_GL_BUSY);
    if(!r->info.ready||r->info.gpu_state_uncertain)return leave(s,SSX3_GPU_GL_NOT_READY);
    if(color>1)return leave(s,SSX3_GPU_GL_ARGUMENT);
    if(!r->color_initialized[color])return leave(s,SSX3_GPU_GL_NOT_READY);
    if(r->info.depth_initialized){status=rounding_preflight(s,SSX3_GPU_GL_READBACK);if(status)return leave(s,status);}
    status=available(s);if(status)return leave(s,status);
    if(r->draw_snapshot_ready&&r->info.readback_ready&&r->info.readback_color==color&&
       r->info.readback_color_epoch==r->info.color_content_epoch[color]&&r->info.readback_depth_epoch==r->info.depth_content_epoch){
     r->draw_snapshot_ready=0;return leave(s,SSX3_GPU_GL_OK);
    }
    r->draw_snapshot_ready=0;
    if(r->info.publication_id==UINT64_MAX)return leave(s,SSX3_GPU_GL_LIMIT);
    size_t n=(size_t)r->info.width*r->info.height*4;
    r->candidate_rgba=malloc(n);r->candidate_packed=r->info.depth_initialized?malloc(n):NULL;
    if(!r->candidate_rgba||(r->info.depth_initialized&&!r->candidate_packed)){free(r->candidate_rgba);free(r->candidate_packed);r->candidate_rgba=NULL;r->candidate_packed=NULL;return leave(s,SSX3_GPU_GL_NOMEM);}
    r->pending_color=color;
    status=resource_result(s,r,ssx3_vk_images_readback(s->vk,&r->transfer,&r->color[color],r->info.depth_initialized?&r->depth:NULL,r->candidate_rgba,n,
     r->candidate_packed,r->info.depth_initialized?n:0),SSX3_GPU_GL_READBACK);
    if(!status)status=resource_result(s,r,ssx3_vk_transfer_close(s->vk,&r->transfer),SSX3_GPU_GL_DELETE);
    if(status){resource_pending(s,r,SSX3_GPU_RESOURCE_PENDING_READBACK);return leave(s,status);}
    free(r->rgba);free(r->packed);r->rgba=r->candidate_rgba;r->packed=r->candidate_packed;r->candidate_rgba=NULL;r->candidate_packed=NULL;
    r->info.publication_id++;r->info.readback_ready=1;r->info.readback_color=color;r->info.pixel_defined=1;r->info.pixel_oracle_checked=0;r->info.source_transport_completed=1;r->info.present_content_policy=SSX3_LOADING_DEFINED_CONTENT;r->info.readback_content_epoch=r->info.content_epoch;r->info.readback_color_epoch=r->info.color_content_epoch[color];r->info.readback_depth_epoch=r->info.depth_content_epoch;
    fail(s,SSX3_GPU_GL_OK,SSX3_GPU_GL_NONE);return leave(s,SSX3_GPU_GL_OK);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_copy_actual(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*p,uint32_t color,void*rgba,void*depth,size_t bytes){
 enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
 if(s->batch_resource)return leave(s,SSX3_GPU_GL_BATCH_FLUSH_REQUIRED);
 ssx3_gpu_gl_resource*r=resource_find(s,p);if(!r)return leave(s,SSX3_GPU_GL_STALE);
 size_t n=(size_t)r->info.width*r->info.height*4u;
 if(color>1||!rgba||!depth||bytes!=n||overlap(rgba,n,depth,n)||
    !destination(s,rgba,n)||!destination(s,depth,n))return leave(s,SSX3_GPU_GL_ARGUMENT);
 if(!r->info.readback_ready||r->info.readback_color!=color||!r->rgba||!r->packed||
    r->info.gpu_state_uncertain||r->info.pending_operation)return leave(s,SSX3_GPU_GL_NOT_READY);
 memcpy(rgba,r->rgba,n);memcpy(depth,r->packed,n);return leave(s,SSX3_GPU_GL_OK);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_retain(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*p,struct ssx3_gpu_gl_resource_view*out){
 enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
 if(s->batch_resource)return leave(s,SSX3_GPU_GL_BATCH_FLUSH_REQUIRED);
 ssx3_gpu_gl_resource*r=resource_find(s,p);if(!r)return leave(s,SSX3_GPU_GL_STALE);
 if(s->closing||r->info.closing)return leave(s,SSX3_GPU_GL_CLOSING);
 if(!r->info.ready)return leave(s,SSX3_GPU_GL_NOT_READY);
 if(!destination(s,out,sizeof*out))return leave(s,SSX3_GPU_GL_DESTINATION);
 struct ssx3_gpu_gl_resource_view zero={0};if(memcmp(out,&zero,sizeof zero))return leave(s,SSX3_GPU_GL_ARGUMENT);
 unsigned i=0;while(i<SSX3_GPU_GL_SURFACE_VIEWS&&r->readers[i].slot)i++;
 if(i==SSX3_GPU_GL_SURFACE_VIEWS||r->next_lease==UINT64_MAX)return leave(s,SSX3_GPU_GL_LIMIT);
 struct resource_reader*v=&r->readers[i];v->slot=out;v->exact=(struct ssx3_gpu_gl_resource_view){
 .owner_generation=s->generation,.resource_generation=r->info.resource_generation,.publication_id=r->info.publication_id,.lease_id=r->next_lease++,
 .width=r->info.width,.height=r->info.height,.readback_ready=r->info.readback_ready,.color_index=r->info.readback_color,
 .rgba_bytes=(size_t)r->info.width*r->info.height*4,.depth_stencil_bytes=r->packed?(size_t)r->info.width*r->info.height*4:0,.row_stride=(size_t)r->info.width*4,.content_epoch=r->info.readback_content_epoch,.color_content_epoch=r->info.readback_color_epoch,.depth_content_epoch=r->info.readback_depth_epoch,.pixel_defined=r->info.pixel_defined,.pixel_oracle_checked=r->info.pixel_oracle_checked,.source_transport_completed=r->info.source_transport_completed,.present_content_policy=r->info.present_content_policy};
 *out=v->exact;r->info.views++;return leave(s,SSX3_GPU_GL_OK);
}
static const struct resource_reader*resource_reader(ssx3_gpu_gl_resource*r,const struct ssx3_gpu_gl_resource_view*p){
 for(unsigned i=0;i<SSX3_GPU_GL_SURFACE_VIEWS;i++){if(r->readers[i].slot==p&&!memcmp(p,&r->readers[i].exact,sizeof*p))return &r->readers[i];}return NULL;
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_copy(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*p,
 const struct ssx3_gpu_gl_resource_view*v,unsigned plane,size_t offset,void*out,size_t bytes,size_t*copied){
 enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
 if(s->batch_resource)return leave(s,SSX3_GPU_GL_BATCH_FLUSH_REQUIRED);
 if(!copied||!destination(s,copied,sizeof*copied))return leave(s,SSX3_GPU_GL_DESTINATION);
 *copied=0;
 ssx3_gpu_gl_resource*r=resource_find(s,p);if(!r||!v||!resource_reader(r,v))return leave(s,SSX3_GPU_GL_STALE);
 if(!v->readback_ready||!v->pixel_defined||v->transport_only)return leave(s,SSX3_GPU_GL_NOT_READY);
 if(plane!=SSX3_GPU_GL_RESOURCE_COLOR&&plane!=SSX3_GPU_GL_RESOURCE_DEPTH_STENCIL)return leave(s,SSX3_GPU_GL_PROFILE);
 size_t n=plane==SSX3_GPU_GL_RESOURCE_COLOR?v->rgba_bytes:v->depth_stencil_bytes;
 if(plane==SSX3_GPU_GL_RESOURCE_DEPTH_STENCIL&&!r->packed)return leave(s,SSX3_GPU_GL_NOT_READY);
 if(offset>n||bytes>n-offset)return leave(s,SSX3_GPU_GL_LIMIT);
 if(!destination(s,out,bytes))return leave(s,SSX3_GPU_GL_DESTINATION);
 if(bytes)memcpy(out,(plane==SSX3_GPU_GL_RESOURCE_COLOR?r->rgba:r->packed)+offset,bytes);
 *copied=bytes;return leave(s,SSX3_GPU_GL_OK);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_release(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*p,struct ssx3_gpu_gl_resource_view*out){
 enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
 ssx3_gpu_gl_resource*r=resource_find(s,p);if(!r||!out)return leave(s,SSX3_GPU_GL_STALE);
 const struct resource_reader*v=resource_reader(r,out);if(!v)return leave(s,SSX3_GPU_GL_STALE);
 memset((void*)v,0,sizeof*v);memset(out,0,sizeof*out);r->info.views--;return leave(s,SSX3_GPU_GL_OK);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_destroy(ssx3_gpu_gl_surface *s,ssx3_gpu_gl_resource **owner){
    enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
 if(s->batch_resource)return leave(s,SSX3_GPU_GL_BATCH_FLUSH_REQUIRED);
    wait_report_begin(s);
    ssx3_gpu_gl_resource *r=owner?resource_find(s,*owner):NULL;
    if(!r||r->slot!=owner)return leave(s,SSX3_GPU_GL_STALE);
    if(r->info.views||r->native_image_holds||r->loading||s->pending_resource)return leave(s,SSX3_GPU_GL_BUSY);
    if(s->vk->command_state!=SSX3_VK_IDLE&&!s->vk->device_lost)return leave(s,SSX3_GPU_GL_BUSY);
    r->info.closing=1;r->info.ready=0;
    status=resource_result(s,r,ssx3_vk_transfer_close(s->vk,&r->transfer),SSX3_GPU_GL_DELETE);if(status)return leave(s,status);
    status=resource_result(s,r,ssx3_vk_image_close(s->vk,&r->depth),SSX3_GPU_GL_DELETE);if(status)return leave(s,status);
    for(unsigned i=2;i>0;i--){status=resource_result(s,r,ssx3_vk_image_close(s->vk,&r->color[i-1]),SSX3_GPU_GL_DELETE);if(status)return leave(s,status);}
    ssx3_gpu_gl_resource **at=&s->resources;while(*at!=r)at=&(*at)->next;*at=r->next;s->resource_count--;
    free(r->rgba);free(r->packed);free(r->candidate_rgba);free(r->candidate_packed);free(r);*owner=NULL;
    return leave(s,SSX3_GPU_GL_OK);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_viewport(ssx3_gpu_gl_surface *s,
    ssx3_gpu_gl_resource *p,const struct ssx3_gpu_gl_viewport_request *q,struct ssx3_gpu_gl_viewport_receipt *out){
    enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
    wait_report_begin(s);
    ssx3_gpu_gl_resource *r=resource_find(s,p);if(!r)return leave(s,SSX3_GPU_GL_STALE);
    if(s->closing||r->info.closing)return leave(s,SSX3_GPU_GL_CLOSING);
    if(r->info.views||r->native_image_holds||r->loading||s->pending_resource)return leave(s,SSX3_GPU_GL_BUSY);
    if(!r->info.ready||r->info.gpu_state_uncertain)return leave(s,SSX3_GPU_GL_NOT_READY);
    if(!q||!destination(s,out,sizeof *out))return leave(s,SSX3_GPU_GL_ARGUMENT);
    if(q->x||q->y||q->width!=640||q->height!=480||q->min_depth_bits||q->max_depth_bits!=0x3f800000u||
       !r->info.width||!r->info.height||!r->color[0].image||!r->depth.image)return leave(s,SSX3_GPU_GL_PROFILE);
    status=available(s);if(status)return leave(s,status);
    r->pending_viewport=*q;
    struct ssx3_gpu_gl_viewport_receipt v={0};v.owner_generation=s->generation;v.resource_generation=r->info.resource_generation;
    v.color_generation=r->info.color_generation[0];v.depth_generation=r->info.depth_generation;v.resource_associated=1;
    VkViewport viewport={0,0,(float)r->info.width,(float)r->info.height,0,1};VkRect2D scissor={{0,0},{r->info.width,r->info.height}};
    struct ssx3_vk_viewport_effects e={0};uint64_t before_attempt=s->vk->attempted;
    status=resource_result(s,r,ssx3_vk_viewport_record(s->vk,&viewport,&scissor,&e),SSX3_GPU_GL_GEOMETRY);
    if(e.attempted)v.effects|=SSX3_GPU_VIEWPORT_ATTEMPTED;
    if(e.recorded){v.effects|=SSX3_GPU_VIEWPORT_SET|SSX3_GPU_VIEWPORT_DEPTH_SET|SSX3_GPU_VIEWPORT_RECORDED;v.command_recorded=1;
        v.viewport[0]=(int)e.viewport.x;v.viewport[1]=(int)e.viewport.y;v.viewport[2]=(int)e.viewport.width;v.viewport[3]=(int)e.viewport.height;
        v.depth_range[0]=e.viewport.minDepth;v.depth_range[1]=e.viewport.maxDepth;}
    if(e.submitted){v.effects|=SSX3_GPU_VIEWPORT_SUBMITTED;v.queue_submitted=1;}
    if(e.fence_completed){v.effects|=SSX3_GPU_VIEWPORT_COMPLETED;v.fence_completed=1;v.vk_result=VK_SUCCESS;v.has_vk_result=1;}
    else if(status){v.vk_result=s->error.vk_result;v.has_vk_result=s->error.has_vk_result;}
    if(status&&s->vk->command_state!=SSX3_VK_IDLE){resource_pending(s,r,SSX3_GPU_RESOURCE_PENDING_VIEWPORT);r->info.pending_submission=e.submitted?e.submission:0;
        r->info.pending_attempt=s->vk->attempted!=before_attempt?s->vk->attempted:0;}
    if(!status&&(!v.command_recorded||!v.queue_submitted||!v.fence_completed))status=fail(s,SSX3_GPU_GL_NOT_READY,SSX3_GPU_GL_WAIT);
    if(!status){v.complete=1;fail(s,SSX3_GPU_GL_OK,SSX3_GPU_GL_NONE);}
    *out=v;return leave(s,status);
}


static enum ssx3_gpu_gl_status loading_policy_error(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*r,
 enum ssx3_gpu_gl_status status,const char*predicate,uint64_t actual,uint64_t required){
 fail(s,status,SSX3_GPU_GL_GEOMETRY);
 snprintf(s->error.detail,sizeof s->error.detail,"predicate=%s actual=%llu required=%llu token=%llu opcode=%u",predicate,(unsigned long long)actual,(unsigned long long)required,(unsigned long long)(r?r->loading_token:0),r?(unsigned)r->loading_request.opcode:0);
 if(r)resource_error(s,r,status);return status;
}
/* Frozen MW1 loading owner. SOURCE authenticated/sealed the request already;
 * this creator-side path never calls SOURCE TLS/current-PC predicates. */
static int loading_registration(ssx3_gpu_gl_resource*r,const struct ssx3_loading_registration*g,unsigned ordinary){
 return g&&r->loading==g&&g->owner&&g->original_slot==g&&g->generation&&
  g->resource_generation==r->info.resource_generation&&(!ordinary||(g->native_current&&g->native_current(g->opaque,g)));
}
static void loading_content(ssx3_gpu_gl_resource*r,struct ssx3_loading_content*out){
 memset(out,0,sizeof*out);out->resource_generation=r->info.resource_generation;memcpy(out->color_generation,r->info.color_generation,sizeof out->color_generation);out->depth_generation=r->info.depth_generation;
 out->content_epoch=r->info.content_epoch;memcpy(out->color_epoch,r->info.color_content_epoch,sizeof out->color_epoch);out->depth_epoch=r->info.depth_content_epoch;out->clear_generation=r->info.clear_generation;out->draw_generation=r->info.draw_generation;
 out->color_initialized[0]=r->color_initialized[0];out->color_initialized[1]=r->color_initialized[1];out->depth_initialized=r->info.depth_initialized;out->uncertain=r->info.gpu_state_uncertain;
}
static int loading_expected(ssx3_gpu_gl_resource*r,const struct ssx3_loading_content*q,
 const char**predicate,uint64_t*actual,uint64_t*required){
 struct ssx3_loading_content v;loading_content(r,&v);
#define EXPECT(field) do{if(q->field!=v.field){*predicate=#field;*actual=v.field;*required=q->field;return 0;}}while(0)
 EXPECT(resource_generation);EXPECT(color_generation[0]);EXPECT(color_generation[1]);EXPECT(depth_generation);
 EXPECT(content_epoch);EXPECT(color_epoch[0]);EXPECT(color_epoch[1]);EXPECT(depth_epoch);EXPECT(clear_generation);EXPECT(draw_generation);
 EXPECT(color_initialized[0]);EXPECT(color_initialized[1]);EXPECT(depth_initialized);EXPECT(uncertain);
#undef EXPECT
 return 1;
}
static void loading_effect(ssx3_gpu_gl_resource*r,const struct ssx3_loading_native_receipt*e){
 r->loading_receipt.effects|=e->effects;r->loading_receipt.native_attempt=e->native_attempt;r->loading_receipt.native_submission=e->native_submission;
 r->loading_receipt.native_result=e->native_result;r->loading_receipt.has_native_result=e->has_native_result;
 r->loading_receipt.primitive=e->primitive;r->loading_receipt.vertex_count=e->vertex_count;r->loading_receipt.source_texture_id=e->source_texture_id;
 r->loading_receipt.actual_color_format=e->actual_color_format;r->loading_receipt.actual_depth_format=e->actual_depth_format;r->loading_receipt.logical_depth_bits=e->logical_depth_bits;
 r->loading_receipt.sub_pixel_precision_bits=e->sub_pixel_precision_bits;r->loading_receipt.sub_texel_precision_bits=e->sub_texel_precision_bits;
}
static enum ssx3_gpu_gl_status loading_status(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*r,enum ssx3_vk_status v,enum ssx3_gpu_gl_stage stage){
 enum ssx3_gpu_gl_status status=resource_result(s,r,v,stage);
 if(status){r->loading_resumable=v==SSX3_VK_TIMEOUT&&s->vk->command_state==SSX3_VK_PENDING;r->info.pending_operation=SSX3_GPU_RESOURCE_PENDING_LOADING;r->info.pending_attempt=s->vk->submission_in_use?s->vk->attempted:0;r->info.pending_submission=s->vk->command_state==SSX3_VK_PENDING?s->vk->submitted:0;s->pending_resource=r;
  r->loading_receipt.native_result=s->error.vk_result;r->loading_receipt.has_native_result=s->error.has_vk_result;
  /* error is the preserved first native cause. The current actual wait may
   * instead be LOSS after an earlier TIMEOUT; keep its scalar truthful. */
  unsigned exact_wait=(r->transfer.submitted&&r->transfer.attempt==s->vk->attempted&&r->transfer.submission==s->vk->submitted)||
   ((r->loading_receipt.effects&SSX3_LOADING_SUBMITTED)&&r->loading_receipt.native_attempt==s->vk->attempted&&r->loading_receipt.native_submission==s->vk->submitted);
  if(exact_wait&&s->vk->has_retirement_result&&((v==SSX3_VK_TIMEOUT&&s->vk->retirement_result==VK_TIMEOUT)||(v==SSX3_VK_DEVICE_LOST&&s->vk->retirement_result==VK_ERROR_DEVICE_LOST))){r->loading_receipt.native_result=(int32_t)s->vk->retirement_result;r->loading_receipt.has_native_result=1;}
 }
 return status;
}
static enum ssx3_gpu_gl_status loading_cleanup(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*r){
 if(r->info.views)return SSX3_GPU_GL_BUSY;
 enum ssx3_vk_status v=ssx3_vk_loading_ui_close(s->vk,&r->loading_ui);if(v)return resource_result(s,r,v,SSX3_GPU_GL_DELETE);
 v=ssx3_vk_transfer_close(s->vk,&r->transfer);if(v)return resource_result(s,r,v,SSX3_GPU_GL_DELETE);
 if(r->info.pending_operation==SSX3_GPU_RESOURCE_PENDING_LOADING&&s->vk->command_state!=SSX3_VK_IDLE){
  if(s->vk->submission_in_use&&r->loading_receipt.native_attempt!=s->vk->attempted)return SSX3_GPU_GL_BUSY;
  v=ssx3_vk_retire_for_cleanup(s->vk);if(v)return resource_result(s,r,v,SSX3_GPU_GL_WAIT);
  if(!s->vk->device_lost){v=ssx3_vk_command_discard(s->vk);if(v)return resource_result(s,r,v,SSX3_GPU_GL_DELETE);}
 }
 free(r->candidate_rgba);free(r->candidate_packed);r->candidate_rgba=r->candidate_packed=NULL;
 /* Disposal never retroactively commits or restores content knownness. */
 r->loading_token=0;r->loading_complete=r->loading_resumable=0;r->info.pending_operation=0;r->info.pending_attempt=r->info.pending_submission=0;if(s->pending_resource==r)s->pending_resource=NULL;
 memset(&r->loading_request,0,sizeof r->loading_request);memset(&r->loading_receipt,0,sizeof r->loading_receipt);resource_counts(r);return SSX3_GPU_GL_OK;
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_loading_bind(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*p,const struct ssx3_loading_registration*g){
 enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
 if(s->batch_resource)return leave(s,SSX3_GPU_GL_BATCH_FLUSH_REQUIRED);ssx3_gpu_gl_resource*r=resource_find(s,p);
 if(!r||!g||g->original_slot!=g||!g->owner||!g->generation||g->resource_generation!=r->info.resource_generation||!g->native_current||!g->native_current(g->opaque,g))return leave(s,SSX3_GPU_GL_STALE);
 if(s->closing||r->info.closing||!r->info.ready)return leave(s,SSX3_GPU_GL_NOT_READY);
 if(r->loading||r->info.views||s->pending_resource)return leave(s,SSX3_GPU_GL_BUSY);
 status=available(s);if(status)return leave(s,status);r->loading=g;return leave(s,SSX3_GPU_GL_OK);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_loading_unbind(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*p,const struct ssx3_loading_registration*g){
 enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
 if(s->batch_resource)return leave(s,SSX3_GPU_GL_BATCH_FLUSH_REQUIRED);ssx3_gpu_gl_resource*r=resource_find(s,p);
 if(!r||!loading_registration(r,g,0))return leave(s,SSX3_GPU_GL_STALE);
 if(r->loading_token||r->info.views)return leave(s,SSX3_GPU_GL_BUSY);
 status=loading_cleanup(s,r);if(status)return leave(s,status);r->loading=NULL;return leave(s,SSX3_GPU_GL_OK);
}
static enum ssx3_gpu_gl_status loading_transport(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*r,unsigned resume){
 const SourceOpcodeFrameRequest*q=&r->loading_request;uint32_t color=q->color_index;size_t n=(size_t)r->info.width*r->info.height*4;enum ssx3_vk_status v;
 unsigned undefined=q->present_content_policy==SSX3_LOADING_FIRST_UNDEFINED_CONTENT;
 if(!resume){
  if(q->present_content_policy!=SSX3_LOADING_DEFINED_CONTENT&&!undefined)return SSX3_GPU_GL_PROFILE;
  if(undefined){if(q->frame_epoch!=1||!q->source_bank_history_generation||r->info.content_epoch||r->info.color_content_epoch[color]||r->info.depth_content_epoch||r->info.clear_generation||r->info.draw_generation||r->color_initialized[color]||r->info.depth_initialized||r->info.gpu_state_uncertain)return SSX3_GPU_GL_PROFILE;}
  else if(!r->color_initialized[color]||!r->info.depth_initialized||r->info.gpu_state_uncertain||!r->info.clear_generation)return SSX3_GPU_GL_NOT_READY;
  if(r->info.publication_id==UINT64_MAX)return SSX3_GPU_GL_LIMIT;
  r->candidate_rgba=malloc(n);if(!undefined)r->candidate_packed=malloc(n);
  if(!r->candidate_rgba||(!undefined&&!r->candidate_packed))return SSX3_GPU_GL_NOMEM;
 }
 if(undefined)v=ssx3_vk_image_transport_undefined_rgba(s->vk,&r->transfer,&r->color[color],r->candidate_rgba,n);
 else if(resume)v=ssx3_vk_images_readback_finish(s->vk,&r->transfer,&r->color[color],&r->depth,r->candidate_rgba,n,r->candidate_packed,n);
 else v=ssx3_vk_images_readback(s->vk,&r->transfer,&r->color[color],&r->depth,r->candidate_rgba,n,r->candidate_packed,n);
 enum ssx3_gpu_gl_status status=loading_status(s,r,v,SSX3_GPU_GL_READBACK);
 if(status){if(r->transfer.submitted||s->vk->device_lost)r->info.gpu_state_uncertain=1;return status;}
 r->loading_receipt.effects|=SSX3_LOADING_SOURCE_TRANSFER_COMPLETED|SSX3_LOADING_FENCE_COMPLETED|SSX3_LOADING_RECORDED|SSX3_LOADING_SUBMITTED;
 r->loading_receipt.native_attempt=r->transfer.attempt;r->loading_receipt.native_submission=r->transfer.submission;r->loading_receipt.has_native_result=1;r->loading_receipt.native_result=VK_SUCCESS;
 v=ssx3_vk_transfer_close(s->vk,&r->transfer);status=loading_status(s,r,v,SSX3_GPU_GL_DELETE);if(status)return status;
 free(r->rgba);free(r->packed);r->rgba=r->candidate_rgba;r->packed=r->candidate_packed;r->candidate_rgba=r->candidate_packed=NULL;
 r->info.gpu_state_uncertain=0;r->info.publication_id++;r->info.readback_ready=!undefined;r->info.readback_color=color;r->info.pixel_defined=!undefined;r->info.pixel_oracle_checked=0;r->info.source_transport_completed=1;r->info.present_content_policy=q->present_content_policy;
 r->info.readback_content_epoch=r->info.content_epoch;r->info.readback_color_epoch=r->info.color_content_epoch[color];r->info.readback_depth_epoch=r->info.depth_content_epoch;
 r->loading_receipt.readback_publication=r->info.publication_id;r->loading_receipt.readback_content_epoch=r->info.content_epoch;r->loading_receipt.readback_color_epoch=r->info.color_content_epoch[color];r->loading_receipt.readback_depth_epoch=r->info.depth_content_epoch;
 r->loading_receipt.pixel_defined=!undefined;r->loading_receipt.pixel_oracle_checked=0;r->loading_receipt.source_transport_completed=1;r->loading_receipt.present_content_policy=q->present_content_policy;
 return SSX3_GPU_GL_OK;
}

static enum ssx3_gpu_gl_status loading_run(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*r,const struct ssx3_loading_material_view m[2],unsigned resume){
 const SourceOpcodeFrameRequest*q=&r->loading_request;uint32_t color=q->color_index;
 enum ssx3_vk_status v=SSX3_VK_OK;enum ssx3_gpu_gl_status status=SSX3_GPU_GL_OK;
 if(q->opcode==SSX3_LOADING_PRESENT_PREVIOUS)status=loading_transport(s,r,resume);
 else if(q->opcode==SSX3_LOADING_CLEAR_TAIL){
  unsigned char rgba[4]={(unsigned char)(q->data.clear.argb>>16),(unsigned char)(q->data.clear.argb>>8),(unsigned char)q->data.clear.argb,(unsigned char)(q->data.clear.argb>>24)};
  if(!resume){
   if((q->data.clear.flags!=3&&q->data.clear.flags!=0xf3)||q->data.clear.depth_bits!=0x3f800000u||q->data.clear.stencil)return SSX3_GPU_GL_PROFILE;
   if(q->data.clear.flags==3&&(!r->color_initialized[color]||!native_image_layout_known(&r->color[color])||r->color[color].layout==VK_IMAGE_LAYOUT_UNDEFINED))return SSX3_GPU_GL_NOT_READY;
   if(r->info.content_epoch==UINT64_MAX||r->info.clear_generation==UINT64_MAX)return SSX3_GPU_GL_LIMIT;
   /* Target facts change only after actual target work may have submitted. */
  }
  v=ssx3_vk_images_clear_selected(s->vk,&r->transfer,&r->color[color],&r->depth,q->data.clear.flags,rgba,1.0,0);
  status=loading_status(s,r,v,SSX3_GPU_GL_CLEAR);
  if(status&&(r->transfer.submitted||s->vk->submission_in_use||s->vk->device_lost)){r->info.readback_ready=0;r->info.gpu_state_uncertain=1;r->info.depth_initialized=0;if(q->data.clear.flags&0xf0)r->color_initialized[color]=0;}
  if(!status){
   r->loading_receipt.effects|=SSX3_LOADING_RECORDED|SSX3_LOADING_SUBMITTED|SSX3_LOADING_FENCE_COMPLETED;
   r->loading_receipt.native_attempt=r->transfer.attempt;r->loading_receipt.native_submission=r->transfer.submission;
   r->loading_receipt.has_native_result=1;r->loading_receipt.native_result=VK_SUCCESS;
   v=ssx3_vk_transfer_close(s->vk,&r->transfer);status=loading_status(s,r,v,SSX3_GPU_GL_DELETE);
   if(!status){r->info.readback_ready=0;r->info.content_epoch++;r->info.clear_generation++;r->info.depth_content_epoch=r->info.content_epoch;r->info.depth_initialized=1;
    if(q->data.clear.flags&0xf0){r->info.color_content_epoch[color]=r->info.content_epoch;r->color_initialized[color]=1;}
    r->info.gpu_state_uncertain=!native_resource_layout_known(r);r->loading_receipt.effects|=SSX3_LOADING_CONTENT_COMMITTED;}
  }
 }else if(q->opcode==SSX3_LOADING_DRAW_PREVIOUS||q->opcode==SSX3_LOADING_DRAW_CURRENT){
  struct ssx3_loading_native_receipt e={0};
  if(!resume){
   if(!r->color_initialized[color]||!r->info.depth_initialized||r->info.gpu_state_uncertain)return SSX3_GPU_GL_NOT_READY;
   if(r->info.content_epoch==UINT64_MAX||r->info.draw_generation==UINT64_MAX)return SSX3_GPU_GL_LIMIT;
   v=ssx3_vk_loading_ui_open(s->vk,&r->loading_ui,m);status=loading_status(s,r,v,SSX3_GPU_GL_DRAW);if(status)return status;
   struct ssx3_vk_loading_target target={&r->color[color],&r->depth,r->info.resource_generation,r->info.color_generation[color],r->info.depth_generation,r->info.width,r->info.height};
   /* UI preflights/texture preparation cannot fabricate target mutation. */
   v=ssx3_vk_loading_ui_draw(s->vk,r->loading_ui,&target,&q->data.draw,&e);
  }else v=ssx3_vk_loading_ui_resume(s->vk,r->loading_ui,&e);
  loading_effect(r,&e);status=loading_status(s,r,v,SSX3_GPU_GL_DRAW);
  if(status&&((e.effects&SSX3_LOADING_SUBMITTED)||(e.native_attempt&&s->vk->submission_in_use)||s->vk->device_lost)){r->info.readback_ready=0;r->info.gpu_state_uncertain=1;r->color_initialized[color]=0;r->info.depth_initialized=0;}
  if(!status){r->info.readback_ready=0;r->info.content_epoch++;r->info.draw_generation++;r->info.color_content_epoch[color]=r->info.depth_content_epoch=r->info.content_epoch;r->color_initialized[color]=1;r->info.depth_initialized=1;r->info.gpu_state_uncertain=0;r->loading_receipt.effects|=SSX3_LOADING_CONTENT_COMMITTED;}
 }else if(q->opcode==SSX3_LOADING_VIEWPORT_BEGIN||q->opcode==SSX3_LOADING_VIEWPORT_TAIL){
  if(!resume){
   static const uint32_t required[6]={0,0,640,480,0,0x3f800000u};if(memcmp(q->data.viewport,required,sizeof required))return SSX3_GPU_GL_PROFILE;
   VkViewport viewport={0,0,(float)r->info.width,(float)r->info.height,0,1};VkRect2D scissor={{0,0},{r->info.width,r->info.height}};struct ssx3_vk_viewport_effects e={0};uint64_t before=s->vk->attempted;
   v=ssx3_vk_viewport_record(s->vk,&viewport,&scissor,&e);
   if(e.recorded)r->loading_receipt.effects|=SSX3_LOADING_RECORDED;
   if(e.submitted){r->loading_receipt.effects|=SSX3_LOADING_SUBMITTED;r->loading_receipt.native_submission=e.submission;}
   if(e.fence_completed)r->loading_receipt.effects|=SSX3_LOADING_FENCE_COMPLETED;
   if(s->vk->attempted!=before)r->loading_receipt.native_attempt=s->vk->attempted;
  }else{
   if(!(r->loading_receipt.effects&SSX3_LOADING_SUBMITTED)||r->loading_receipt.native_attempt!=s->vk->attempted||r->loading_receipt.native_submission!=s->vk->submitted)return SSX3_GPU_GL_STALE;
   v=ssx3_vk_command_wait(s->vk,SSX3_VK_WAIT_NS);if(!v)r->loading_receipt.effects|=SSX3_LOADING_FENCE_COMPLETED;
  }
  status=loading_status(s,r,v,SSX3_GPU_GL_GEOMETRY);
  if(!status){r->loading_receipt.has_native_result=1;r->loading_receipt.native_result=VK_SUCCESS;}
 }else{
  unsigned index;
  switch(q->opcode){
   case SSX3_LOADING_COLOR_FACTOR:index=0;break;
   case SSX3_LOADING_POST_STATE_A:if(q->data.state_value>255)return SSX3_GPU_GL_PROFILE;index=1;break;
   case SSX3_LOADING_POST_STATE_B:if(q->data.state_value>255)return SSX3_GPU_GL_PROFILE;index=2;break;
   case SSX3_LOADING_PRESENT_MODE_BEGIN:if(q->data.state_value!=0x10)return SSX3_GPU_GL_PROFILE;index=3;break;
   case SSX3_LOADING_PRESENT_MODE_END:if(q->data.state_value!=0x11)return SSX3_GPU_GL_PROFILE;index=4;break;
   default:return SSX3_GPU_GL_PROFILE;
  }
  r->loading_state[index]=q->data.state_value;r->loading_receipt.effects|=SSX3_LOADING_CPU_STORED;
 }
 if(status)return status;
 r->loading_complete=1;r->loading_resumable=0;r->info.pending_operation=0;r->info.pending_attempt=r->info.pending_submission=0;if(s->pending_resource==r)s->pending_resource=NULL;
 if(q->opcode==SSX3_LOADING_CLEAR_TAIL||q->opcode==SSX3_LOADING_DRAW_PREVIOUS||q->opcode==SSX3_LOADING_DRAW_CURRENT){r->loading_receipt.pixel_defined=r->color_initialized[color]&&r->info.depth_initialized;r->loading_receipt.pixel_oracle_checked=0;}
 r->loading_receipt.complete=1;loading_content(r,&r->loading_receipt.after);resource_counts(r);fail(s,SSX3_GPU_GL_OK,SSX3_GPU_GL_NONE);return SSX3_GPU_GL_OK;
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_loading_opcode(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*p,const struct ssx3_loading_registration*g,uint64_t token,const SourceOpcodeFrameRequest*q,const struct ssx3_loading_material_view m[2],struct ssx3_loading_native_receipt*out){
 enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
 if(s->batch_resource)return leave(s,SSX3_GPU_GL_BATCH_FLUSH_REQUIRED);wait_report_begin(s);ssx3_gpu_gl_resource*r=resource_find(s,p);
 if(!r||!loading_registration(r,g,1))return leave(s,SSX3_GPU_GL_STALE);
 #define LOADING_REQUIRE(test,label,actual,required) do{if(!(test))return leave(s,loading_policy_error(s,r,SSX3_GPU_GL_PROFILE,label,(uint64_t)(actual),(uint64_t)(required)));}while(0)
 fail(s,SSX3_GPU_GL_OK,SSX3_GPU_GL_NONE);
 LOADING_REQUIRE(token,"token_nonzero",token,1);
 LOADING_REQUIRE(q,"request_nonnull",q!=NULL,1);
 LOADING_REQUIRE(out&&destination(s,out,sizeof*out),"output_disjoint",out&&destination(s,out,sizeof*out),1);
 LOADING_REQUIRE(q->version==1,"version",q->version,1);
 LOADING_REQUIRE(q->profile==SSX3_LOADING_UI_LITERAL_V1,"profile",q->profile,SSX3_LOADING_UI_LITERAL_V1);
 LOADING_REQUIRE(q->frame_epoch,"frame_epoch_nonzero",q->frame_epoch,1);
 LOADING_REQUIRE(q->color_index<=1,"color_index_max",q->color_index,1);
 LOADING_REQUIRE(q->source.sequence,"actual_source_sequence_nonzero",q->source.sequence,1);
#undef LOADING_REQUIRE
 if(r->loading_token||r->info.views||s->pending_resource)return leave(s,SSX3_GPU_GL_BUSY);
 ssx3_graphics_job_request job={.schema=1,.operation=SSX3_GRAPHICS_SERVICE_SOURCE_OPCODE_FRAME,.correlation=token,.parent_generation=g->factory_generation,.resource_generation=g->resource_generation};
 job.arguments[0]=1;job.arguments[1]=(uint32_t)token;job.arguments[2]=(uint32_t)(token>>32);job.arguments[3]=(uint32_t)q->opcode;job.arguments[4]=q->color_index;
 const SourceOpcodeFrameRequest*sealed=NULL;struct ssx3_loading_material_view actual_materials[2];
 if(!g->resolve)return leave(s,loading_policy_error(s,r,SSX3_GPU_GL_STALE,"resolve_callback_present",0,1));
 enum ssx3_loading_registry_code resolved=g->resolve(g->opaque,g,token,&job,&sealed,actual_materials);
 if(resolved!=SSX3_LOADING_REGISTRY_OK)return leave(s,loading_policy_error(s,r,SSX3_GPU_GL_STALE,"prepared_token_registry_code",resolved,SSX3_LOADING_REGISTRY_OK));
 if(sealed!=q)return leave(s,loading_policy_error(s,r,SSX3_GPU_GL_STALE,"request_original_slot",sealed==q,1));
 const char*predicate=NULL;uint64_t actual=0,required=0;
 if(!loading_expected(r,&q->expected,&predicate,&actual,&required))return leave(s,loading_policy_error(s,r,SSX3_GPU_GL_STALE,predicate,actual,required));
 if(q->opcode!=SSX3_LOADING_PRESENT_PREVIOUS&&q->present_content_policy!=SSX3_LOADING_NOT_PRESENT)return leave(s,SSX3_GPU_GL_PROFILE);
 status=available(s);if(status)return leave(s,status);
 r->loading_token=token;r->loading_request=*q;r->loading_complete=r->loading_resumable=0;memset(&r->loading_receipt,0,sizeof r->loading_receipt);
 r->loading_receipt.child_generation=g->generation;r->loading_receipt.frame_epoch=q->frame_epoch;r->loading_receipt.token=token;r->loading_receipt.source_sequence=q->source.sequence;r->loading_receipt.service_generation=g->service_generation;r->loading_receipt.factory_generation=g->factory_generation;r->loading_receipt.opcode=q->opcode;r->loading_receipt.color_index=q->color_index;r->loading_receipt.source_bank=q->source.bank;
 loading_content(r,&r->loading_receipt.before);r->loading_receipt.after=r->loading_receipt.before;
 (void)m;status=loading_run(s,r,actual_materials,0);
 if(status&&s->error.status==SSX3_GPU_GL_OK)loading_policy_error(s,r,status,"opcode_profile_preflight",(uint64_t)status,SSX3_GPU_GL_OK);
 loading_content(r,&r->loading_receipt.after);*out=r->loading_receipt;return leave(s,status);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_loading_resume(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*p,const struct ssx3_loading_registration*g,uint64_t token,struct ssx3_loading_native_receipt*out){
 enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
 if(s->batch_resource)return leave(s,SSX3_GPU_GL_BATCH_FLUSH_REQUIRED);wait_report_begin(s);ssx3_gpu_gl_resource*r=resource_find(s,p);
 if(!r||!loading_registration(r,g,1)||!token||r->loading_token!=token)return leave(s,SSX3_GPU_GL_STALE);
 if(!out||!destination(s,out,sizeof*out))return leave(s,SSX3_GPU_GL_DESTINATION);
 if(r->loading_complete){*out=r->loading_receipt;return leave(s,SSX3_GPU_GL_OK);}
 if(!r->loading_resumable)return leave(s,SSX3_GPU_GL_NOT_READY);
 status=loading_run(s,r,NULL,1);loading_content(r,&r->loading_receipt.after);*out=r->loading_receipt;return leave(s,status);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_loading_discard(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*p,const struct ssx3_loading_registration*g,uint64_t token){
 enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
 if(s->batch_resource)return leave(s,SSX3_GPU_GL_BATCH_FLUSH_REQUIRED);wait_report_begin(s);ssx3_gpu_gl_resource*r=resource_find(s,p);
 if(!r||!loading_registration(r,g,0)||!token)return leave(s,SSX3_GPU_GL_STALE);
 if(!r->loading_token)return leave(s,SSX3_GPU_GL_OK);
 if(r->loading_token!=token)return leave(s,SSX3_GPU_GL_STALE);
 status=loading_cleanup(s,r);return leave(s,status);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_loading_transport_retain(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*p,const struct ssx3_loading_registration*g,uint64_t token,struct ssx3_gpu_gl_resource_view*out){
 enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
 if(s->batch_resource)return leave(s,SSX3_GPU_GL_BATCH_FLUSH_REQUIRED);ssx3_gpu_gl_resource*r=resource_find(s,p);
 if(!r||!loading_registration(r,g,1)||r->loading_token!=token||!token)return leave(s,SSX3_GPU_GL_STALE);
 if(!r->loading_complete||r->loading_request.opcode!=SSX3_LOADING_PRESENT_PREVIOUS||!r->info.source_transport_completed||!r->rgba)return leave(s,SSX3_GPU_GL_NOT_READY);
 if(!out||!destination(s,out,sizeof*out))return leave(s,SSX3_GPU_GL_DESTINATION);
 struct ssx3_gpu_gl_resource_view zero={0};if(memcmp(out,&zero,sizeof zero))return leave(s,SSX3_GPU_GL_ARGUMENT);
 unsigned i=0;while(i<SSX3_GPU_GL_SURFACE_VIEWS&&r->readers[i].slot)i++;if(i==SSX3_GPU_GL_SURFACE_VIEWS||r->next_lease==UINT64_MAX)return leave(s,SSX3_GPU_GL_LIMIT);
 struct resource_reader*v=&r->readers[i];v->slot=out;v->exact=(struct ssx3_gpu_gl_resource_view){.owner_generation=s->generation,.resource_generation=r->info.resource_generation,.publication_id=r->info.publication_id,.lease_id=r->next_lease++,.width=r->info.width,.height=r->info.height,.readback_ready=1,.color_index=r->info.readback_color,.rgba_bytes=(size_t)r->info.width*r->info.height*4,.row_stride=(size_t)r->info.width*4,.content_epoch=r->info.readback_content_epoch,.color_content_epoch=r->info.readback_color_epoch,.depth_content_epoch=r->info.readback_depth_epoch,.pixel_defined=r->info.pixel_defined,.pixel_oracle_checked=0,.source_transport_completed=1,.transport_only=1,.present_content_policy=r->info.present_content_policy};
 *out=v->exact;r->info.views++;return leave(s,SSX3_GPU_GL_OK);
}
enum ssx3_gpu_gl_status ssx3_gpu_gl_surface_resource_loading_transport_copy(ssx3_gpu_gl_surface*s,ssx3_gpu_gl_resource*p,const struct ssx3_loading_registration*g,uint64_t token,const struct ssx3_gpu_gl_resource_view*v,size_t offset,void*out,size_t bytes,size_t*copied){
 enum ssx3_gpu_gl_status status=enter(s);if(status)return status;
 if(s->batch_resource)return leave(s,SSX3_GPU_GL_BATCH_FLUSH_REQUIRED);ssx3_gpu_gl_resource*r=resource_find(s,p);
 if(!r||!loading_registration(r,g,1)||r->loading_token!=token||!token||!v||!resource_reader(r,v)||!v->transport_only)return leave(s,SSX3_GPU_GL_STALE);
 if(!copied||!destination(s,copied,sizeof*copied))return leave(s,SSX3_GPU_GL_DESTINATION);*copied=0;
 if(!r->loading_complete||!r->info.source_transport_completed||!r->rgba)return leave(s,SSX3_GPU_GL_NOT_READY);
 if(offset>v->rgba_bytes||bytes>v->rgba_bytes-offset)return leave(s,SSX3_GPU_GL_LIMIT);
 if(!destination(s,out,bytes))return leave(s,SSX3_GPU_GL_DESTINATION);
 if(bytes)memcpy(out,r->rgba+offset,bytes);*copied=bytes;return leave(s,SSX3_GPU_GL_OK);
}

struct ssx3_native_default_parent {
    ssx3_gpu_gl_resource *resource;
    struct ssx3_native_default_parent *next;
    struct ssx3_native_texture *texture;
    unsigned role; /* 0 logical back, 1 logical front, 2 depth */
};
/* Called by the image owner on MAIN while the surface lock is held. */
static enum ssx3_vk_status release_native_default_parent(void *opaque)
{
    struct ssx3_native_default_parent *parent=opaque;
    struct ssx3_native_default_parent **link=&parent->resource->native_parents;
    while (*link && *link!=parent) link=&(*link)->next;
    if (!*link) return SSX3_VK_ARGUMENT;
    *link=parent->next;
    --parent->resource->native_image_holds;
    free(parent);
    return SSX3_VK_OK;
}
enum { NATIVE_COLOR0=1u,NATIVE_COLOR1=2u,NATIVE_DEPTH=4u,NATIVE_STENCIL=8u };
static enum ssx3_vk_status native_default_effect_prepare(ssx3_gpu_gl_surface *s,
 struct native_default_effect *effect,struct ssx3_vk_image *color,
 struct ssx3_vk_image *depth,unsigned color_write,unsigned depth_write,
 unsigned stencil_write,unsigned is_clear)
{
 memset(effect,0,sizeof *effect);effect->is_clear=is_clear;
 for(ssx3_gpu_gl_resource *r=s->resources;r;r=r->next){
  unsigned planes=0,used=0;
  if(color==&r->color[0]){used=1;if(color_write)planes|=NATIVE_COLOR0;}
  else if(color==&r->color[1]){used=1;if(color_write)planes|=NATIVE_COLOR1;}
  if(depth==&r->depth){used=1;if(depth_write)planes|=NATIVE_DEPTH;if(stencil_write)planes|=NATIVE_STENCIL;}
  if(!used||(is_clear&&!planes))continue;
  if(!r->info.ready||r->info.closing||(!is_clear&&r->info.gpu_state_uncertain))return SSX3_VK_NOT_READY;
  if(r->info.views||r->loading||r->info.pending_operation)return SSX3_VK_BUSY;
  if(r->info.content_epoch==UINT64_MAX||
     (is_clear?r->info.clear_generation:r->info.draw_generation)==UINT64_MAX)return SSX3_VK_LIMIT;
  if(effect->count==2)return SSX3_VK_ARGUMENT;
  effect->resources[effect->count]=r;effect->planes[effect->count++]=planes;
 }
 return SSX3_VK_OK;
}
static void native_default_effect_settle(struct native_default_effect *effect,
 enum ssx3_vk_status status,unsigned submission_attempted)
{
 if(effect->committed)return;
 if(status){
  if(submission_attempted)for(unsigned i=0;i<effect->count;i++){
   ssx3_gpu_gl_resource *r=effect->resources[i];
   r->info.gpu_state_uncertain=1;r->info.readback_ready=0;r->draw_snapshot_ready=0;
  }
  return;
 }
 /* Only normal begin/resume success reaches this commit. Queue-idle cleanup
  * never substitutes for the operation's actual fence continuation. */
 for(unsigned i=0;i<effect->count;i++){
  ssx3_gpu_gl_resource *r=effect->resources[i];unsigned planes=effect->planes[i];
  if(effect->is_clear)r->info.clear_generation++;else r->info.draw_generation++;
  if(planes){
   r->info.content_epoch++;
   for(unsigned color=0;color<2;color++)if(planes&(NATIVE_COLOR0<<color)){
    r->info.color_content_epoch[color]=r->info.content_epoch;
    if(effect->is_clear)r->color_initialized[color]=1;
   }
   if(planes&(NATIVE_DEPTH|NATIVE_STENCIL)){
    r->info.depth_content_epoch=r->info.content_epoch;
    if(effect->is_clear){
     if(r->info.depth_initialized)r->native_depth_defined=NATIVE_DEPTH|NATIVE_STENCIL;
     r->native_depth_defined|=planes&(NATIVE_DEPTH|NATIVE_STENCIL);
     if(r->native_depth_defined==(NATIVE_DEPTH|NATIVE_STENCIL))r->info.depth_initialized=1;
    }
   }
   r->info.readback_ready=0;r->draw_snapshot_ready=0;
  }
  r->info.gpu_state_uncertain=!native_resource_layout_known(r);
 }
 effect->committed=1;
}
static enum ssx3_vk_status native_aa_close(ssx3_gpu_gl_surface *s)
{
 enum ssx3_vk_status status;
 if(s->aa_phase&&!s->aa_attempted&&s->capture_slot&&s->capture_pending==3){
  status=ssx3_native_render_frame_capture_abort(*s->capture_slot);if(status)return status;
  s->capture_pending=s->capture_count=0;
 }
 if(s->aa_invalidate_pending){
  status=ssx3_native_render_image_version_invalidate(s->aa_source);if(status)return status;
  s->aa_invalidate_pending=0;
 }
 if(s->aa_phase&&s->aa_index<2&&s->aa_cache[s->aa_index]){
  status=ssx3_vk_antialias_close(&s->aa_cache[s->aa_index]);if(status)return status;
 }
 if(s->aa_phase&&s->aa_attempted)native_default_effect_settle(&s->aa_effect,SSX3_VK_NATIVE,1);
 if(s->capture_slot&&s->capture_pending==3){
  status=ssx3_native_render_frame_capture_abort(*s->capture_slot);if(status)return status;
  s->capture_pending=s->capture_count=0;
 }
 for(unsigned i=0;i<2;i++)if(s->aa_cache[i]){status=ssx3_vk_antialias_close(&s->aa_cache[i]);if(status)return status;}
 s->aa_phase=s->aa_index=s->aa_mode=s->aa_attempted=s->aa_invalidate_pending=0;s->aa_source=NULL;
 memset(s->aa_viewport,0,sizeof s->aa_viewport);memset(&s->aa_effect,0,sizeof s->aa_effect);
 return SSX3_VK_OK;
}
static enum ssx3_vk_status native_aa_continue(ssx3_gpu_gl_surface *s)
{
 enum ssx3_vk_status status;
 if(s->aa_phase==1){
  status=ssx3_native_render_frame_capture_finish(*s->capture_slot);
  if(status){if(status!=SSX3_VK_TIMEOUT){s->capture_failed=1;s->aa_phase=4;}return status;}
  s->aa_phase=2;
 }
 if(s->aa_phase==2){
  status=native_default_effect_prepare(s,&s->aa_effect,s->aa_source,NULL,1,0,0,0);
  if(status){if(status!=SSX3_VK_TIMEOUT){if(s->capture_pending==3)s->capture_failed=1;s->aa_phase=4;}return status;}
  s->aa_invalidate_pending=1;
  status=ssx3_native_render_image_version_invalidate(s->aa_source);
  if(status){if(status!=SSX3_VK_TIMEOUT){if(s->capture_pending==3)s->capture_failed=1;s->aa_phase=4;}return status;}
  s->aa_invalidate_pending=0;
  uint64_t before=s->vk->attempted;
  status=ssx3_vk_antialias_begin(s->vk,&s->aa_cache[s->aa_index],s->aa_source,(enum ssx3_vk_antialias_mode)s->aa_mode,s->aa_viewport);
  s->aa_attempted=s->vk->attempted!=before;
  if(status){native_default_effect_settle(&s->aa_effect,status,s->aa_attempted);if(status!=SSX3_VK_TIMEOUT){if(s->capture_pending==3)s->capture_failed=1;s->aa_phase=4;}return status;}
  s->aa_phase=3;
 }
 if(s->aa_phase!=3)return SSX3_VK_ARGUMENT;
 status=ssx3_vk_antialias_finish(s->aa_cache[s->aa_index],SSX3_VK_WAIT_NS);
 if(status){native_default_effect_settle(&s->aa_effect,status,s->aa_attempted);if(status!=SSX3_VK_TIMEOUT){if(s->capture_pending==3)s->capture_failed=1;s->aa_phase=4;}return status;}
 native_default_effect_settle(&s->aa_effect,SSX3_VK_OK,0);
 if(s->capture_slot&&s->capture_pending==3){
  status=ssx3_native_render_frame_capture_commit(*s->capture_slot,0);
  if(status){s->capture_failed=1;s->aa_phase=4;return status;}
  s->capture_pending=s->capture_count=0;
 }
 s->aa_phase=s->aa_attempted=0;s->aa_source=NULL;memset(&s->aa_effect,0,sizeof s->aa_effect);
 return SSX3_VK_OK;
}
/* Native image work runs under the real MAIN/Vulkan owner and retains the
 * surface/context lock for the complete operation. A pending upload keeps its
 * own texture and exact fence; unrelated active draw batches are never skipped. */
static enum ssx3_vk_status native_packet_visibility(ssx3_gpu_gl_surface *,const struct ssx3_native_image_call *,unsigned);
static enum ssx3_vk_status native_packet_close(ssx3_gpu_gl_surface *s,const struct ssx3_native_image_call *q)
{
 if(s->packet_clear.active){
  if(s->packet_clear.submitted&&!s->packet_clear.complete&&!s->packet_clear.failed){
   enum ssx3_vk_status finish=ssx3_native_image_clear_finish(&s->packet_clear);
   if(finish==SSX3_VK_TIMEOUT)return finish;
  }
  enum ssx3_vk_status clear=ssx3_native_image_clear_close(&s->packet_clear);
  if(clear)return clear;
 }
 if(s->packet_pending_count){
  unsigned queries=s->packet_pending_queries;
  if(queries&&(!q||q->batch_count!=s->packet_pending_count||
     !ssx3_native_image_batch_queries(q,0,&queries)||queries!=s->packet_pending_queries))return SSX3_VK_ARGUMENT;
  enum ssx3_vk_status wait=ssx3_vk_runtime_draw_batch_wait(s->vk,s->native_packet_batch);
  for(unsigned i=0;i<s->packet_pending_count;i++)native_default_effect_settle(&s->native_packet_effect[i],wait,1);
  s->packet_pending_count=s->packet_pending_queries=0;
  if(wait)return wait;
  if(queries){
   enum ssx3_vk_status status=native_packet_visibility(s,q,q->batch_count);
   if(status)return status;
  }
 }
 enum ssx3_vk_status status=ssx3_vk_runtime_draw_batch_close(s->vk,&s->native_packet_batch);
 if(status)return status;
 if(s->packet_color){status=ssx3_native_surface_release(&s->packet_color);if(status)return status;}
 if(s->packet_depth){status=ssx3_native_surface_release(&s->packet_depth);if(status)return status;}
 for(unsigned i=0;i<s->packet_texture_count;i++)if(s->packet_textures[i]){status=ssx3_native_texture_release(&s->packet_textures[i]);if(status)return status;}
 s->packet_texture_count=0;
 return SSX3_VK_OK;
}
static enum ssx3_vk_status native_packet_visibility(ssx3_gpu_gl_surface *s,const struct ssx3_native_image_call *q,unsigned count)
{
 enum ssx3_vk_status first=SSX3_VK_OK;struct ssx3_vk_error first_error={0};
 for(unsigned i=0;i<count;i++){
  if(!q->batch_requests[i]->measure_visibility)continue;
  struct ssx3_native_batch_visibility *result=&q->batch_visibility[i];
  enum ssx3_vk_status status=ssx3_vk_runtime_draw_batch_visibility(s->vk,s->native_packet_batch,i,&result->samples,&result->available);
  if(status&&!first){first=status;first_error=s->vk->error;}
 }
 if(first)s->vk->error=first_error;
 return first;
}
enum ssx3_vk_status ssx3_gpu_gl_surface_native_image(ssx3_gpu_gl_surface *s, ssx3_gpu_gl_resource *legacy,
                                                      struct ssx3_native_image_call *q)
{
    if (!q) return SSX3_VK_ARGUMENT;
    q->visibility_available=0;
    if(q->operation==SSX3_IMAGE_BATCH_DRAW&&q->batch_visibility&&q->batch_count<=SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT)
        memset(q->batch_visibility,0,(size_t)q->batch_count*sizeof *q->batch_visibility);
    enum ssx3_gpu_gl_status entered=enter_native_owner(s);
    if (entered) return entered==SSX3_GPU_GL_THREAD ? SSX3_VK_THREAD : SSX3_VK_BUSY;
    enum ssx3_vk_status status=SSX3_VK_OK;
    unsigned aa_admitted=0,clear_pending=0;
    int cleanup=ssx3_native_image_call_is_cleanup(q);
    if (!s->backend_ready || (s->closing&&!cleanup)) status=SSX3_VK_NOT_READY;
    else if (s->aa_phase && q->operation!=SSX3_IMAGE_AA_FINISH && q->operation!=SSX3_IMAGE_AA_CLOSE) status=SSX3_VK_BUSY;
    else if (s->batch_resource || s->pending_resource) status=SSX3_VK_BUSY;
    else if ((s->native_packet_batch||s->packet_color||s->packet_depth||s->packet_texture_count) && q->operation!=SSX3_IMAGE_BATCH_CLOSE) status=SSX3_VK_BUSY;
    else if (s->native_readback && !(q->readback_transfer==s->native_readback &&
             (q->operation==SSX3_IMAGE_READBACK_FINISH || q->operation==SSX3_IMAGE_READBACK_CLOSE))) status=SSX3_VK_BUSY;
    else if (s->native_draw && q->operation!=SSX3_IMAGE_DRAW_RESUME &&
             q->operation!=SSX3_IMAGE_DRAW_CLOSE) status=SSX3_VK_BUSY;
    else if (s->native_clear &&
             !((q->operation==SSX3_IMAGE_CLEAR_FINISH || q->operation==SSX3_IMAGE_CLEAR_CLOSE) &&
               q->clear_work==s->native_clear)) status=SSX3_VK_BUSY;
    else if (s->native_upload &&
             !((q->operation==SSX3_IMAGE_FINISH || q->operation==SSX3_IMAGE_RELEASE) &&
               q->texture_slot && *q->texture_slot==s->native_upload) &&
             !(q->operation==SSX3_IMAGE_SURFACE_RELEASE && q->surface_slot &&
               ssx3_native_surface_texture(*q->surface_slot)==s->native_upload)) status=SSX3_VK_BUSY;
    else if (!s->native_draw && !s->native_clear && !s->native_upload && !s->native_packet_batch && q->operation!=SSX3_IMAGE_BATCH_CLOSE && q->operation!=SSX3_IMAGE_FRAME_ABORT &&
             q->operation!=SSX3_IMAGE_READBACK_FINISH && q->operation!=SSX3_IMAGE_READBACK_CLOSE &&
             q->operation!=SSX3_IMAGE_AA_FINISH && q->operation!=SSX3_IMAGE_AA_CLOSE &&
             (s->vk->command_state!=SSX3_VK_IDLE || s->vk->submission_in_use)) status=SSX3_VK_BUSY;
    else if (q->texture_slot && *q->texture_slot &&
             ssx3_native_texture_context(*q->texture_slot)!=s->vk) status=SSX3_VK_ARGUMENT;
    else if (q->surface_slot && *q->surface_slot &&
             ssx3_native_surface_image(*q->surface_slot)->owner!=s->vk) status=SSX3_VK_ARGUMENT;
    else {
        /* Rebind logical defaults once at a normal operation boundary, after
         * all earlier owners have retired and before any Vulkan use. */
        int changes_default=q->operation!=SSX3_IMAGE_FINISH && q->operation!=SSX3_IMAGE_RELEASE &&
          q->operation!=SSX3_IMAGE_SURFACE_RELEASE && q->operation!=SSX3_IMAGE_CLEAR_FINISH &&
          q->operation!=SSX3_IMAGE_CLEAR_CLOSE && q->operation!=SSX3_IMAGE_DRAW_RESUME &&
          q->operation!=SSX3_IMAGE_DRAW_CLOSE && q->operation!=SSX3_IMAGE_BATCH_CLOSE &&
          q->operation!=SSX3_IMAGE_FRAME_BEGIN && q->operation!=SSX3_IMAGE_FRAME_ABORT &&
          q->operation!=SSX3_IMAGE_READBACK_FINISH && q->operation!=SSX3_IMAGE_READBACK_CLOSE &&
          q->operation!=SSX3_IMAGE_AA_FINISH && q->operation!=SSX3_IMAGE_AA_CLOSE;
        ssx3_gpu_gl_resource *resource=resource_find(s,legacy);
        if (changes_default && !s->native_draw && !s->native_clear && !s->native_upload && resource) {
            if (q->back_index>1) status=SSX3_VK_ARGUMENT;
            else for (struct ssx3_native_default_parent *p=resource->native_parents;p;p=p->next) {
                struct ssx3_vk_image *selected=p->role==2?&resource->depth:
                    &resource->color[p->role==0?q->back_index:(q->back_index^1u)];
                status=ssx3_native_texture_select_image(p->texture,selected);
                if (status) break;
            }
        }
    }
    if (!status) switch (q->operation) {
    case SSX3_IMAGE_AA_BEGIN: {
        struct ssx3_vk_image *image=q->color_surface?ssx3_native_surface_image(q->color_surface):NULL;
        if(s->aa_phase||q->aa_index>=2||(q->aa_mode!=SSX3_VK_AA_FXAA&&q->aa_mode!=SSX3_VK_AA_SMAA)||!image||image->samples!=VK_SAMPLE_COUNT_1_BIT||image->owner!=s->vk||ssx3_native_surface_level(q->color_surface)!=0||!q->aa_viewport[2]||!q->aa_viewport[3]||q->aa_viewport[0]>image->width||q->aa_viewport[1]>image->height||q->aa_viewport[2]>image->width-q->aa_viewport[0]||q->aa_viewport[3]>image->height-q->aa_viewport[1]){status=SSX3_VK_ARGUMENT;break;}
        if(s->capture_pending||s->capture_failed){status=SSX3_VK_BUSY;break;}
        s->aa_source=image;s->aa_index=q->aa_index;s->aa_mode=q->aa_mode;memcpy(s->aa_viewport,q->aa_viewport,sizeof s->aa_viewport);s->aa_phase=2;s->aa_attempted=0;aa_admitted=1;
        if(s->capture_slot){
            s->aa_phase=1;s->capture_pending=3;s->capture_count=0;
            status=ssx3_native_render_frame_capture_antialias(*s->capture_slot,image,q->aa_mode,s->aa_viewport);
            if(status){if(status!=SSX3_VK_TIMEOUT)s->aa_phase=4;break;}
            s->aa_phase=2;
        }
        status=native_aa_continue(s);break;
    }
    case SSX3_IMAGE_AA_FINISH:
        status=native_aa_continue(s);break;
    case SSX3_IMAGE_AA_CLOSE:
        status=native_aa_close(s);break;
    case SSX3_IMAGE_COPY_COLOR:
    case SSX3_IMAGE_READBACK:
    case SSX3_IMAGE_READBACK_FINISH:
    case SSX3_IMAGE_READBACK_CLOSE: {
        struct ssx3_vk_image *image=q->color_surface?ssx3_native_surface_image(q->color_surface):NULL;
        if(!image||image->owner!=s->vk||ssx3_native_surface_level(q->color_surface)!=0||!q->readback_transfer){status=SSX3_VK_ARGUMENT;break;}
        if(q->operation==SSX3_IMAGE_COPY_COLOR){
            struct ssx3_vk_image *destination=q->depth_surface?ssx3_native_surface_image(q->depth_surface):NULL;
            if(s->native_readback||!destination||destination->owner!=s->vk||ssx3_native_surface_level(q->depth_surface)!=0){status=SSX3_VK_ARGUMENT;break;}
            status=native_default_effect_prepare(s,&s->native_copy_effect,destination,NULL,1,0,0,0);
            if(status)break;
            uint64_t before=s->vk->attempted;
            status=ssx3_vk_images_copy_color(s->vk,q->readback_transfer,image,destination);
            native_default_effect_settle(&s->native_copy_effect,status,s->vk->attempted!=before);
            if(!status){for(ssx3_gpu_gl_resource *resource=s->resources;resource;resource=resource->next){
                unsigned source_defined=0,source_found=0;
                for(unsigned i=0;i<2;i++)if(image==&resource->color[i]){source_defined=resource->color_initialized[i];source_found=1;}
                if(source_found)for(unsigned i=0;i<2;i++)if(destination==&resource->color[i])resource->color_initialized[i]=source_defined;
            }}
            if(q->readback_transfer->original_self)s->native_readback=q->readback_transfer;
        }else if(q->operation==SSX3_IMAGE_READBACK){
            if(s->native_readback){status=SSX3_VK_BUSY;break;}
            status=ssx3_vk_images_readback(s->vk,q->readback_transfer,image,NULL,q->readback_pixels,q->readback_bytes,NULL,0);
            if(q->readback_transfer->original_self)s->native_readback=q->readback_transfer;
        }else if(s->native_readback!=q->readback_transfer)status=SSX3_VK_ARGUMENT;
        else if(q->operation==SSX3_IMAGE_READBACK_FINISH)
            status=ssx3_vk_images_readback_finish(s->vk,q->readback_transfer,image,NULL,q->readback_pixels,q->readback_bytes,NULL,0);
        else {
            status=ssx3_vk_transfer_close(s->vk,q->readback_transfer);
            if(!status){s->native_readback=NULL;memset(&s->native_copy_effect,0,sizeof s->native_copy_effect);}
        }
        break;
    }
    case SSX3_IMAGE_FRAME_BEGIN:
        if(!q->frame_slot||*q->frame_slot||s->capture_slot||s->native_draw||s->native_clear||s->native_upload||s->native_packet_batch){status=SSX3_VK_BUSY;break;}
        status=ssx3_native_render_frame_version_open(q->frame_slot,s->vk);
        if(!status){s->capture_slot=q->frame_slot;s->capture_pending=s->capture_count=s->capture_failed=0;}
        break;
    case SSX3_IMAGE_FRAME_ABORT:
        if(!q->frame_slot){status=SSX3_VK_ARGUMENT;break;}
        if(!*q->frame_slot){if(s->capture_slot==q->frame_slot)status=SSX3_VK_ARGUMENT;break;}
        for(ssx3_gpu_gl_resource *r=s->resources;r;r=r->next)
            if(r->present_loan&&r->present_loan->captured_slot==q->frame_slot){status=SSX3_VK_BUSY;break;}
        if(status)break;
        if(s->native_draw||s->native_clear||s->native_upload||s->native_packet_batch){status=SSX3_VK_BUSY;break;}
        if(s->capture_slot&&s->capture_slot!=q->frame_slot){status=SSX3_VK_BUSY;break;}
        status=ssx3_native_render_frame_version_close(q->frame_slot);
        if(!status&&s->capture_slot==q->frame_slot){s->capture_slot=NULL;s->capture_pending=s->capture_count=s->capture_failed=0;}
        break;
    case SSX3_IMAGE_CREATE:
        if (s->vk->command_state!=SSX3_VK_IDLE) { status=SSX3_VK_BUSY; break; }
        status=ssx3_native_texture_create(s->vk,q->texture_slot,q->width,q->height,
                                           q->levels,q->usage,q->upload_levels);
        /* A failed upload may own recording, transfer buffers or a pending
         * fence. Only that exact owner may finish or dispose it. */
        if (q->texture_slot && *q->texture_slot &&
            ssx3_native_texture_has_upload_work(*q->texture_slot))
            s->native_upload=*q->texture_slot;
        break;
    case SSX3_IMAGE_PROGRAMS_PREPARE:
        status=ssx3_vk_runtime_programs_prepare(s->vk,&s->runtime_pipeline_cache);
        break;
    case SSX3_IMAGE_UPDATE_LEVEL:
        status=ssx3_native_texture_update_level(*q->texture_slot,q->level,q->upload_levels);
        if(ssx3_native_texture_has_upload_work(*q->texture_slot))s->native_upload=*q->texture_slot;
        break;
    case SSX3_IMAGE_ADOPT_DEFAULT: {
        ssx3_gpu_gl_resource *resource=resource_find(s,legacy);
        if (!resource || !resource->info.ready || resource->info.closing || q->default_plane>2 ||
            resource->native_image_holds==UINT_MAX) { status=SSX3_VK_NOT_READY; break; }
        struct ssx3_native_default_parent *parent=malloc(sizeof *parent);
        if (!parent) { status=SSX3_VK_NOMEM; break; }
        if (q->back_index>1) {free(parent);status=SSX3_VK_ARGUMENT;break;}
        parent->resource=resource;parent->role=q->default_plane;parent->texture=NULL;
        parent->next=NULL;++resource->native_image_holds;
        unsigned physical=q->default_plane==0?q->back_index:(q->back_index^1u);
        struct ssx3_vk_image *image=q->default_plane==2 ? &resource->depth : &resource->color[physical];
        status=ssx3_native_texture_adopt_image(s->vk,q->texture_slot,image,parent,
                                                release_native_default_parent);
        if(status){ --resource->native_image_holds; free(parent); }
        else {parent->texture=*q->texture_slot;parent->next=resource->native_parents;resource->native_parents=parent;}
        break;
    }
    case SSX3_IMAGE_FINISH:
        status=ssx3_native_texture_finish(*q->texture_slot);
        if (s->native_upload==*q->texture_slot &&
            !ssx3_native_texture_has_upload_work(*q->texture_slot)) s->native_upload=NULL;
        break;
    case SSX3_IMAGE_RETAIN:
        status=ssx3_native_texture_retain(*q->texture_slot); break;
    case SSX3_IMAGE_RELEASE: {
        struct ssx3_native_texture *previous=*q->texture_slot;
        unsigned references=ssx3_native_texture_references(previous);
        status=ssx3_native_texture_release(q->texture_slot);
        /* Dropping one alias does not dispose the upload owner. Its other
         * real texture references must still be able to finish that work. */
        if (!*q->texture_slot && references==1 && s->native_upload==previous)
            s->native_upload=NULL;
        break;
    }
    case SSX3_IMAGE_TARGETS:
        status=ssx3_native_targets_change(s->vk,q->targets);break;
    case SSX3_IMAGE_LEVEL:
        status=ssx3_native_texture_level_acquire(*q->texture_slot,q->level,q->surface_slot); break;
    case SSX3_IMAGE_SURFACE_RELEASE: {
        struct ssx3_native_texture *previous=ssx3_native_surface_texture(*q->surface_slot);
        unsigned references=ssx3_native_texture_references(previous);
        status=ssx3_native_surface_release(q->surface_slot);
        /* An upload can outlive the last texture alias while a real surface
         * still retains it. The final surface release retires that work; a
         * failed retirement retains the lease and this exact upload owner. */
        if (!*q->surface_slot && references==1 && s->native_upload==previous)
            s->native_upload=NULL;
        break;
    }
    case SSX3_IMAGE_SURFACE_RETAIN:
        status=ssx3_native_surface_retain(*q->surface_slot); break;
    case SSX3_IMAGE_SURFACE_INFO: {
        if (!q->surface_slot || !*q->surface_slot) {status=SSX3_VK_ARGUMENT;break;}
        struct ssx3_vk_image *image=ssx3_native_surface_image(*q->surface_slot);
        unsigned level=ssx3_native_surface_level(*q->surface_slot);
        if (!image || image->owner!=s->vk || level>=image->levels) {status=SSX3_VK_ARGUMENT;break;}
        q->width=image->width>>level;q->height=image->height>>level;
        q->samples=(uint32_t)image->samples;
        if (!q->width) q->width=1;if (!q->height) q->height=1;
        break;
    }
    case SSX3_IMAGE_BATCH_DRAW: {
        unsigned visibility=0;
        if(!q->color_surface||!ssx3_native_image_batch_queries(q,s->capture_slot!=NULL,&visibility)){status=SSX3_VK_ARGUMENT;break;}
        if(q->clear.aspects&&(q->clear.aspects!=SSX3_CLEAR_COLOR||s->capture_slot||q->depth_surface||
           !ssx3_native_surface_batch_clear(q->color_surface))){status=SSX3_VK_ARGUMENT;break;}
        struct ssx3_vk_image *color=ssx3_native_surface_image(q->color_surface);
        struct ssx3_vk_image *depth=q->depth_surface?ssx3_native_surface_image(q->depth_surface):NULL;
        struct ssx3_vk_image *textures[3]={q->draw_texture?ssx3_native_texture_image(q->draw_texture):NULL,q->draw_lightmap?ssx3_native_texture_image(q->draw_lightmap):NULL,q->draw_reflection?ssx3_native_texture_image(q->draw_reflection):NULL};
        if(!color||color->owner!=s->vk||(depth&&depth->owner!=s->vk)){status=SSX3_VK_ARGUMENT;break;}
        if(q->clear.aspects){
            status=ssx3_native_surface_retain(q->color_surface);if(status)break;
            s->packet_color=q->color_surface;clear_pending=1;
        }
        for(unsigned i=0;i<3;i++)if(textures[i]&&textures[i]->owner!=s->vk){status=SSX3_VK_ARGUMENT;break;}
        if(!status&&q->batch_textures)for(unsigned d=0;d<q->batch_count&&!status;d++)for(unsigned i=0;i<3;i++){
            struct ssx3_vk_image *ti=q->batch_textures[d][i]?ssx3_native_texture_image(q->batch_textures[d][i]):NULL;
            if(ti&&ti->owner!=s->vk){status=SSX3_VK_ARGUMENT;break;}
        }
        if(status)break;
        struct ssx3_vk_runtime_draw_target target={.color=color,.depth=depth,.texture=textures[0],.lightmap=textures[1],.reflection=textures[2],.color_view=ssx3_native_surface_view(q->color_surface),.color_level=ssx3_native_surface_level(q->color_surface)};
        if(s->capture_slot){
            if(s->capture_pending||s->capture_failed){status=SSX3_VK_BUSY;break;}
            status=ssx3_native_render_frame_capture_draw(*s->capture_slot,&target,q->batch_requests,q->batch_count);
            if(status){s->capture_failed=1;break;}s->capture_pending=1;s->capture_count=q->batch_count;
        }
        ssx3_gpu_gl_resource *seen_res[4]={NULL};
        uint64_t seen_draws[4]={0},seen_writes[4]={0};
        unsigned seen_res_count=0;
        for(unsigned i=0;i<q->batch_count;i++){
            const struct ssx3_vk_runtime_draw_request *draw=q->batch_requests[i];
            unsigned stencil_write=draw->stencil_enable&&draw->stencil.writeMask&&(draw->stencil.failOp!=VK_STENCIL_OP_KEEP||draw->stencil.passOp!=VK_STENCIL_OP_KEEP||draw->stencil.depthFailOp!=VK_STENCIL_OP_KEEP);
            status=native_default_effect_prepare(s,&s->native_packet_effect[i],color,depth,draw->color_mask!=0,draw->depth_enable&&draw->depth_write,stencil_write,0);
            if(status)break;
            for(unsigned j=0;j<s->native_packet_effect[i].count;j++){
                ssx3_gpu_gl_resource *resource=s->native_packet_effect[i].resources[j];
                unsigned idx=seen_res_count;
                for(unsigned m=0;m<seen_res_count;m++)if(seen_res[m]==resource){idx=m;break;}
                if(idx==seen_res_count){
                    if(seen_res_count>=4){status=SSX3_VK_LIMIT;break;}
                    seen_res[seen_res_count]=resource;seen_draws[seen_res_count]=0;seen_writes[seen_res_count]=0;
                    seen_res_count++;
                }
                seen_draws[idx]++;
                seen_writes[idx]+=s->native_packet_effect[i].planes[j]!=0;
                if(UINT64_MAX-resource->info.content_epoch<seen_writes[idx]||UINT64_MAX-resource->info.draw_generation<seen_draws[idx]){status=SSX3_VK_LIMIT;break;}
            }
            if(status)break;
        }
        if(status)break;
        if(!s->packet_color){
            status=ssx3_native_surface_retain(q->color_surface);if(status)break;s->packet_color=q->color_surface;
        }
        if(q->depth_surface){status=ssx3_native_surface_retain(q->depth_surface);if(status)break;s->packet_depth=q->depth_surface;}
        if(q->batch_textures){
            uint32_t gen=++s->packet_tex_gen;
            if(!gen){memset(s->packet_tex_seen_gen,0,sizeof s->packet_tex_seen_gen);gen=++s->packet_tex_gen;}
            for(unsigned d=0;d<q->batch_count&&!status;d++)for(unsigned i=0;i<3;i++){
                struct ssx3_native_texture *t=q->batch_textures[d][i];if(!t)continue;
                uint64_t h=(uint64_t)(uintptr_t)t;h^=h>>16;h*=UINT64_C(0x9e3779b97f4a7c15);h^=h>>32;
                unsigned slot=(unsigned)h&(PACKET_TEX_SEEN_SLOTS-1u);
                int held=0;
                for(;;){
                    if(s->packet_tex_seen_gen[slot]!=gen){s->packet_tex_seen_gen[slot]=gen;s->packet_tex_seen_key[slot]=t;break;}
                    if(s->packet_tex_seen_key[slot]==t){held=1;break;}
                    slot=(slot+1u)&(PACKET_TEX_SEEN_SLOTS-1u);
                }
                if(!held){status=ssx3_native_texture_retain(t);if(status)break;s->packet_textures[s->packet_texture_count++]=t;}
            }
        }else{
            struct ssx3_native_texture *texture_owners[3]={q->draw_texture,q->draw_lightmap,q->draw_reflection};
            for(unsigned i=0;i<3;i++)if(texture_owners[i]){status=ssx3_native_texture_retain(texture_owners[i]);if(status)break;s->packet_textures[s->packet_texture_count++]=texture_owners[i];}
        }
        if(status)break;
        status=ssx3_vk_runtime_draw_batch_open(s->vk,&s->runtime_pipeline_cache,&s->native_packet_batch,&target);if(status)break;
        if(q->clear.aspects){
            status=ssx3_vk_runtime_draw_batch_clear_color(s->vk,s->native_packet_batch,q->clear.rgba);
            if(status)break;
        }
        unsigned prepared=0;
        for(;prepared<q->batch_count;prepared++){
            struct ssx3_vk_runtime_draw_target dt=target;
            if(q->batch_textures){
                dt.texture=q->batch_textures[prepared][0]?ssx3_native_texture_image(q->batch_textures[prepared][0]):NULL;
                dt.lightmap=q->batch_textures[prepared][1]?ssx3_native_texture_image(q->batch_textures[prepared][1]):NULL;
                dt.reflection=q->batch_textures[prepared][2]?ssx3_native_texture_image(q->batch_textures[prepared][2]):NULL;
            }
            status=ssx3_vk_runtime_draw_batch_append_target(s->vk,s->native_packet_batch,&dt,q->batch_requests[prepared]);
            if(status)break;
        }
        if(prepared)clear_pending=0;
        if(status){
            /* A later preparation failure cannot erase earlier draws that the
             * original per-draw stream would already have submitted. */
            enum ssx3_vk_status first=status;struct ssx3_vk_error first_error=s->vk->error;
            if(prepared&&!s->vk->device_lost&&!s->vk->submission_in_use&&s->vk->command_state==SSX3_VK_IDLE){
                uint64_t before=s->vk->attempted;enum ssx3_vk_status prefix=ssx3_vk_runtime_draw_batch_submit(s->vk,s->native_packet_batch);
                if(!prefix)prefix=ssx3_vk_runtime_draw_batch_wait(s->vk,s->native_packet_batch);
                for(unsigned i=0;i<prepared;i++)native_default_effect_settle(&s->native_packet_effect[i],prefix,s->vk->attempted!=before);
                if(!prefix){if(visibility)(void)native_packet_visibility(s,q,prepared);(void)native_packet_close(s,NULL);}
            }
            s->vk->error=first_error;status=first;break;
        }
        uint64_t before=s->vk->attempted;
        status=ssx3_vk_runtime_draw_batch_submit(s->vk,s->native_packet_batch);
        if(!status&&ssx3_native_image_batch_can_overlap(q,s->capture_slot!=NULL,visibility)){
            s->packet_pending_count=q->batch_count;s->packet_pending_queries=visibility;
            break;
        }
        if(!status)status=ssx3_vk_runtime_draw_batch_wait(s->vk,s->native_packet_batch);
        for(unsigned i=0;i<q->batch_count;i++)native_default_effect_settle(&s->native_packet_effect[i],status,s->vk->attempted!=before);
        if(!status){
            enum ssx3_vk_status query_status=visibility?native_packet_visibility(s,q,q->batch_count):SSX3_VK_OK;
            struct ssx3_vk_error query_error=s->vk->error;
            enum ssx3_vk_status close_status=native_packet_close(s,NULL);
            if(query_status){s->vk->error=query_error;status=query_status;}else status=close_status;
        }
        break;
    }
    case SSX3_IMAGE_BATCH_CLOSE:
        status=native_packet_close(s,q);break;
    case SSX3_IMAGE_DRAW_BEGIN: {
        struct ssx3_vk_image *color=q->color_surface?ssx3_native_surface_image(q->color_surface):NULL;
        struct ssx3_vk_image *depth=q->depth_surface?ssx3_native_surface_image(q->depth_surface):NULL;
        struct ssx3_vk_image *texture=q->draw_texture?ssx3_native_texture_image(q->draw_texture):NULL;
        struct ssx3_vk_image *lightmap=q->draw_lightmap?ssx3_native_texture_image(q->draw_lightmap):NULL;
        struct ssx3_vk_image *reflection=q->draw_reflection?ssx3_native_texture_image(q->draw_reflection):NULL;
        if (s->native_draw || !q->draw_request || q->draw_request->defer_submit || !color || color->owner!=s->vk ||
            (depth&&depth->owner!=s->vk) || (texture&&texture->owner!=s->vk) ||
            (lightmap&&lightmap->owner!=s->vk) || (reflection&&reflection->owner!=s->vk)) { status=SSX3_VK_ARGUMENT; break; }
        struct ssx3_vk_runtime_draw_target target={.color=color,.depth=depth,.texture=texture,
            .lightmap=lightmap,.reflection=reflection,
            .color_view=ssx3_native_surface_view(q->color_surface),
            .color_level=ssx3_native_surface_level(q->color_surface)};
        if(s->capture_slot){
            if(s->capture_pending||s->capture_failed){status=SSX3_VK_BUSY;break;}
            status=ssx3_native_render_frame_capture_draw(*s->capture_slot,&target,&q->draw_request,1);
            if(status){s->capture_failed=1;break;}s->capture_pending=1;s->capture_count=1;
        }
        const struct ssx3_vk_runtime_draw_request *draw=q->draw_request;
        status=native_default_effect_prepare(s,&s->native_draw_effect,color,depth,
          draw->color_mask!=0,draw->depth_enable&&draw->depth_write,
          draw->stencil_enable&&draw->stencil.writeMask&&
            (draw->stencil.failOp!=VK_STENCIL_OP_KEEP||draw->stencil.passOp!=VK_STENCIL_OP_KEEP||
             draw->stencil.depthFailOp!=VK_STENCIL_OP_KEEP),0);
        if(status){memset(&s->native_draw_effect,0,sizeof s->native_draw_effect);break;}
        uint64_t before=s->vk->attempted;
        status=ssx3_vk_runtime_draw_begin_cached(s->vk,&s->runtime_pipeline_cache,
                                                  &s->native_draw,&target,q->draw_request);
        native_default_effect_settle(&s->native_draw_effect,status,s->vk->attempted!=before);
        if(status==SSX3_VK_OK)status=ssx3_vk_runtime_draw_visibility(s->vk,s->native_draw,
            &q->visibility_samples,&q->visibility_available);
        if(!s->native_draw)memset(&s->native_draw_effect,0,sizeof s->native_draw_effect);
        break;
    }
    case SSX3_IMAGE_DRAW_RESUME:
        status=s->native_draw?ssx3_vk_runtime_draw_resume(s->vk,s->native_draw):SSX3_VK_ARGUMENT;
        if(s->native_draw)native_default_effect_settle(&s->native_draw_effect,status,0);
        if(status==SSX3_VK_OK)status=ssx3_vk_runtime_draw_visibility(s->vk,s->native_draw,
            &q->visibility_samples,&q->visibility_available);
        break;
    case SSX3_IMAGE_DRAW_CLOSE:
        status=ssx3_vk_runtime_draw_close(s->vk,&s->native_draw);
        if(!s->native_draw)memset(&s->native_draw_effect,0,sizeof s->native_draw_effect);
        break;
    case SSX3_IMAGE_CLEAR_BEGIN: {
        struct ssx3_vk_image *color=q->color_surface?ssx3_native_surface_image(q->color_surface):NULL;
        struct ssx3_vk_image *depth=q->depth_surface?ssx3_native_surface_image(q->depth_surface):NULL;
        if ((color&&color->owner!=s->vk)||(depth&&depth->owner!=s->vk)) { status=SSX3_VK_ARGUMENT; break; }
        ssx3_native_graphics_clear request={.aspects=q->clear.aspects,.depth=q->clear.depth,.stencil=q->clear.stencil};
        memcpy(request.rgba,q->clear.rgba,4);
        if(s->capture_slot&&((color&&(request.aspects&SSX3_CLEAR_COLOR))||(depth&&(request.aspects&(SSX3_CLEAR_DEPTH|SSX3_CLEAR_STENCIL))))){
            if(s->capture_pending||s->capture_failed){status=SSX3_VK_BUSY;break;}
            struct ssx3_vk_runtime_draw_target target={.color=color,.depth=depth,.color_level=q->color_surface?ssx3_native_surface_level(q->color_surface):0};
            struct ssx3_native_render_frame_clear clear={.aspects=request.aspects,.depth=request.depth,.stencil=request.stencil};memcpy(clear.rgba,request.rgba,4);
            status=ssx3_native_render_frame_capture_clear(*s->capture_slot,&target,&clear);
            if(status){s->capture_failed=1;break;}s->capture_pending=2;s->capture_count=0;
        }
        status=native_default_effect_prepare(s,&s->native_clear_effect,color,depth,
          !!(request.aspects&SSX3_CLEAR_COLOR),!!(request.aspects&SSX3_CLEAR_DEPTH),
          !!(request.aspects&SSX3_CLEAR_STENCIL),1);
        if(status){memset(&s->native_clear_effect,0,sizeof s->native_clear_effect);break;}
        uint64_t before=s->vk->attempted;
        status=ssx3_native_image_clear_begin(s->vk,q->clear_work,color,
                 q->color_surface?ssx3_native_surface_level(q->color_surface):0,depth,&request);
        if (q->clear_work->active) s->native_clear=q->clear_work;
        native_default_effect_settle(&s->native_clear_effect,status,s->vk->attempted!=before);
        if(!s->native_clear)memset(&s->native_clear_effect,0,sizeof s->native_clear_effect);
        break;
    }
    case SSX3_IMAGE_CLEAR_FINISH:
        status=ssx3_native_image_clear_finish(q->clear_work);
        native_default_effect_settle(&s->native_clear_effect,status,0);
        break;
    case SSX3_IMAGE_CLEAR_CLOSE:
        status=ssx3_native_image_clear_close(q->clear_work);
        if (!q->clear_work->active && s->native_clear==q->clear_work) s->native_clear=NULL;
        if(!s->native_clear)memset(&s->native_clear_effect,0,sizeof s->native_clear_effect);
        break;
    default: status=SSX3_VK_ARGUMENT; break;
    }
    if(status&&clear_pending&&!s->vk->device_lost&&!s->vk->submission_in_use&&s->vk->command_state==SSX3_VK_IDLE){
        struct ssx3_vk_error first=s->vk->error;
        ssx3_native_graphics_clear request={.aspects=SSX3_CLEAR_COLOR};
        memcpy(request.rgba,q->clear.rgba,4);
        enum ssx3_vk_status cleared=ssx3_native_image_clear_begin(s->vk,&s->packet_clear,
            ssx3_native_surface_image(s->packet_color),0,NULL,&request);
        if(!cleared)(void)native_packet_close(s,NULL);
        s->vk->error=first;
    }
    if(s->capture_slot&&s->capture_pending){
        int relevant=(s->capture_pending==1&&(q->operation==SSX3_IMAGE_BATCH_DRAW||q->operation==SSX3_IMAGE_DRAW_BEGIN||q->operation==SSX3_IMAGE_DRAW_RESUME))||
                     (s->capture_pending==2&&(q->operation==SSX3_IMAGE_CLEAR_BEGIN||q->operation==SSX3_IMAGE_CLEAR_FINISH));
        if(relevant&&!status&&(s->capture_pending==1||(q->clear_work&&q->clear_work->complete))){
            status=ssx3_native_render_frame_capture_commit(*s->capture_slot,s->capture_count);
            if(!status){s->capture_pending=0;s->capture_count=0;}else s->capture_failed=1;
        }else if(relevant&&status&&status!=SSX3_VK_TIMEOUT)s->capture_failed=1;
    }
    if(!status&&q->operation==SSX3_IMAGE_CLEAR_BEGIN&&q->close_completed_clear&&q->clear_work->complete){
        status=ssx3_native_image_clear_close(q->clear_work);
        if(!q->clear_work->active&&s->native_clear==q->clear_work)s->native_clear=NULL;
        if(!s->native_clear)memset(&s->native_clear_effect,0,sizeof s->native_clear_effect);
    }
    if(s->capture_slot&&status&&status!=SSX3_VK_TIMEOUT&&!cleanup&&(q->operation!=SSX3_IMAGE_AA_BEGIN||aa_admitted))s->capture_failed=1;
    q->status=status;
    q->aa_active=s->aa_phase!=0;q->aa_cached=(s->aa_cache[0]?1u:0u)|(s->aa_cache[1]?2u:0u);
    q->draw_active=s->native_draw!=NULL;
    q->batch_pending=s->packet_pending_count!=0;
    q->batch_active=s->native_packet_batch||s->packet_color||s->packet_depth||s->packet_texture_count!=0;
    if (q->clear_work) { q->clear_active=q->clear_work->active;q->clear_complete=q->clear_work->complete; }
    if (status && s->vk->error.status==status) q->native_error=s->vk->error;
    else if (status) { memset(&q->native_error,0,sizeof q->native_error);q->native_error.status=status; }
    leave(s,SSX3_GPU_GL_OK);
    return status;
}
