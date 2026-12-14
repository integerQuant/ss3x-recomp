#include "platform/common/render_limits.h"
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "platform/common/graphics_factory.h"
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include "platform/common/thread.h"
#include <stdatomic.h>
#include <vulkan/vulkan.h>
struct factory_view {struct ssx3_host_graphics_view *slot,exact;struct ssx3_gpu_gl_resource_view lower;};
struct parent_view {struct ssx3_host_graphics_parent_view *slot,exact;};
struct ssx3_host_graphics_resource {
 struct ssx3_host_graphics_resource *next;ssx3_host_graphics_resource **slot;
 ssx3_gpu_gl_resource *lower;struct ssx3_host_graphics_plan plan;
 struct factory_view views[SSX3_HOST_GRAPHICS_FACTORY_VIEWS];
 const struct ssx3_loading_registration *loading;uint64_t loading_token;
};
struct ssx3_host_graphics_factory {
 struct ssx3_host_graphics_factory *next;ssx3_host_graphics_factory **slot;
 pthread_t thread;ssx3_gpu_gl_surface *lower;
 struct ssx3_host_graphics_factory_info info;
 struct ssx3_host_graphics_resource *resources;
 struct parent_view parents[SSX3_HOST_GRAPHICS_FACTORY_VIEWS];
 uint64_t next_lease;atomic_uint operational;
};
/* The only cross-actor mutable fact is the operational atomic. Every pure
 * reader holds an existing parent/resource loan; joining readers still
 * precedes destruction. No read of this bit creates retaining authority. */
int ssx3_host_graphics_factory_native_current(const ssx3_host_graphics_factory *f){
 return f&&f->slot&&*f->slot==f&&atomic_load_explicit(&f->operational,memory_order_acquire);
}
static void revoke_native(ssx3_host_graphics_factory *f){
 atomic_store_explicit(&f->operational,0,memory_order_release);f->info.ready=0;
}
/* Factory is process MAIN-only, including metadata/lease/copy operations. C3
 * schedules these actual calls; producers never execute SDK through this API. */
static ssx3_host_graphics_factory *factories;
static uint64_t generations;
static unsigned factory_count;
static int main_thread(void){return ssx3_host_is_main_thread();}
static struct ssx3_host_graphics_outcome result(enum ssx3_host_graphics_code code){
 struct ssx3_host_graphics_outcome r={0};r.code=code;return r;
}
static ssx3_host_graphics_factory *find(const ssx3_host_graphics_factory*p){
 for(ssx3_host_graphics_factory*f=factories;f;f=f->next){if(f==p)return f;}return NULL;
}
static struct ssx3_host_graphics_outcome enter(ssx3_host_graphics_factory*p,ssx3_host_graphics_factory**out){
 if(!main_thread())return result(SSX3_HOST_GRAPHICS_THREAD);
 *out=find(p);if(!*out)return result(SSX3_HOST_GRAPHICS_STALE);
 if(!pthread_equal(pthread_self(),(*out)->thread))return result(SSX3_HOST_GRAPHICS_THREAD);
 return result(SSX3_HOST_GRAPHICS_OK);
}
static ssx3_host_graphics_resource *resource(ssx3_host_graphics_factory*f,const ssx3_host_graphics_resource*p){
 for(ssx3_host_graphics_resource*r=f->resources;r;r=r->next){if(r==p)return r;}return NULL;
}
static struct ssx3_host_graphics_outcome backend(ssx3_host_graphics_factory*f,enum ssx3_gpu_gl_status status){
 struct ssx3_host_graphics_outcome r=result(SSX3_HOST_GRAPHICS_BACKEND);r.backend_status=status;
 switch(status){
 case SSX3_GPU_GL_OK:r.code=SSX3_HOST_GRAPHICS_OK;break;
 case SSX3_GPU_GL_BUSY:r.code=SSX3_HOST_GRAPHICS_BUSY;break;
 case SSX3_GPU_GL_STALE:r.code=SSX3_HOST_GRAPHICS_STALE;break;
 case SSX3_GPU_GL_THREAD:r.code=SSX3_HOST_GRAPHICS_THREAD;break;
 case SSX3_GPU_GL_ARGUMENT:r.code=SSX3_HOST_GRAPHICS_ARGUMENT;break;
 case SSX3_GPU_GL_PROFILE:r.code=SSX3_HOST_GRAPHICS_PROFILE;break;
 case SSX3_GPU_GL_LIMIT:r.code=SSX3_HOST_GRAPHICS_LIMIT;break;
 case SSX3_GPU_GL_NOT_READY:r.code=SSX3_HOST_GRAPHICS_NOT_READY;break;
 case SSX3_GPU_GL_DESTINATION:r.code=SSX3_HOST_GRAPHICS_DESTINATION;break;
 default:break;
 }
 if(f->lower)ssx3_gpu_gl_surface_last_error(f->lower,&r.cause);
 /* Current status/current actual wait establish revocation independently
    of an older preserved first native cause. Cleanup OK is disposal only. */
 if(status==SSX3_GPU_GL_DEVICE_LOST||(r.cause.has_retirement_result&&r.cause.retirement_result==VK_ERROR_DEVICE_LOST))
  revoke_native(f);
 if(status&&!r.cause.status){r.cause.status=status;r.cause.actual=f->info.actual;}
 return r;
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_create(ssx3_host_graphics_factory**out,struct ssx3_vk_context *shared,const struct ssx3_host_graphics_options*o){
 if(!main_thread())return result(SSX3_HOST_GRAPHICS_THREAD);
 if(!out||*out||!shared||!o)return result(SSX3_HOST_GRAPHICS_ARGUMENT);
 if(o->version!=1||o->native_policy!=1||((o->adapter!=SSX3_GPU_GL_AUTO&&o->adapter!=SSX3_GPU_GL_AMD)&&o->adapter!=SSX3_GPU_GL_RTX4080))return result(SSX3_HOST_GRAPHICS_PROFILE);
 if((o->surface_width==0)!=(o->surface_height==0))return result(SSX3_HOST_GRAPHICS_ARGUMENT);
 if(!o->maximum_resources||o->maximum_resources>4||!o->maximum_gpu_bytes||o->maximum_gpu_bytes>SSX3_HOST_RENDER_GPU_BUDGET||
  !o->maximum_readback_bytes||o->maximum_readback_bytes>SSX3_HOST_RENDER_READBACK_BUDGET||factory_count==8||generations==UINT64_MAX)return result(SSX3_HOST_GRAPHICS_LIMIT);
 ssx3_host_graphics_factory*f=calloc(1,sizeof*f);if(!f)return result(SSX3_HOST_GRAPHICS_NOMEM);
 atomic_init(&f->operational,0);f->slot=out;f->thread=pthread_self();f->info.generation=++generations;f->info.options=*o;f->next_lease=1;
 f->next=factories;factories=f;factory_count++;*out=f;
 uint32_t width=o->surface_width?o->surface_width:640,height=o->surface_height?o->surface_height:480;
 const struct ssx3_gpu_gl_options options={SSX3_GPU_VULKAN_NATIVE_V1,0,o->adapter,width,height,16u*1024u*1024u};
 struct ssx3_gpu_gl_error error={0};enum ssx3_gpu_gl_status s=ssx3_gpu_gl_surface_create(&f->lower,shared,&options,&error);
 f->info.actual=error.actual;
 if(s){struct ssx3_host_graphics_outcome r=backend(f,s);r.cause=error;return r;}
 s=ssx3_gpu_gl_surface_capabilities(f->lower,&f->info.actual);if(s)return backend(f,s);
 f->info.ready=1;atomic_store_explicit(&f->operational,1,memory_order_release);return result(SSX3_HOST_GRAPHICS_OK);
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_get_info(ssx3_host_graphics_factory*p,struct ssx3_host_graphics_factory_info*out){
 ssx3_host_graphics_factory*f;struct ssx3_host_graphics_outcome r=enter(p,&f);if(r.code)return r;
 if(!out)return result(SSX3_HOST_GRAPHICS_ARGUMENT);
 *out=f->info;return r;
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_retain_parent(ssx3_host_graphics_factory*p,struct ssx3_host_graphics_parent_view*out){
 ssx3_host_graphics_factory*f;struct ssx3_host_graphics_outcome r=enter(p,&f);if(r.code)return r;
 if(!f->info.ready||f->info.closing)return result(SSX3_HOST_GRAPHICS_NOT_READY);
 const struct ssx3_host_graphics_parent_view zero={0};if(!out||memcmp(out,&zero,sizeof zero))return result(SSX3_HOST_GRAPHICS_ARGUMENT);
 unsigned i=0;while(i<16&&f->parents[i].slot)i++;
 if(i==16||f->next_lease==UINT64_MAX)return result(SSX3_HOST_GRAPHICS_LIMIT);
 f->parents[i].slot=out;f->parents[i].exact=(struct ssx3_host_graphics_parent_view){f->info.generation,f->next_lease++};
 *out=f->parents[i].exact;f->info.parent_views++;return r;
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_release_parent(ssx3_host_graphics_factory*p,struct ssx3_host_graphics_parent_view*out){
 ssx3_host_graphics_factory*f;struct ssx3_host_graphics_outcome r=enter(p,&f);if(r.code)return r;
 if(!out)return result(SSX3_HOST_GRAPHICS_ARGUMENT);
 for(unsigned i=0;i<16;i++)if(f->parents[i].slot==out&&!memcmp(out,&f->parents[i].exact,sizeof*out)){
  memset(out,0,sizeof*out);memset(&f->parents[i],0,sizeof f->parents[i]);f->info.parent_views--;r.release_consumed=1;return r;}
 return result(SSX3_HOST_GRAPHICS_STALE);
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_resource_create(ssx3_host_graphics_factory*p,ssx3_host_graphics_resource**out,const struct ssx3_host_graphics_configuration*q){
 ssx3_host_graphics_factory*f;struct ssx3_host_graphics_outcome value=enter(p,&f);if(value.code)return value;
 if(!out||*out)return result(SSX3_HOST_GRAPHICS_ARGUMENT);
 if(!f->info.ready||f->info.closing)return result(SSX3_HOST_GRAPHICS_NOT_READY);
 struct ssx3_host_graphics_plan plan;value=ssx3_host_graphics_factory_plan(q,&plan);if(value.code)return value;
 if(f->info.resources==f->info.options.maximum_resources||plan.total_bytes>f->info.options.maximum_gpu_bytes-f->info.charged_gpu_bytes||
  plan.readback_charge>f->info.options.maximum_readback_bytes-f->info.charged_readback_bytes)return result(SSX3_HOST_GRAPHICS_LIMIT);
 ssx3_host_graphics_resource*r=calloc(1,sizeof*r);if(!r)return result(SSX3_HOST_GRAPHICS_NOMEM);
 r->slot=out;r->plan=plan;
 const struct ssx3_gpu_gl_resource_options o={1,plan.native_color_format,plan.native_depth_format,plan.native_samples,q->width,q->height,(size_t)plan.total_bytes,(size_t)plan.readback_charge};
 enum ssx3_gpu_gl_status s=ssx3_gpu_gl_surface_resource_create(f->lower,&r->lower,&o);value=backend(f,s);
 if(!r->lower){free(r);return value;}
 r->next=f->resources;f->resources=r;f->info.resources++;f->info.charged_gpu_bytes+=(size_t)plan.total_bytes;
 f->info.charged_readback_bytes+=(size_t)plan.readback_charge;*out=r;return value;
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_resource_info(ssx3_host_graphics_factory*p,ssx3_host_graphics_resource*q,struct ssx3_host_graphics_resource_info*out){
 ssx3_host_graphics_factory*f;struct ssx3_host_graphics_outcome r=enter(p,&f);if(r.code)return r;
 ssx3_host_graphics_resource*x=resource(f,q);if(!x)return result(SSX3_HOST_GRAPHICS_STALE);
 if(!out)return result(SSX3_HOST_GRAPHICS_ARGUMENT);
 struct ssx3_gpu_gl_resource_info i;enum ssx3_gpu_gl_status s=ssx3_gpu_gl_surface_resource_info(f->lower,x->lower,&i);if(s)return backend(f,s);
 if(i.device_lost)revoke_native(f);
 struct ssx3_host_graphics_resource_info v={0};v.device_lost=i.device_lost;v.factory_generation=f->info.generation;v.resource_generation=i.resource_generation;
 memcpy(v.color_generation,i.color_generation,sizeof v.color_generation);v.depth_generation=i.depth_generation;

 v.content_epoch=i.content_epoch;memcpy(v.color_content_epoch,i.color_content_epoch,sizeof v.color_content_epoch);
 v.depth_content_epoch=i.depth_content_epoch;v.draw_generation=i.draw_generation;
 memcpy(v.color_initialized,i.color_initialized,sizeof v.color_initialized);v.depth_initialized=i.depth_initialized;
 v.pixel_defined=i.pixel_defined;v.pixel_oracle_checked=i.pixel_oracle_checked;v.source_transport_completed=i.source_transport_completed;v.present_content_policy=i.present_content_policy;
 v.publication=i.publication_id;v.clear_generation=i.clear_generation;v.ready=i.ready;v.closing=i.closing;v.views=i.views;
 v.color_live=i.color_live;v.depth_live=i.depth_live;v.framebuffers_live=i.framebuffers_live;
 v.color_views_live=i.color_views_live;v.depth_view_live=i.depth_view_live;v.readback_ready=i.readback_ready;
 v.readback_color=i.readback_color;v.gpu_state_uncertain=i.gpu_state_uncertain;
 v.actual_color_format=i.actual_color_format;v.actual_depth_format=i.actual_depth_format;
 v.depth_readback_conversion=i.depth_readback_conversion;v.actual_allocation_bytes=i.actual_allocation_bytes;
 v.actual_staging_bytes=i.actual_staging_bytes;v.pending_operation=i.pending_operation;v.pending_submission=i.pending_submission;v.pending_attempt=i.pending_attempt;v.plan=x->plan;v.first_error=i.first_error;*out=v;return r;
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_clear(ssx3_host_graphics_factory*p,ssx3_host_graphics_resource*q,const struct ssx3_host_graphics_clear*c){
 ssx3_host_graphics_factory*f;struct ssx3_host_graphics_outcome r=enter(p,&f);if(r.code)return r;
 ssx3_host_graphics_resource*x=resource(f,q);if(!x)return result(SSX3_HOST_GRAPHICS_STALE);
 if(x->loading)return result(SSX3_HOST_GRAPHICS_BUSY);
 if(!c)return result(SSX3_HOST_GRAPHICS_ARGUMENT);
 const struct ssx3_gpu_gl_resource_clear clear={c->color_index,{c->rgba[0],c->rgba[1],c->rgba[2],c->rgba[3]},c->depth,c->stencil};
 return backend(f,ssx3_gpu_gl_surface_resource_clear(f->lower,x->lower,&clear));
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_clear_depth(ssx3_host_graphics_factory*p,ssx3_host_graphics_resource*q,uint32_t color){
 ssx3_host_graphics_factory*f;struct ssx3_host_graphics_outcome r=enter(p,&f);if(r.code)return r;
 ssx3_host_graphics_resource*x=resource(f,q);if(!x)return result(SSX3_HOST_GRAPHICS_STALE);
 if(x->loading)return result(SSX3_HOST_GRAPHICS_BUSY);
 return backend(f,ssx3_gpu_gl_surface_resource_clear_depth(f->lower,x->lower,color));
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_import_initial(
 ssx3_host_graphics_factory*p,ssx3_host_graphics_resource*q,uint32_t color,const void*rgba,size_t bytes){
 ssx3_host_graphics_factory*f;struct ssx3_host_graphics_outcome r=enter(p,&f);if(r.code)return r;
 ssx3_host_graphics_resource*x=resource(f,q);if(!x)return result(SSX3_HOST_GRAPHICS_STALE);
 if(x->loading)return result(SSX3_HOST_GRAPHICS_BUSY);
 return backend(f,ssx3_gpu_gl_surface_resource_import_initial(f->lower,x->lower,color,rgba,bytes));
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_present_acquire(ssx3_host_graphics_factory *p,ssx3_host_graphics_resource *q,uint32_t color,struct ssx3_gpu_present_loan *loan){
 ssx3_host_graphics_factory *f;struct ssx3_host_graphics_outcome v=enter(p,&f);if(v.code)return v;
 ssx3_host_graphics_resource *r=resource(f,q);if(!r)return result(SSX3_HOST_GRAPHICS_STALE);
 if(r->loading)return result(SSX3_HOST_GRAPHICS_BUSY);
 return backend(f,ssx3_gpu_gl_surface_present_acquire(f->lower,r->lower,color,loan));
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_present_release(ssx3_host_graphics_factory *p,struct ssx3_gpu_present_loan *loan){
 ssx3_host_graphics_factory *f;struct ssx3_host_graphics_outcome v=enter(p,&f);if(v.code)return v;
 if(!loan||loan->surface!=f->lower)return result(SSX3_HOST_GRAPHICS_STALE);
 return backend(f,ssx3_gpu_gl_surface_present_release(loan));
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_readback(ssx3_host_graphics_factory*p,ssx3_host_graphics_resource*q,uint32_t color){
 ssx3_host_graphics_factory*f;struct ssx3_host_graphics_outcome r=enter(p,&f);if(r.code)return r;
 ssx3_host_graphics_resource*x=resource(f,q);if(!x)return result(SSX3_HOST_GRAPHICS_STALE);
 if(x->loading)return result(SSX3_HOST_GRAPHICS_BUSY);
 return backend(f,ssx3_gpu_gl_surface_resource_readback(f->lower,x->lower,color));
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_retain(ssx3_host_graphics_factory*p,ssx3_host_graphics_resource*q,uint32_t role,struct ssx3_host_graphics_view*out){
 ssx3_host_graphics_factory*f;struct ssx3_host_graphics_outcome value=enter(p,&f);if(value.code)return value;
 ssx3_host_graphics_resource*r=resource(f,q);if(!r)return result(SSX3_HOST_GRAPHICS_STALE);
 if(r->loading)return result(SSX3_HOST_GRAPHICS_BUSY);
 if(role<1||role>3)return result(SSX3_HOST_GRAPHICS_PROFILE);
 const struct ssx3_host_graphics_view zero={0};if(!out||memcmp(out,&zero,sizeof zero))return result(SSX3_HOST_GRAPHICS_ARGUMENT);
 unsigned i=0;while(i<16&&r->views[i].slot)i++;
 if(i==16||f->next_lease==UINT64_MAX)return result(SSX3_HOST_GRAPHICS_LIMIT);
 struct ssx3_gpu_gl_resource_info info;enum ssx3_gpu_gl_status s=ssx3_gpu_gl_surface_resource_info(f->lower,r->lower,&info);if(s)return backend(f,s);
 if(info.device_lost)revoke_native(f);
 struct factory_view*v=&r->views[i];s=ssx3_gpu_gl_surface_resource_retain(f->lower,r->lower,&v->lower);if(s)return backend(f,s);
 v->slot=out;v->exact=(struct ssx3_host_graphics_view){.factory_generation=f->info.generation,.resource_generation=info.resource_generation,
 .subresource_generation=role==3?info.depth_generation:info.color_generation[role-1],.publication=info.publication_id,.lease_id=f->next_lease++,
 .role=role,.ready=info.ready,.readback_available=info.readback_ready&&(role==3?v->lower.depth_stencil_bytes!=0:info.readback_color==role-1),
 .native_format=role==3?r->plan.native_depth_format:r->plan.native_color_format,.width=r->plan.config.width,.height=r->plan.config.height,
 .row_stride=r->plan.pitch,.bytes=(size_t)r->plan.surface_bytes,
 .actual_color_format=info.actual_color_format,.actual_depth_format=info.actual_depth_format,
 .depth_readback_conversion=info.depth_readback_conversion,.actual_allocation_bytes=info.actual_allocation_bytes,
 .actual_staging_bytes=info.actual_staging_bytes,.plan=r->plan};
 *out=v->exact;f->info.views++;return value;
}
static struct factory_view*view(ssx3_host_graphics_factory*f,const struct ssx3_host_graphics_view*p,ssx3_host_graphics_resource**owner){
 for(ssx3_host_graphics_resource*r=f->resources;r;r=r->next)for(unsigned i=0;i<16;i++)if(r->views[i].slot==p&&!memcmp(p,&r->views[i].exact,sizeof*p)){
  *owner=r;return &r->views[i];}return NULL;
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_copy(ssx3_host_graphics_factory*p,const struct ssx3_host_graphics_view*v,
 uint32_t plane,size_t offset,void*out,size_t bytes,size_t*copied){
 ssx3_host_graphics_factory*f;struct ssx3_host_graphics_outcome result_value=enter(p,&f);if(result_value.code)return result_value;
 if(!copied)return result(SSX3_HOST_GRAPHICS_ARGUMENT);
 *copied=0;
 if(!v)return result(SSX3_HOST_GRAPHICS_ARGUMENT);
 ssx3_host_graphics_resource*r=NULL;struct factory_view*held=view(f,v,&r);if(!held)return result(SSX3_HOST_GRAPHICS_STALE);
 if(v->present_content_policy==SSX3_LOADING_FIRST_UNDEFINED_CONTENT)return result(SSX3_HOST_GRAPHICS_PROFILE);
 if(!v->readback_available)return result(SSX3_HOST_GRAPHICS_NOT_READY);
 if(plane!=(v->role==3?SSX3_HOST_GRAPHICS_PLANE_DEPTH24_STENCIL8:SSX3_HOST_GRAPHICS_PLANE_RGBA8))return result(SSX3_HOST_GRAPHICS_PROFILE);
 return backend(f,ssx3_gpu_gl_surface_resource_copy(f->lower,r->lower,&held->lower,plane,offset,out,bytes,copied));
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_release(ssx3_host_graphics_factory*p,struct ssx3_host_graphics_view*v){
 ssx3_host_graphics_factory*f;struct ssx3_host_graphics_outcome value=enter(p,&f);if(value.code)return value;
 if(!v)return result(SSX3_HOST_GRAPHICS_ARGUMENT);
 ssx3_host_graphics_resource*r=NULL;struct factory_view*held=view(f,v,&r);if(!held)return result(SSX3_HOST_GRAPHICS_STALE);
 enum ssx3_gpu_gl_status s=ssx3_gpu_gl_surface_resource_release(f->lower,r->lower,&held->lower);if(s)return backend(f,s);
 memset(v,0,sizeof*v);memset(held,0,sizeof*held);f->info.views--;value.release_consumed=1;return value;
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_resource_destroy(ssx3_host_graphics_factory*p,ssx3_host_graphics_resource**out){
 ssx3_host_graphics_factory*f;struct ssx3_host_graphics_outcome value=enter(p,&f);if(value.code)return value;
 ssx3_host_graphics_resource*r=out?resource(f,*out):NULL;if(!r||r->slot!=out)return result(SSX3_HOST_GRAPHICS_STALE);
 struct ssx3_gpu_gl_resource_info info={0};
 enum ssx3_gpu_gl_status s=ssx3_gpu_gl_surface_resource_info(f->lower,r->lower,&info);if(s)return backend(f,s);
 /* Existing views forbid even settling a pending command. Discard settles
    only this exact retained submission; it never replays the operation. */
 if(info.device_lost)revoke_native(f);
 if(r->loading)return result(SSX3_HOST_GRAPHICS_BUSY);
 if(info.views)return result(SSX3_HOST_GRAPHICS_BUSY);
 s=ssx3_gpu_gl_surface_resource_discard_pending(f->lower,r->lower);value=backend(f,s);if(s)return value;
 struct ssx3_host_graphics_outcome discarded=value;
 s=ssx3_gpu_gl_surface_resource_destroy(f->lower,&r->lower);value=backend(f,s);
 /* This factory call contains two lower diagnostic epochs. Preserve the
    latest actual wait from its discard when subsequent destruction waited
    for nothing; never copy an unrelated prior request's cached report. */
 if(!value.cause.has_retirement_result&&discarded.cause.has_retirement_result){
  value.cause.retirement_result=discarded.cause.retirement_result;value.cause.has_retirement_result=1;
 }
 if(s)return value;
 ssx3_host_graphics_resource**at=&f->resources;while(*at!=r)at=&(*at)->next;*at=r->next;
 f->info.resources--;f->info.charged_gpu_bytes-=(size_t)r->plan.total_bytes;f->info.charged_readback_bytes-=(size_t)r->plan.readback_charge;
 free(r);*out=NULL;value.release_consumed=1;return value;
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_destroy(ssx3_host_graphics_factory**out){
 if(!main_thread())return result(SSX3_HOST_GRAPHICS_THREAD);
 ssx3_host_graphics_factory*f=out?find(*out):NULL;if(!f||f->slot!=out)return result(SSX3_HOST_GRAPHICS_STALE);
 if(f->info.resources||f->info.views||f->info.parent_views)return result(SSX3_HOST_GRAPHICS_BUSY);
 revoke_native(f);f->info.closing=1;
 /* Snapshot the first native cause before positive lower teardown consumes
    its CPU owner. Cleanup OK means disposal, never restored GPU operation. */
 struct ssx3_host_graphics_outcome r=backend(f,SSX3_GPU_GL_OK);
 /* A new factory cleanup request must not inherit the previous child's
    wait report. This private lower owner exposes no frame submissions and
    resources0 proves every child/discard has already retired. Positive
    parent consumption therefore has no new wait to report; a refusal keeps
    the lower owner and returns its fresh request diagnostic below. */
 r.cause.retirement_result=0;r.cause.has_retirement_result=0;
 if(f->lower){enum ssx3_gpu_gl_status s=ssx3_gpu_gl_surface_destroy(&f->lower);if(s)return backend(f,s);}
 ssx3_host_graphics_factory**at=&factories;while(*at!=f)at=&(*at)->next;*at=f->next;
 factory_count--;free(f);*out=NULL;r.release_consumed=1;return r;
}

struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_viewport(
 ssx3_host_graphics_factory *p,ssx3_host_graphics_resource *child,
 const struct ssx3_gpu_gl_viewport_request *q,struct ssx3_gpu_gl_viewport_receipt *out){
 ssx3_host_graphics_factory *f;struct ssx3_host_graphics_outcome o=enter(p,&f);if(o.code)return o;
 ssx3_host_graphics_resource *r=resource(f,child);if(!r)return result(SSX3_HOST_GRAPHICS_STALE);
 if(r->loading)return result(SSX3_HOST_GRAPHICS_BUSY);
 if(!f->info.ready||f->info.closing)return result(SSX3_HOST_GRAPHICS_STATE);
 return backend(f,ssx3_gpu_gl_surface_resource_viewport(f->lower,r->lower,q,out));
}

/* Only the original registered owner may mutate a loading-bound bundle. */
static int loading_reg(ssx3_host_graphics_factory *f,ssx3_host_graphics_resource *r,const struct ssx3_loading_registration *reg){
 return reg&&reg->owner&&reg->original_slot&&reg->generation&&reg->request_slots==8&&
 reg->factory_generation==f->info.generation&&reg->resource_generation&&reg->native_current&&
 reg->native_current(reg->opaque,reg)&&r->loading==reg;
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_loading_bind(ssx3_host_graphics_factory *p,ssx3_host_graphics_resource *child,const struct ssx3_loading_registration *reg){
 ssx3_host_graphics_factory *f;struct ssx3_host_graphics_outcome o=enter(p,&f);if(o.code)return o;
 ssx3_host_graphics_resource *r=resource(f,child);if(!r)return result(SSX3_HOST_GRAPHICS_STALE);
 if(r->loading)return result(SSX3_HOST_GRAPHICS_BUSY);
 struct ssx3_host_graphics_resource_info i={0};o=ssx3_host_graphics_factory_resource_info(f,r,&i);if(o.code)return o;
 if(!reg||!reg->owner||!reg->original_slot||!reg->generation||reg->request_slots!=8||reg->factory_generation!=f->info.generation||reg->resource_generation!=i.resource_generation||!reg->native_current||!reg->native_current(reg->opaque,reg))return result(SSX3_HOST_GRAPHICS_STALE);
 o=backend(f,ssx3_gpu_gl_surface_resource_loading_bind(f->lower,r->lower,reg));if(!o.code)r->loading=reg;return o;
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_loading_unbind(ssx3_host_graphics_factory *p,ssx3_host_graphics_resource *child,const struct ssx3_loading_registration *reg){
 ssx3_host_graphics_factory *f;struct ssx3_host_graphics_outcome o=enter(p,&f);if(o.code)return o;
 ssx3_host_graphics_resource *r=resource(f,child);if(!r||r->loading!=reg)return result(SSX3_HOST_GRAPHICS_STALE);
 o=backend(f,ssx3_gpu_gl_surface_resource_loading_unbind(f->lower,r->lower,reg));if(!o.code){r->loading=NULL;r->loading_token=0;}return o;
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_loading_opcode(ssx3_host_graphics_factory *p,ssx3_host_graphics_resource *child,const struct ssx3_loading_registration *reg,uint64_t token,const SourceOpcodeFrameRequest *q,const struct ssx3_loading_material_view m[2],struct ssx3_loading_native_receipt *out){
 ssx3_host_graphics_factory *f;struct ssx3_host_graphics_outcome o=enter(p,&f);if(o.code)return o;
 ssx3_host_graphics_resource *r=resource(f,child);if(!r||!loading_reg(f,r,reg)||!token||!q||!out)return result(SSX3_HOST_GRAPHICS_STALE);
 if(r->loading_token&&r->loading_token!=token)return result(SSX3_HOST_GRAPHICS_BUSY);
 r->loading_token=token;return backend(f,ssx3_gpu_gl_surface_resource_loading_opcode(f->lower,r->lower,reg,token,q,m,out));
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_loading_resume(ssx3_host_graphics_factory *p,ssx3_host_graphics_resource *child,const struct ssx3_loading_registration *reg,uint64_t token,struct ssx3_loading_native_receipt *out){
 ssx3_host_graphics_factory *f;struct ssx3_host_graphics_outcome o=enter(p,&f);if(o.code)return o;
 ssx3_host_graphics_resource *r=resource(f,child);if(!r||r->loading!=reg||r->loading_token!=token||!out)return result(SSX3_HOST_GRAPHICS_STALE);
 return backend(f,ssx3_gpu_gl_surface_resource_loading_resume(f->lower,r->lower,reg,token,out));
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_loading_discard(ssx3_host_graphics_factory *p,ssx3_host_graphics_resource *child,const struct ssx3_loading_registration *reg,uint64_t token){
 ssx3_host_graphics_factory *f;struct ssx3_host_graphics_outcome o=enter(p,&f);if(o.code)return o;
 ssx3_host_graphics_resource *r=resource(f,child);if(!r||r->loading!=reg||r->loading_token!=token)return result(SSX3_HOST_GRAPHICS_STALE);
 o=backend(f,ssx3_gpu_gl_surface_resource_loading_discard(f->lower,r->lower,reg,token));if(!o.code)r->loading_token=0;return o;
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_loading_transport_retain(ssx3_host_graphics_factory *p,ssx3_host_graphics_resource *child,const struct ssx3_loading_registration *reg,uint64_t token,struct ssx3_host_graphics_view *out){
 ssx3_host_graphics_factory *f;struct ssx3_host_graphics_outcome o=enter(p,&f);if(o.code)return o;
 ssx3_host_graphics_resource *r=resource(f,child);if(!r||r->loading!=reg||r->loading_token!=token)return result(SSX3_HOST_GRAPHICS_STALE);
 const struct ssx3_host_graphics_view z={0};if(!out||memcmp(out,&z,sizeof z))return result(SSX3_HOST_GRAPHICS_ARGUMENT);
 unsigned n=0;while(n<16&&r->views[n].slot)n++;if(n==16||f->next_lease==UINT64_MAX)return result(SSX3_HOST_GRAPHICS_LIMIT);
 struct factory_view *v=&r->views[n];enum ssx3_gpu_gl_status s=ssx3_gpu_gl_surface_resource_loading_transport_retain(f->lower,r->lower,reg,token,&v->lower);if(s)return backend(f,s);
 struct ssx3_gpu_gl_resource_info i={0};s=ssx3_gpu_gl_surface_resource_info(f->lower,r->lower,&i);
 if(s){/* Stable lower view is retained for exact release even if metadata fails. */o=backend(f,s);}
 v->slot=out;v->exact=(struct ssx3_host_graphics_view){.factory_generation=f->info.generation,.resource_generation=reg->resource_generation,.subresource_generation=i.color_generation[i.readback_color],.publication=i.publication_id,.lease_id=f->next_lease++,.role=i.readback_color+1,.ready=i.ready,.readback_available=1,.native_format=r->plan.native_color_format,.width=r->plan.config.width,.height=r->plan.config.height,.row_stride=r->plan.pitch,.bytes=r->plan.surface_bytes,.present_content_policy=i.present_content_policy,.pixel_defined=i.pixel_defined,.source_transport_completed=i.source_transport_completed,.content_epoch=i.content_epoch,.depth_content_epoch=i.depth_content_epoch,.draw_generation=i.draw_generation,.plan=r->plan};
 memcpy(v->exact.color_content_epoch,i.color_content_epoch,sizeof v->exact.color_content_epoch);*out=v->exact;f->info.views++;return o;
}
struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_loading_transport_copy(ssx3_host_graphics_factory *p,const struct ssx3_host_graphics_view *v,const struct ssx3_loading_registration *reg,uint64_t token,uint64_t offset,void *out,size_t bytes,size_t *copied){
 ssx3_host_graphics_factory *f;struct ssx3_host_graphics_outcome o=enter(p,&f);if(o.code)return o;
 ssx3_host_graphics_resource *r=NULL;struct factory_view *held=v?view(f,v,&r):NULL;
 if(!held||r->loading!=reg||r->loading_token!=token||!copied||offset>SIZE_MAX)return result(SSX3_HOST_GRAPHICS_STALE);
 return backend(f,ssx3_gpu_gl_surface_resource_loading_transport_copy(f->lower,r->lower,reg,token,&held->lower,(size_t)offset,out,bytes,copied));
}

struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_texture(ssx3_host_graphics_factory*p,const struct ssx3_texture_request*q){
 ssx3_host_graphics_factory*f;struct ssx3_host_graphics_outcome r=enter(p,&f);if(r.code)return r;
 if(!q)return result(SSX3_HOST_GRAPHICS_ARGUMENT);
 int cleanup=q->action==SSX3_TEXTURE_DISCARD||q->action==SSX3_TEXTURE_UNBIND;
 if(!cleanup&&(!f->info.ready||f->info.closing||!ssx3_host_graphics_factory_native_current(f)))
  return result(SSX3_HOST_GRAPHICS_NOT_READY);
 enum ssx3_gpu_gl_status st;
 switch(q->action){
 case SSX3_TEXTURE_PREPARE:st=ssx3_gpu_gl_surface_texture_prepare(f->lower,q->stage,q->width,q->height,q->rgba,q->bytes);break;
 case SSX3_TEXTURE_COMMIT:st=ssx3_gpu_gl_surface_texture_commit(f->lower,q->stage);break;
 case SSX3_TEXTURE_DISCARD:st=ssx3_gpu_gl_surface_texture_discard(f->lower,q->stage);break;
 case SSX3_TEXTURE_UNBIND:st=ssx3_gpu_gl_surface_texture_unbind(f->lower,q->stage);break;
#ifdef SSX3_TEXTURE_TEST
 case SSX3_TEXTURE_READBACK:st=ssx3_gpu_gl_surface_texture_readback(f->lower,q->stage,(void*)q->rgba,q->bytes);break;
#endif
 default:return result(SSX3_HOST_GRAPHICS_ARGUMENT);
 }
 return backend(f,st);
}

struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_device_state(ssx3_host_graphics_factory*p,struct ssx3_gpu_device_state*out){
 ssx3_host_graphics_factory*f;struct ssx3_host_graphics_outcome r=enter(p,&f);if(r.code)return r;
 if(!out)return result(SSX3_HOST_GRAPHICS_ARGUMENT);
 return backend(f,ssx3_gpu_gl_surface_device_state(f->lower,out));
}

struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_draw(ssx3_host_graphics_factory*p,ssx3_host_graphics_resource*q,uint32_t color,uint32_t stage,const struct ssx3_vk_runtime_draw_request*request,int resume){
 ssx3_host_graphics_factory*f;struct ssx3_host_graphics_outcome r=enter(p,&f);if(r.code)return r;
 ssx3_host_graphics_resource*x=resource(f,q);if(!x)return result(SSX3_HOST_GRAPHICS_STALE);
 if(x->loading)return result(SSX3_HOST_GRAPHICS_BUSY);
 if((!resume||resume==3)&&(!f->info.ready||f->info.closing||!ssx3_host_graphics_factory_native_current(f)))return result(SSX3_HOST_GRAPHICS_NOT_READY);
 if(resume==3)return backend(f,ssx3_gpu_gl_surface_resource_draw_flush(f->lower,x->lower));
 if(resume==2)return backend(f,ssx3_gpu_gl_surface_resource_discard_pending(f->lower,x->lower));
 return backend(f,resume?ssx3_gpu_gl_surface_resource_draw_resume(f->lower,x->lower):ssx3_gpu_gl_surface_resource_draw_begin(f->lower,x->lower,color,stage,request));
}

struct ssx3_host_graphics_outcome ssx3_host_graphics_factory_draw_readback(ssx3_host_graphics_factory*p,ssx3_host_graphics_resource*q,uint32_t color,void*rgba,void*depth,size_t bytes){
 ssx3_host_graphics_factory*f;struct ssx3_host_graphics_outcome r=enter(p,&f);if(r.code)return r;
 ssx3_host_graphics_resource*x=resource(f,q);if(!x)return result(SSX3_HOST_GRAPHICS_STALE);
 if(!f->info.ready||f->info.closing||!ssx3_host_graphics_factory_native_current(f))return result(SSX3_HOST_GRAPHICS_NOT_READY);
 if(x->loading)return result(SSX3_HOST_GRAPHICS_BUSY);
 enum ssx3_gpu_gl_status st=ssx3_gpu_gl_surface_resource_readback(f->lower,x->lower,color);
 if(!st)st=ssx3_gpu_gl_surface_resource_copy_actual(f->lower,x->lower,color,rgba,depth,bytes);
 return backend(f,st);
}

enum ssx3_vk_status ssx3_host_graphics_factory_native_image(ssx3_host_graphics_factory *p,
                                                            ssx3_host_graphics_resource *current,
                                                            struct ssx3_native_image_call *q)
{
 if(!q)return SSX3_VK_ARGUMENT;
 ssx3_host_graphics_factory *f=NULL;struct ssx3_host_graphics_outcome entry=enter(p,&f);
 if(entry.code) return entry.code==SSX3_HOST_GRAPHICS_THREAD?SSX3_VK_THREAD:SSX3_VK_NOT_READY;
 int cleanup=ssx3_native_image_call_is_cleanup(q);
 if(!cleanup&&!ssx3_host_graphics_factory_native_current(f))return SSX3_VK_NOT_READY;
 ssx3_host_graphics_resource *r=resource(f,current);
 if(q->operation==SSX3_IMAGE_ADOPT_DEFAULT&&!r)return SSX3_VK_NOT_READY;
 return ssx3_gpu_gl_surface_native_image(f->lower,r?r->lower:NULL,q);
}
