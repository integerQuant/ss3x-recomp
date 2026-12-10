#define _GNU_SOURCE
#include "host_graphics_service.h"
#include <pthread.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <limits.h>
#include <stdatomic.h>

struct service_job {
 int active,resource_hold,partial_factory,partial_resource;
 int loading,pending,loading_started;uint64_t token;
 ssx3_graphics_job_work work;
 const SourceOpcodeFrameRequest *prepared;
 struct ssx3_loading_material_view materials[2];
 struct ssx3_loading_native_receipt loading_receipt;
 struct ssx3_host_graphics_outcome loading_outcome;
 ssx3_graphics_job_ticket ticket;
 struct ssx3_host_graphics_parent_view parent;
 ssx3_graphics_job_result_view result_view;
 struct ssx3_host_graphics_view source_view;
 struct ssx3_gpu_present_loan image_loan;unsigned image_exposed,present_ready;
 struct ssx3_graphics_service_readback metadata;
 struct ssx3_graphics_service_readback *external;
};
struct ssx3_graphics_service_resource_loan {
 ssx3_graphics_service_resource_loan **owner;
 struct ssx3_host_graphics_service *service;
 struct ssx3_host_graphics_parent_view parent;
 ssx3_graphics_service_resource_loan_info info;
 atomic_uint live;
};
struct ssx3_host_graphics_service {
 ssx3_host_graphics_service **owner;
 pthread_t creator;
 uint64_t generation,factory_generation,resource_generation;
 uint32_t closing,resource_holds,cleanup_only,reset_failed;
 ssx3_graphics_jobs_outcome construction_cause,last_cleanup_cause;
 struct ssx3_graphics_service_options options;
 ssx3_host_graphics_jobs *queue;
 struct ssx3_vk_context *shared;
 ssx3_host_graphics_factory *factory;
 ssx3_host_graphics_resource *resources[2];
 unsigned selected,change_active,change_ready,change_old,change_cancelled;uint64_t change_cancel_generation,change_old_generation;struct ssx3_host_graphics_configuration change_request;struct ssx3_host_graphics_outcome change_error;
 unsigned char *scratch;
 struct service_job jobs[SSX3_GRAPHICS_JOBS_MAX_CAPACITY];
 const struct ssx3_loading_registration *loading;
 uint32_t loan_live; uint64_t next_loan;
 struct ssx3_graphics_service_resource_loan loans[16];
};
int ssx3_host_graphics_service_native_current(const ssx3_host_graphics_service *s){
 return s&&s->owner&&*s->owner==s&&s->factory&&ssx3_host_graphics_factory_native_current(s->factory);
}
static uint64_t next_generation;
static struct ssx3_graphics_service_outcome outcome(enum ssx3_graphics_service_code c) {
 struct ssx3_graphics_service_outcome o={0};o.code=c;return o;
}
static int main_thread(void) {return (pid_t)syscall(SYS_gettid)==getpid();}
static int owner(ssx3_host_graphics_service *s) {
 return s && main_thread() && pthread_equal(s->creator,pthread_self());
}
static struct ssx3_graphics_service_outcome queue_out(ssx3_graphics_jobs_outcome q) {
 struct ssx3_graphics_service_outcome o=outcome(q.code==SSX3_GRAPHICS_JOBS_OK?SSX3_GRAPHICS_SERVICE_OK:SSX3_GRAPHICS_SERVICE_QUEUE);
 o.queue=q;return o;
}
static struct ssx3_graphics_service_outcome factory_out(struct ssx3_host_graphics_outcome f) {
 struct ssx3_graphics_service_outcome o=outcome(f.code==SSX3_HOST_GRAPHICS_OK?SSX3_GRAPHICS_SERVICE_OK:SSX3_GRAPHICS_SERVICE_FACTORY);
 o.factory=f;return o;
}
static int same_ticket(const ssx3_graphics_job_ticket *a,const ssx3_graphics_job_ticket *b) {
 return a->queue_generation==b->queue_generation && a->producer_generation==b->producer_generation &&
 a->job_generation==b->job_generation && a->slot==b->slot && !a->reserved && !b->reserved;
}
static int zero_bytes(const void *p,size_t n) {
 const unsigned char *b=p;for(size_t i=0;i<n;i++)if(b[i])return 0;return 1;
}
static struct service_job *job_for(ssx3_host_graphics_service *s,const ssx3_graphics_job_ticket *t) {
 if(!t || t->slot>=s->options.queue.capacity)return NULL;
 struct service_job *j=&s->jobs[t->slot];return j->active&&same_ticket(&j->ticket,t)?j:NULL;
}
static void set64(uint32_t *p,uint64_t n){p[0]=(uint32_t)n;p[1]=(uint32_t)(n>>32);}
/* Call only at the corresponding SDK effect/cleanup return. CPU getters,
 * retained-copy/release APIs intentionally preserve Q1's diagnostic cache and
 * must never be described as performing a new fence wait. */
static void effect_report(ssx3_graphics_job_result *r,struct ssx3_host_graphics_outcome f){
 r->sdk_error=f.cause.vk_result;r->sdk_error_valid=f.cause.has_vk_result;
 r->flags=(uint32_t)f.backend_status;
 if(f.cause.has_retirement_result){
  r->cleanup_stage=SSX3_GPU_GL_WAIT;r->cleanup_sdk_error=f.cause.retirement_result;r->cleanup_sdk_error_valid=1;
 }
}
static void failure(ssx3_graphics_job_result *r,struct ssx3_host_graphics_outcome f) {
 r->code=0x100u+(uint32_t)f.code;r->stage=(uint32_t)f.cause.stage;
 r->flags=(uint32_t)f.backend_status;
 r->sdk_error=f.cause.vk_result;r->sdk_error_valid=f.cause.has_vk_result;
}
static int valid_request(ssx3_host_graphics_service *s,const ssx3_graphics_job_request *r) {
 uint32_t used=0;
 if(s->reset_failed||r->schema!=SSX3_GRAPHICS_SERVICE_V1)return 0;
 if(s->loading&&r->operation!=SSX3_GRAPHICS_SERVICE_SOURCE_OPCODE_FRAME)return 0;
 switch(r->operation){
 case SSX3_GRAPHICS_SERVICE_SOURCE_OPCODE_FRAME:used=5;
  if(!s->loading||r->parent_generation!=s->factory_generation||r->resource_generation!=s->resource_generation||r->arguments[0]!=1||!r->correlation||r->correlation!=((uint64_t)r->arguments[1]|(uint64_t)r->arguments[2]<<32)||r->arguments[3]<1||r->arguments[3]>11||r->arguments[4]>1)return 0;
  break;
 case SSX3_GRAPHICS_SERVICE_CREATE_FACTORY:
  if(r->parent_generation||r->resource_generation)return 0;
  break;
 case SSX3_GRAPHICS_SERVICE_CREATE_RESOURCE:used=5;
  if(!s->factory_generation||r->parent_generation!=s->factory_generation||r->resource_generation)return 0;
  break;
 case SSX3_GRAPHICS_SERVICE_CLEAR:used=3; /* native depth1.0 */
  if(r->arguments[0]>1||r->arguments[2]>255)return 0;
  if(!s->resource_generation||r->parent_generation!=s->factory_generation||r->resource_generation!=s->resource_generation)return 0;
  break;
 case SSX3_GRAPHICS_SERVICE_CLEAR_DEPTH:used=1;
  if(r->arguments[0]>1)return 0;
  if(!s->resource_generation||r->parent_generation!=s->factory_generation||r->resource_generation!=s->resource_generation)return 0;
  break;
 case SSX3_GRAPHICS_SERVICE_PRESENT_IMAGE:
 case SSX3_GRAPHICS_SERVICE_READBACK:used=1;
  if(r->arguments[0]>1)return 0;
  if(!s->resource_generation||r->parent_generation!=s->factory_generation||r->resource_generation!=s->resource_generation)return 0;
  break;
 case SSX3_GRAPHICS_SERVICE_DESTROY_RESOURCE:
  if(r->parent_generation!=s->factory_generation||!r->resource_generation||
     (r->resource_generation!=s->resource_generation&&!(s->change_cancelled&&(r->resource_generation==s->change_old_generation||r->resource_generation==s->change_cancel_generation))))return 0;
  break;
 case SSX3_GRAPHICS_SERVICE_DESTROY_FACTORY:
  if(!s->factory_generation||r->parent_generation!=s->factory_generation||r->resource_generation)return 0;
  break;
 default:return 0;
 }
 for(uint32_t n=used;n<16;n++)if(r->arguments[n])return 0;
 return 1;
}
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_create(
 ssx3_host_graphics_service **slot,const struct ssx3_graphics_service_options *o) {
 if(!slot||*slot||!o)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);
 if(!main_thread())return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 if(o->version!=1||(!o->factory.maximum_resources||o->factory.maximum_resources>2)||o->queue.views_per_job<2 ||
 o->queue.capacity>SSX3_HOST_GRAPHICS_FACTORY_VIEWS||
 o->queue.result_bytes_per_job<UINT64_C(640)*480*4||o->queue.result_bytes_per_job>SIZE_MAX||next_generation==UINT64_MAX)
 return outcome(SSX3_GRAPHICS_SERVICE_RANGE);
 ssx3_host_graphics_service *s=calloc(1,sizeof(*s));
 if(!s)return outcome(SSX3_GRAPHICS_SERVICE_RESOURCES);
 /* Child may publish an actual cleanup-only owner on construction error.
    Its original &s->queue slot and parent must already have real lifetime. */
 s->owner=slot;s->creator=pthread_self();s->generation=++next_generation;s->options=*o;
 for(unsigned n=0;n<16;n++)atomic_init(&s->loans[n].live,0);
 ssx3_graphics_jobs_outcome q=ssx3_host_graphics_jobs_create(&s->queue,&o->queue);
 s->construction_cause=q;
 if(q.code){
  if(s->queue){s->cleanup_only=1;s->closing=1;*slot=s;}
  else{free(s->scratch);free(s);}
  return queue_out(q);
 }
 *slot=s;
 return outcome(SSX3_GRAPHICS_SERVICE_OK);
}
int ssx3_host_graphics_service_bind_shared_context(ssx3_host_graphics_service *s,struct ssx3_vk_context *shared)
{
 if(!s||!shared||!pthread_equal(s->creator,pthread_self())||s->factory||s->shared||s->closing||s->cleanup_only)return 0;
 s->shared=shared;return 1;
}
ssx3_graphics_jobs_outcome ssx3_host_graphics_service_producer_open(
 ssx3_host_graphics_service *s,ssx3_host_graphics_producer **p) {
 if(!s){ssx3_graphics_jobs_outcome q={SSX3_GRAPHICS_JOBS_ARGUMENT,0,0};return q;}
 if(s->cleanup_only){ssx3_graphics_jobs_outcome q={SSX3_GRAPHICS_JOBS_STATE,0,0};return q;}
 return ssx3_host_graphics_jobs_producer_open(s->queue,p);
}
ssx3_graphics_jobs_outcome ssx3_host_graphics_service_result_read(ssx3_host_graphics_service *s,
 const ssx3_graphics_job_result_view *v,uint64_t off,void *dst,size_t n) {
 if(!s){ssx3_graphics_jobs_outcome q={SSX3_GRAPHICS_JOBS_ARGUMENT,0,0};return q;}
 if(s->cleanup_only){ssx3_graphics_jobs_outcome q={SSX3_GRAPHICS_JOBS_STATE,0,0};return q;}
 return ssx3_host_graphics_jobs_result_read(s->queue,v,off,dst,n);
}
ssx3_graphics_jobs_outcome ssx3_host_graphics_service_result_release(ssx3_host_graphics_service *s,ssx3_graphics_job_result_view *v) {
 if(!s){ssx3_graphics_jobs_outcome q={SSX3_GRAPHICS_JOBS_ARGUMENT,0,0};return q;}
 if(s->cleanup_only){ssx3_graphics_jobs_outcome q={SSX3_GRAPHICS_JOBS_STATE,0,0};return q;}
 return ssx3_host_graphics_jobs_result_release(s->queue,v);
}
/* Called only for a positively executed operation, before publication. The
   original parent slot is stable in this exact queue job until real RETIRE. */
static void retain_job(ssx3_host_graphics_service *s,struct service_job *j,ssx3_graphics_job_result *r,int resource) {
 struct ssx3_host_graphics_outcome f=ssx3_host_graphics_factory_retain_parent(s->factory,&j->parent);
 if(f.code){failure(r,f);return;}
 if(resource){j->resource_hold=1;s->resource_holds++;}
}

static size_t execute_loading(ssx3_host_graphics_service *s,const ssx3_graphics_job_work *w,struct service_job *j,ssx3_graphics_job_result *r){
 const struct ssx3_loading_registration *reg=s->loading;struct ssx3_host_graphics_outcome f={0};size_t bytes=0;
 r->service_generation=s->generation;r->resource_generation=s->resource_generation;r->values[0]=7;set64(&r->values[7],s->factory_generation);
 if(!j->loading_started){
  j->loading=1;j->token=w->request.correlation;j->work=*w;
  if(!reg||!reg->native_current(reg->opaque,reg)||reg->resolve(reg->opaque,reg,j->token,&w->request,&j->prepared,j->materials)!=SSX3_LOADING_REGISTRY_OK||!j->prepared){
   fprintf(stderr,"SSX3_LOADING_FIRST_REFUSAL stage=resolve predicate=sealed_registered_request actual=0 required=1 token=%llu\n",(unsigned long long)j->token);
   r->code=SSX3_GRAPHICS_SERVICE_STALE;j->pending=0;f.code=SSX3_HOST_GRAPHICS_STALE;j->loading_outcome=f;
   if(reg)reg->publish(reg->opaque,reg,j->token,&w->ticket,&j->loading_receipt,&f);return 0;
  }
  retain_job(s,j,r,1);if(r->code){f.code=SSX3_HOST_GRAPHICS_STATE;j->loading_outcome=f;reg->publish(reg->opaque,reg,j->token,&w->ticket,&j->loading_receipt,&f);return 0;}
  j->loading_started=1;
  f=ssx3_host_graphics_factory_loading_opcode(s->factory,s->resources[s->selected],reg,j->token,j->prepared,j->materials,&j->loading_receipt);
 }else f=ssx3_host_graphics_factory_loading_resume(s->factory,s->resources[s->selected],reg,j->token,&j->loading_receipt);
 j->loading_outcome=f;
 if(f.code==SSX3_HOST_GRAPHICS_BUSY||f.backend_status==SSX3_GPU_GL_TIMEOUT){j->pending=1;return 0;}
 j->pending=0;effect_report(r,f);if(f.code)failure(r,f);
 struct ssx3_loading_native_receipt *receipt=&j->loading_receipt;
 receipt->service_generation=s->generation;receipt->factory_generation=s->factory_generation;
 receipt->queue_generation=w->ticket.queue_generation;receipt->producer_generation=w->ticket.producer_generation;
 receipt->job_generation=w->ticket.job_generation;receipt->queue_slot=w->ticket.slot;
 if(!f.code&&j->prepared->opcode==SSX3_LOADING_PRESENT_PREVIOUS){
  struct ssx3_host_graphics_view *v=&j->source_view;
  f=ssx3_host_graphics_factory_loading_transport_retain(s->factory,s->resources[s->selected],reg,j->token,v);
  size_t copied=0,expected=f.code?0:v->bytes;
  uint32_t source_width=v->width,source_height=v->height,source_stride=v->row_stride;
  if(!f.code&&expected>s->options.queue.result_bytes_per_job)r->code=SSX3_GRAPHICS_SERVICE_RANGE;
  if(!f.code&&!r->code&&!s->scratch){s->scratch=malloc((size_t)s->options.queue.result_bytes_per_job);if(!s->scratch)r->code=SSX3_GRAPHICS_SERVICE_RESOURCES;}
  if(!f.code&&!r->code)f=ssx3_host_graphics_factory_loading_transport_copy(s->factory,v,reg,j->token,0,s->scratch,expected,&copied);
  if(v->lease_id){struct ssx3_host_graphics_outcome released=ssx3_host_graphics_factory_release(s->factory,v);
   if(released.code){r->cleanup_stage=SSX3_GPU_GL_RELEASE;r->values[13]=released.code;if(!f.code)f=released;}}
  if(f.code)failure(r,f);else if(!r->code&&copied!=expected)r->code=SSX3_GRAPHICS_SERVICE_STATE;
  if(!r->code){
   const SourceOpcodeFrameRequest *q=j->prepared;struct ssx3_graphics_service_readback *m=&j->metadata;
   m->service_generation=s->generation;m->factory_generation=s->factory_generation;m->resource_generation=s->resource_generation;
   m->publication=receipt->readback_publication;m->subresource_generation=receipt->after.color_generation[q->color_index];
   m->clear_generation=receipt->after.clear_generation;m->ticket=w->ticket;
   m->width=source_width;m->height=source_height;m->row_stride=source_stride;m->color_index=q->color_index;m->bytes=copied;
   m->source_operation=7;m->source_opcode=q->opcode;m->frame_epoch=q->frame_epoch;m->source_bank_history_generation=q->source_bank_history_generation;
   m->content=receipt->after;m->present_content_policy=receipt->present_content_policy;
   m->pixel_defined=receipt->pixel_defined;m->pixel_oracle_checked=receipt->pixel_oracle_checked;m->source_transport_completed=receipt->source_transport_completed;
   r->values[1]=m->width;r->values[2]=m->height;r->values[3]=m->row_stride;r->values[4]=m->color_index;
   set64(&r->values[5],m->publication);set64(&r->values[9],m->subresource_generation);set64(&r->values[11],m->clear_generation);bytes=copied;
  }
 }
 if(r->code&&!f.code)f.code=SSX3_HOST_GRAPHICS_STATE;
 j->loading_outcome=f;
 reg->publish(reg->opaque,reg,j->token,&w->ticket,receipt,&f);
 return bytes;
}
static size_t execute(ssx3_host_graphics_service *s,const ssx3_graphics_job_work *w,struct service_job *j,ssx3_graphics_job_result *r) {
 const ssx3_graphics_job_request *q=&w->request;
 struct ssx3_host_graphics_outcome f={0};
 struct ssx3_host_graphics_resource_info ri={0};
 r->service_generation=s->generation;r->values[0]=q->operation;j->pending=0;
 if(!valid_request(s,q)){r->code=SSX3_GRAPHICS_SERVICE_ARGUMENT;return 0;}
 switch(q->operation){
 case SSX3_GRAPHICS_SERVICE_SOURCE_OPCODE_FRAME:return execute_loading(s,w,j,r);
 case SSX3_GRAPHICS_SERVICE_CREATE_FACTORY:{
  if(s->factory){r->code=SSX3_GRAPHICS_SERVICE_STATE;break;}
  f=ssx3_host_graphics_factory_create(&s->factory,s->shared,&s->options.factory);effect_report(r,f);
  if(f.code){j->partial_factory=s->factory!=NULL;break;}
  struct ssx3_host_graphics_factory_info info={0};
  f=ssx3_host_graphics_factory_get_info(s->factory,&info);
  if(f.code){j->partial_factory=1;break;}
  s->factory_generation=info.generation;retain_job(s,j,r,0);break;
 }
 case SSX3_GRAPHICS_SERVICE_CREATE_RESOURCE:{
  if(s->resources[s->selected]){r->code=SSX3_GRAPHICS_SERVICE_STATE;break;}
  struct ssx3_host_graphics_configuration request={q->arguments[0],q->arguments[1],(VkFormat)q->arguments[2],(VkFormat)q->arguments[3],(VkSampleCountFlagBits)q->arguments[4]};
  f=ssx3_host_graphics_factory_resource_create(s->factory,&s->resources[s->selected],&request);effect_report(r,f);
  if(f.code){j->partial_resource=s->resources[s->selected]!=NULL;break;}
  f=ssx3_host_graphics_factory_resource_info(s->factory,s->resources[s->selected],&ri);
  if(f.code){j->partial_resource=1;break;}
  s->resource_generation=ri.resource_generation;retain_job(s,j,r,1);break;
 }
 case SSX3_GRAPHICS_SERVICE_CLEAR:{
  struct ssx3_host_graphics_clear clear={0};clear.color_index=q->arguments[0];
  for(unsigned n=0;n<4;n++)clear.rgba[n]=(unsigned char)(q->arguments[1]>>(n*8));
  clear.depth=1.0;clear.stencil=q->arguments[2];
  f=ssx3_host_graphics_factory_clear(s->factory,s->resources[s->selected],&clear);effect_report(r,f);
  if(!f.code)retain_job(s,j,r,1);
  break;
 }
 case SSX3_GRAPHICS_SERVICE_CLEAR_DEPTH:{
  f=ssx3_host_graphics_factory_clear_depth(s->factory,s->resources[s->selected],q->arguments[0]);effect_report(r,f);
  if(!f.code)retain_job(s,j,r,1);
  break;
 }
 case SSX3_GRAPHICS_SERVICE_PRESENT_IMAGE:{
  if(!j->parent.lease_id){retain_job(s,j,r,1);if(r->code)break;}
  f=ssx3_host_graphics_factory_present_acquire(s->factory,s->resources[s->selected],q->arguments[0],&j->image_loan);
  if(j->image_loan.surface&&f.backend_status==SSX3_GPU_GL_TIMEOUT){j->pending=1;j->work=*w;return 0;}
  j->pending=0;effect_report(r,f);if(f.code)break;
  r->resource_generation=s->resource_generation;set64(&r->values[7],s->factory_generation);
  r->values[1]=j->image_loan.width;r->values[2]=j->image_loan.height;r->values[4]=q->arguments[0];
  break;
 }
 case SSX3_GRAPHICS_SERVICE_READBACK:{
  f=ssx3_host_graphics_factory_readback(s->factory,s->resources[s->selected],q->arguments[0]);effect_report(r,f);
  if(f.code)break;
  struct ssx3_host_graphics_view *v=&j->source_view;
  f=ssx3_host_graphics_factory_retain(s->factory,s->resources[s->selected],q->arguments[0]+1,v);
  if(f.code)break;
  size_t copied=0, expected=v->bytes;
  if(expected>s->options.queue.result_bytes_per_job){r->code=SSX3_GRAPHICS_SERVICE_RANGE;}
  else if(!s->scratch&&!(s->scratch=malloc((size_t)s->options.queue.result_bytes_per_job)))r->code=SSX3_GRAPHICS_SERVICE_RESOURCES;
  else f=ssx3_host_graphics_factory_copy(s->factory,v,SSX3_HOST_GRAPHICS_PLANE_RGBA8,0,s->scratch,expected,&copied);
  struct ssx3_host_graphics_outcome released=ssx3_host_graphics_factory_release(s->factory,v);
  /* Failed source release retains the exact stable slot until actual RETIRE.
     First copy cause is distinct from this cleanup cause. */
  if(released.code){
   if(f.code)failure(r,f);else failure(r,released);
   r->values[13]=(uint32_t)released.code;r->cleanup_stage=SSX3_GPU_GL_RELEASE;
   /* This later exact source-view release is CPU ownership cleanup, not
      another native wait. It supersedes the prior wait report as cleanup. */
   r->cleanup_sdk_error=0;r->cleanup_sdk_error_valid=0;return 0;
  }
  if(f.code||r->code||copied!=expected){if(f.code)failure(r,f);else if(!r->code)r->code=SSX3_GRAPHICS_SERVICE_STATE;return 0;}
  f=ssx3_host_graphics_factory_resource_info(s->factory,s->resources[s->selected],&ri);
  if(f.code)break;
  retain_job(s,j,r,1);if(r->code)return 0;
  j->metadata.service_generation=s->generation;j->metadata.factory_generation=s->factory_generation;
  j->metadata.resource_generation=s->resource_generation;j->metadata.publication=ri.publication;
  j->metadata.subresource_generation=q->arguments[0]?ri.color_generation[1]:ri.color_generation[0];
  j->metadata.clear_generation=ri.clear_generation;j->metadata.ticket=w->ticket;
  j->metadata.width=ri.plan.config.width;j->metadata.height=ri.plan.config.height;
  j->metadata.row_stride=ri.plan.pitch;j->metadata.color_index=q->arguments[0];j->metadata.bytes=copied;
  r->values[1]=ri.plan.config.width;r->values[2]=ri.plan.config.height;r->values[3]=ri.plan.pitch;r->values[4]=q->arguments[0];
  set64(&r->values[5],ri.publication);set64(&r->values[9],j->metadata.subresource_generation);set64(&r->values[11],ri.clear_generation);
  r->resource_generation=s->resource_generation;set64(&r->values[7],s->factory_generation);
  return copied;
 }
 case SSX3_GRAPHICS_SERVICE_DESTROY_RESOURCE:
  if(s->resource_holds||(s->change_active&&!s->change_cancelled)){r->code=SSX3_GRAPHICS_SERVICE_BUSY;break;}
  if(s->change_cancelled&&s->resources[1u-s->selected]){
   f=ssx3_host_graphics_factory_resource_destroy(s->factory,&s->resources[1u-s->selected]);effect_report(r,f);
   if(!s->resources[1u-s->selected])r->values[1]|=1u;
   if(f.code)break;
  }
  if(s->resources[s->selected]){
   f=ssx3_host_graphics_factory_resource_destroy(s->factory,&s->resources[s->selected]);effect_report(r,f);
   if(!s->resources[s->selected]){s->resource_generation=0;r->values[1]|=2u;}
   if(f.code)break;
  }
  if(s->change_cancelled){s->change_active=s->change_ready=s->change_cancelled=0;s->change_cancel_generation=s->change_old_generation=0;memset(&s->change_error,0,sizeof s->change_error);}
  break;
 case SSX3_GRAPHICS_SERVICE_DESTROY_FACTORY:
  f=ssx3_host_graphics_factory_destroy(&s->factory);effect_report(r,f);
  if(!s->factory)s->factory_generation=0;
  break;
 }
 if(f.code)failure(r,f);
 r->resource_generation=s->resource_generation;set64(&r->values[7],s->factory_generation);
 return 0;
}
static ssx3_graphics_job_cleanup retire_job(ssx3_host_graphics_service *s,struct service_job *j,struct ssx3_host_graphics_outcome *current) {
 ssx3_graphics_job_cleanup c={0};struct ssx3_host_graphics_outcome f={0};unsigned native_cleanup=0;
 if(j->result_view.lease_generation||j->external||j->image_exposed){c.code=SSX3_GRAPHICS_SERVICE_BUSY;current->code=SSX3_HOST_GRAPHICS_BUSY;return c;}
 if(j->image_loan.surface){f=ssx3_host_graphics_factory_present_release(s->factory,&j->image_loan);if(f.code)goto failed;}
 if(j->source_view.lease_id){f=ssx3_host_graphics_factory_release(s->factory,&j->source_view);if(f.code)goto failed;}
 if(j->loading_started){native_cleanup=1;f=ssx3_host_graphics_factory_loading_discard(s->factory,s->resources[s->selected],s->loading,j->token);if(f.code)goto failed;j->loading_started=0;}
 if(j->parent.lease_id){f=ssx3_host_graphics_factory_release_parent(s->factory,&j->parent);if(f.code)goto failed;}
 if(j->resource_hold){j->resource_hold=0;s->resource_holds--;}
 if(j->partial_resource){
  native_cleanup=1;f=ssx3_host_graphics_factory_resource_destroy(s->factory,&s->resources[s->selected]);
  if(!s->resources[s->selected]){j->partial_resource=0;s->resource_generation=0;}
  if(f.code)goto failed;
 }
 if(j->partial_factory){
  native_cleanup=1;f=ssx3_host_graphics_factory_destroy(&s->factory);
  if(!s->factory){j->partial_factory=0;s->factory_generation=0;}
  if(f.code)goto failed;
 }
 c.consumed=1;return c;
failed:
 *current=f;
 c.code=0x100u+(uint32_t)f.code;c.stage=native_cleanup?SSX3_GPU_GL_DELETE:SSX3_GPU_GL_RELEASE;
 if(native_cleanup&&f.cause.has_retirement_result){
  c.stage=SSX3_GPU_GL_WAIT;c.sdk_error=f.cause.retirement_result;c.sdk_error_valid=1;
 }
 /* Preserve first native cause separately from this current cleanup return.
    The original job/queue keeps its first cause; neither disposal OK nor a
    cached LOSS becomes a new native work completion. */
 fprintf(stderr,"SSX3_VULKAN_RETIRE_CAUSE current_backend=%u first_status=%u first_result=%d first_valid=%u wait_result=%d wait_valid=%u\n",
  (unsigned)f.backend_status,(unsigned)f.cause.status,f.cause.vk_result,f.cause.has_vk_result,
  native_cleanup?f.cause.retirement_result:0,native_cleanup?f.cause.has_retirement_result:0);
 c.consumed=!j->image_loan.surface&&!j->image_exposed&&!j->source_view.lease_id&&!j->parent.lease_id&&!j->resource_hold&&!j->partial_resource&&!j->partial_factory;
 return c;
}
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_import_initial(
 ssx3_host_graphics_service*s,uint64_t factory,uint64_t resource,uint32_t color,const void*rgba,size_t bytes){
 if(!s||!rgba)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);
 if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 if(s->closing||s->cleanup_only||s->reset_failed||!s->factory||!s->resources[s->selected]||s->loading||
    factory!=s->factory_generation||resource!=s->resource_generation)return outcome(SSX3_GRAPHICS_SERVICE_STALE);
 return factory_out(ssx3_host_graphics_factory_import_initial(s->factory,s->resources[s->selected],color,rgba,bytes));
}
static struct ssx3_graphics_service_outcome service_pump(ssx3_host_graphics_service *s,struct ssx3_graphics_service_progress *out,unsigned retire_only) {
 if(!s||!out)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);
 if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 if(s->cleanup_only)return outcome(SSX3_GRAPHICS_SERVICE_STATE);
 ssx3_graphics_job_work w={0};ssx3_graphics_jobs_outcome q={0};struct service_job *pending=NULL;
 for(unsigned n=0;n<s->options.queue.capacity;n++)if(s->jobs[n].pending){pending=&s->jobs[n];break;}
 if(pending&&retire_only)return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
 if(pending)w=pending->work;else q=retire_only?ssx3_host_graphics_jobs_owner_retire(s->queue,&w):ssx3_host_graphics_jobs_owner_next(s->queue,&w);
 if(q.code==SSX3_GRAPHICS_JOBS_EMPTY||q.code==SSX3_GRAPHICS_JOBS_CLOSED){memset(out,0,sizeof(*out));return outcome(SSX3_GRAPHICS_SERVICE_OK);}
 if(q.code)return queue_out(q);
 struct ssx3_graphics_service_progress p={0};p.worked=1;p.kind=w.kind;p.ticket=w.ticket;p.operation=w.request.operation;
 struct service_job *j=&s->jobs[w.ticket.slot];
 if(w.kind==SSX3_GRAPHICS_JOB_RETIRE){
  ssx3_graphics_job_cleanup c={0};struct ssx3_host_graphics_outcome current={0};
  if(j->active){if(!same_ticket(&j->ticket,&w.ticket))return outcome(SSX3_GRAPHICS_SERVICE_STALE);c=retire_job(s,j,&current);}
  else {c.consumed=1; /* genuine QUEUED cancellation performed no SDK work */
   /* Queue cancellation has no native execution to resolve. Exact source
    * slot + acquired CANCELLED producer result + positive ACK are checked by
    * child.retire, even after native-current loss. No material/new hold. */
   if(w.result.code==SSX3_GRAPHICS_JOB_CANCELLED_CODE&&w.request.operation==7&&s->loading&&valid_request(s,&w.request)){j->loading=1;j->token=w.request.correlation;}
  }
  q=ssx3_host_graphics_jobs_finish_retire(s->queue,&w,&c);
  if(q.consumed){
   if(c.code&&j->loading&&s->loading){struct ssx3_host_graphics_outcome f={.code=SSX3_HOST_GRAPHICS_STATE};
    j->loading_receipt.complete=0;j->loading_receipt.cleanup_result=c.sdk_error;j->loading_receipt.has_cleanup_result=c.sdk_error_valid;
    s->loading->publish(s->loading->opaque,s->loading,j->token,&w.ticket,&j->loading_receipt,&f);}
   if(j->loading&&s->loading){enum ssx3_loading_registry_code rc=s->loading->retire(s->loading->opaque,s->loading,j->token);
    if(rc!=SSX3_LOADING_REGISTRY_OK){fprintf(stderr,"SSX3_LOADING_FIRST_REFUSAL stage=retire predicate=original_sealed_slot actual=%u required=0\n",(unsigned)rc);return outcome(SSX3_GRAPHICS_SERVICE_STALE);}}
   memset(j,0,sizeof(*j));
  }
  p.result=w.result;*out=p;
  struct ssx3_graphics_service_outcome result=queue_out(q);
  if(retire_only&&q.code==SSX3_GRAPHICS_JOBS_CLEANUP&&!q.consumed&&
     (current.code==SSX3_HOST_GRAPHICS_BUSY||current.backend_status==SSX3_GPU_GL_BUSY||current.backend_status==SSX3_GPU_GL_TIMEOUT)){
   result.code=SSX3_GRAPHICS_SERVICE_BUSY;result.factory=current;
  }
  return result;
 }
 if(j->active&&!pending)return outcome(SSX3_GRAPHICS_SERVICE_STATE);
 j->active=1;j->ticket=w.ticket;
 size_t bytes=execute(s,&w,j,&p.result);
 if(j->pending){*out=p;return outcome(SSX3_GRAPHICS_SERVICE_OK);}
 q=ssx3_host_graphics_jobs_complete(s->queue,&w,&p.result,bytes?s->scratch:NULL,bytes);
 if(q.code){*out=p;return queue_out(q);}
 if(bytes && !p.result.code){
  q=ssx3_host_graphics_jobs_owner_result_acquire(s->queue,&w.ticket,&j->result_view);
  if(q.code){*out=p;return queue_out(q);}
  j->metadata.lease_generation=j->result_view.lease_generation;p.readback_retained=1;
 }
 if(!p.result.code&&j->image_loan.surface){j->present_ready=1;p.image_retained=1;}
 *out=p;return outcome(SSX3_GRAPHICS_SERVICE_OK);
}
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_pump(ssx3_host_graphics_service *s,struct ssx3_graphics_service_progress *out)
{return service_pump(s,out,0);}
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_owner_wait(ssx3_host_graphics_service *s,uint32_t ms) {
 if(!s)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);
 if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 if(s->cleanup_only)return outcome(SSX3_GRAPHICS_SERVICE_STATE);
 return queue_out(ssx3_host_graphics_jobs_owner_wait(s->queue,ms));
}
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_present_image(ssx3_host_graphics_service *s,const ssx3_graphics_job_ticket *t,struct ssx3_gpu_present_loan **out){
 if(!s||!out||*out)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 struct service_job *j=job_for(s,t);if(!j||!j->image_loan.surface)return outcome(SSX3_GRAPHICS_SERVICE_STALE);
 if(!j->present_ready||j->pending||j->image_exposed)return outcome(SSX3_GRAPHICS_SERVICE_BUSY);j->image_exposed=1;*out=&j->image_loan;return outcome(SSX3_GRAPHICS_SERVICE_OK);
}
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_present_release(ssx3_host_graphics_service *s,const ssx3_graphics_job_ticket *t){
 if(!s)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 struct service_job *j=job_for(s,t);if(!j||!j->image_loan.surface)return outcome(SSX3_GRAPHICS_SERVICE_STALE);
 if(!j->present_ready||j->pending)return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
 struct ssx3_host_graphics_outcome f=ssx3_host_graphics_factory_present_release(s->factory,&j->image_loan);if(!f.code)j->image_exposed=j->present_ready=0;return factory_out(f);
}
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_readback_acquire(ssx3_host_graphics_service *s,
 const ssx3_graphics_job_ticket *t,struct ssx3_graphics_service_readback *v) {
 if(!s||!v)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);
 if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 if(s->cleanup_only)return outcome(SSX3_GRAPHICS_SERVICE_STATE);
 struct service_job *j=job_for(s,t);
 if(!j||!j->result_view.lease_generation)return outcome(SSX3_GRAPHICS_SERVICE_STALE);
 if(j->external||!zero_bytes(v,sizeof(*v)))return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
 j->external=v;*v=j->metadata;return outcome(SSX3_GRAPHICS_SERVICE_OK);
}
static struct service_job *external_job(ssx3_host_graphics_service *s,const struct ssx3_graphics_service_readback *v) {
 if(!v)return NULL;
 for(uint32_t n=0;n<s->options.queue.capacity;n++){
  struct service_job *j=&s->jobs[n];
  if(j->external==v && !memcmp(v,&j->metadata,sizeof(*v)))return j;
 }
 return NULL;
}
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_readback_copy(ssx3_host_graphics_service *s,
 const struct ssx3_graphics_service_readback *v,uint64_t offset,void *dst,size_t bytes) {
 if(!s||(!dst&&bytes))return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);
 if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 if(s->cleanup_only)return outcome(SSX3_GRAPHICS_SERVICE_STATE);
 struct service_job *j=external_job(s,v);if(!j)return outcome(SSX3_GRAPHICS_SERVICE_STALE);
 return queue_out(ssx3_host_graphics_jobs_result_read(s->queue,&j->result_view,offset,dst,bytes));
}
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_readback_release(ssx3_host_graphics_service *s,
 struct ssx3_graphics_service_readback *v) {
 if(!s||!v)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);
 if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 if(s->cleanup_only)return outcome(SSX3_GRAPHICS_SERVICE_STATE);
 struct service_job *j=external_job(s,v);if(!j)return outcome(SSX3_GRAPHICS_SERVICE_STALE);
 ssx3_graphics_jobs_outcome q=ssx3_host_graphics_jobs_result_release(s->queue,&j->result_view);
 if(!q.code){j->external=NULL;memset(v,0,sizeof(*v));}return queue_out(q);
}
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_readback_discard(ssx3_host_graphics_service *s,const ssx3_graphics_job_ticket *t) {
 if(!s)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);
 if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 if(s->cleanup_only)return outcome(SSX3_GRAPHICS_SERVICE_STATE);
 struct service_job *j=job_for(s,t);if(!j||!j->result_view.lease_generation)return outcome(SSX3_GRAPHICS_SERVICE_STALE);
 if(j->external)return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
 return queue_out(ssx3_host_graphics_jobs_result_release(s->queue,&j->result_view));
}
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_get_state(ssx3_host_graphics_service *s,struct ssx3_graphics_service_state *out) {
 if(!s||!out)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);
 if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 if(s->cleanup_only)return outcome(SSX3_GRAPHICS_SERVICE_STATE);
 struct ssx3_graphics_service_state st={0};st.generation=s->generation;st.factory_generation=s->factory_generation;
 st.resource_generation=s->resource_generation;st.closing=s->closing;st.resource_holds=s->resource_holds;
 if(s->factory){
  struct ssx3_gpu_device_state di={0};
  struct ssx3_host_graphics_outcome dq=ssx3_host_graphics_factory_device_state(s->factory,&di);
  if(!dq.code){st.device_info_valid=1;st.device_command_state=di.command_state;st.device_lost=di.device_lost;st.device_texture_pending=di.texture_pending;}
 }
 if(s->factory&&s->resources[s->selected]){
  struct ssx3_host_graphics_resource_info ri={0};
  struct ssx3_host_graphics_outcome q=ssx3_host_graphics_factory_resource_info(s->factory,s->resources[s->selected],&ri);
  if(!q.code&&ri.factory_generation==s->factory_generation&&ri.resource_generation==s->resource_generation){
   st.resource_info_valid=1;st.resource_ready=ri.ready;st.resource_closing=ri.closing;
   st.resource_pending_operation=ri.pending_operation;st.resource_pending_submission=ri.pending_submission;
   st.resource_pending_attempt=ri.pending_attempt;st.resource_gpu_uncertain=ri.gpu_state_uncertain;
   st.resource_device_lost=ri.device_lost;
  }
 }

 for(uint32_t n=0;n<s->options.queue.capacity;n++){
  st.readback_holds+=s->jobs[n].result_view.lease_generation!=0;
  st.partial_factory+=s->jobs[n].partial_factory;st.partial_resource+=s->jobs[n].partial_resource;
 }
 ssx3_graphics_jobs_outcome q=ssx3_host_graphics_jobs_get_state(s->queue,&st.queue);
 if(!q.code)*out=st;
 return queue_out(q);
}
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_stop(ssx3_host_graphics_service *s,ssx3_graphics_jobs_stop_mode m) {
 if(!s)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);
 if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 if(s->cleanup_only)return outcome(SSX3_GRAPHICS_SERVICE_STATE);
 ssx3_graphics_jobs_outcome q=ssx3_host_graphics_jobs_stop(s->queue,m);if(!q.code)s->closing=1;return queue_out(q);
}
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_get_lifecycle(ssx3_host_graphics_service *s,struct ssx3_graphics_service_lifecycle *out) {
 if(!s||!out)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);
 if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 struct ssx3_graphics_service_lifecycle life={0};life.generation=s->generation;
 life.cleanup_only=s->cleanup_only;life.ordinary_api_enabled=!s->cleanup_only;
 life.construction_cause=s->construction_cause;life.last_cleanup_cause=s->last_cleanup_cause;
 *out=life;return outcome(SSX3_GRAPHICS_SERVICE_OK);
}
/* No ordinary child API is legal after primitive teardown starts. This path
   keeps the exact original queue slot and parent storage across every refusal. */
static struct ssx3_graphics_service_outcome destroy_queue(ssx3_host_graphics_service *s,ssx3_host_graphics_service **slot) {
 ssx3_graphics_jobs_outcome q=ssx3_host_graphics_jobs_destroy(&s->queue);
 s->last_cleanup_cause=q;
 if(q.code){s->cleanup_only=1;return queue_out(q);}
 if(!q.consumed||s->queue){s->cleanup_only=1;return outcome(SSX3_GRAPHICS_SERVICE_STATE);}
 free(s->scratch);*slot=NULL;free(s);return outcome(SSX3_GRAPHICS_SERVICE_OK);
}
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_destroy(ssx3_host_graphics_service **slot) {
 if(!slot||!*slot)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);
 ssx3_host_graphics_service *s=*slot;
 if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 if(s->owner!=slot)return outcome(SSX3_GRAPHICS_SERVICE_STALE);
 if(s->loading)return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
 if(s->cleanup_only)return destroy_queue(s,slot);
 if(!s->closing)return outcome(SSX3_GRAPHICS_SERVICE_STATE);
 struct ssx3_graphics_service_state st={0};struct ssx3_graphics_service_outcome o=ssx3_host_graphics_service_get_state(s,&st);
 if(o.code)return o;
 if(st.queue.active_producers||st.queue.queued||st.queue.claimed||st.queue.done||st.queue.acked||st.queue.retiring||
 st.queue.active_views||st.queue.waiters||st.queue.owner_active||st.resource_holds)return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
 for(uint32_t n=0;n<s->options.queue.capacity;n++)if(s->jobs[n].active)return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
 if(s->resources[s->selected]){struct ssx3_host_graphics_outcome f=ssx3_host_graphics_factory_resource_destroy(s->factory,&s->resources[s->selected]);if(f.code)return factory_out(f);s->resource_generation=0;}
 if(s->resources[1u-s->selected]){struct ssx3_host_graphics_outcome f=ssx3_host_graphics_factory_resource_destroy(s->factory,&s->resources[1u-s->selected]);if(f.code)return factory_out(f);}
 if(s->factory){struct ssx3_host_graphics_outcome f=ssx3_host_graphics_factory_destroy(&s->factory);if(f.code)return factory_out(f);s->factory_generation=0;}
 return destroy_queue(s,slot);
}

struct ssx3_graphics_service_outcome ssx3_host_graphics_service_resource_acquire(
 ssx3_host_graphics_service *s,uint32_t role,ssx3_graphics_service_resource_loan **out) {
 if(!s||!out||*out)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);
 if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 if(s->cleanup_only||s->closing||s->reset_failed||!s->factory||!s->resources[s->selected])return outcome(SSX3_GRAPHICS_SERVICE_STATE);
 if(!ssx3_host_graphics_service_native_current(s)){
  fprintf(stderr,"SSX3_NATIVE_CURRENT_FIRST_REFUSAL stage=service_resource_acquire predicate=factory_native_current actual=0 required=1\n");
  return outcome(SSX3_GRAPHICS_SERVICE_STATE);
 }
 if(role<SSX3_HOST_GRAPHICS_COLOR0||role>SSX3_HOST_GRAPHICS_DEPTH)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);
 if(s->loan_live==16||s->next_loan==UINT64_MAX||s->resource_holds==UINT32_MAX)return outcome(SSX3_GRAPHICS_SERVICE_RESOURCES);
 unsigned slot=0;while(slot<16&&atomic_load_explicit(&s->loans[slot].live,memory_order_acquire))slot++;
 if(slot==16)return outcome(SSX3_GRAPHICS_SERVICE_RESOURCES);
 struct ssx3_host_graphics_resource_info ri={0};
 struct ssx3_host_graphics_outcome f=ssx3_host_graphics_factory_resource_info(s->factory,s->resources[s->selected],&ri);
 if(f.code)return factory_out(f);
 if(!ri.ready||ri.closing||ri.factory_generation!=s->factory_generation||ri.resource_generation!=s->resource_generation)
  return outcome(SSX3_GRAPHICS_SERVICE_STATE);
 uint64_t sub=role==SSX3_HOST_GRAPHICS_DEPTH?ri.depth_generation:ri.color_generation[role-1];
 if(!sub)return outcome(SSX3_GRAPHICS_SERVICE_STATE);
 ssx3_graphics_service_resource_loan *l=&s->loans[slot];
 memset(&l->parent,0,sizeof l->parent);
 f=ssx3_host_graphics_factory_retain_parent(s->factory,&l->parent);if(f.code)return factory_out(f);
 l->owner=out;l->service=s;
 l->info=(ssx3_graphics_service_resource_loan_info){.service_generation=s->generation,
  .factory_generation=ri.factory_generation,.resource_generation=ri.resource_generation,
  .subresource_generation=sub,
  .lease_generation=++s->next_loan,.role=role,.ready=1,
  .native_format=role==SSX3_HOST_GRAPHICS_DEPTH?ri.plan.native_depth_format:ri.plan.native_color_format,
  .width=ri.plan.config.width,.height=ri.plan.config.height,.row_stride=ri.plan.pitch,
  .bytes=ri.plan.surface_bytes,.actual_color_format=ri.actual_color_format,.actual_depth_format=ri.actual_depth_format,
  .depth_readback_conversion=ri.depth_readback_conversion,.actual_allocation_bytes=ri.actual_allocation_bytes,
  .actual_staging_bytes=ri.actual_staging_bytes,.plan=ri.plan};
 l->info.content=(struct ssx3_loading_content){.resource_generation=ri.resource_generation,.depth_generation=ri.depth_generation,.content_epoch=ri.content_epoch,.depth_epoch=ri.depth_content_epoch,.clear_generation=ri.clear_generation,.draw_generation=ri.draw_generation,.depth_initialized=ri.depth_initialized,.uncertain=ri.gpu_state_uncertain};
 memcpy(l->info.content.color_generation,ri.color_generation,sizeof ri.color_generation);
 memcpy(l->info.content.color_epoch,ri.color_content_epoch,sizeof ri.color_content_epoch);
 memcpy(l->info.content.color_initialized,ri.color_initialized,sizeof ri.color_initialized);
 s->loan_live++;s->resource_holds++;atomic_store_explicit(&l->live,1,memory_order_release);*out=l;
 return outcome(SSX3_GRAPHICS_SERVICE_OK);
}
enum ssx3_graphics_service_code ssx3_host_graphics_service_resource_validate_code(
 const ssx3_graphics_service_resource_loan *l,ssx3_graphics_service_resource_loan_info *out) {
 if(!l||!out)return SSX3_GRAPHICS_SERVICE_ARGUMENT;
 const ssx3_host_graphics_service *s=l->service;int registered=0;
 if(!s||!s->owner||*s->owner!=s)return SSX3_GRAPHICS_SERVICE_STALE;
 for(unsigned n=0;n<16;n++)if(l==&s->loans[n])registered=1;
 if(!registered||!atomic_load_explicit(&l->live,memory_order_acquire)||!l->owner||*l->owner!=l||l->info.service_generation!=s->generation||!ssx3_host_graphics_service_native_current(s))
  return SSX3_GRAPHICS_SERVICE_STALE;
 /* Immutable incarnation snapshot; real resource_holds prevents replacement.
    No factory query, SDK effect, callback or creator-thread requirement. */
 *out=l->info;return SSX3_GRAPHICS_SERVICE_OK;
}
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_resource_validate(
 const ssx3_graphics_service_resource_loan *l,ssx3_graphics_service_resource_loan_info *out){
 return outcome(ssx3_host_graphics_service_resource_validate_code(l,out));
}
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_resource_release(
 ssx3_host_graphics_service *s,ssx3_graphics_service_resource_loan **out) {
 if(!out||!*out)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);
 ssx3_graphics_service_resource_loan *l=*out;
 if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 if(l->service!=s||l->owner!=out||!atomic_load(&l->live))return outcome(SSX3_GRAPHICS_SERVICE_STALE);
 struct ssx3_host_graphics_outcome f=ssx3_host_graphics_factory_release_parent(s->factory,&l->parent);
 if(f.release_consumed){s->resource_holds--;s->loan_live--;atomic_store_explicit(&l->live,0,memory_order_release);*out=NULL;}
 if(!f.code&&!f.release_consumed)return outcome(SSX3_GRAPHICS_SERVICE_STATE);
 return factory_out(f);
}

struct ssx3_graphics_service_outcome ssx3_host_graphics_service_source_cancel(ssx3_host_graphics_service *s)
{
 if(!s)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);
 if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 if(!s->owner||*s->owner!=s)return outcome(SSX3_GRAPHICS_SERVICE_STALE);
 if(s->change_active&&!s->change_cancelled){s->change_cancelled=1;s->change_cancel_generation=s->resource_generation;}
 return outcome(SSX3_GRAPHICS_SERVICE_OK);
}
static int same_configuration(const struct ssx3_host_graphics_configuration *a,const struct ssx3_host_graphics_configuration *b)
{return a->width==b->width&&a->height==b->height&&a->color_format==b->color_format&&a->depth_format==b->depth_format&&a->samples==b->samples;}
static struct ssx3_graphics_service_outcome source_receipt(ssx3_host_graphics_service *s,struct ssx3_graphics_service_source_receipt *out)
{
 out->ready=s->change_ready;out->selected=s->change_active&&s->selected!=s->change_old;out->pending=s->change_active;
 struct ssx3_host_graphics_resource_info info={0};
 struct ssx3_host_graphics_outcome f=ssx3_host_graphics_factory_resource_info(s->factory,s->resources[s->selected],&info);
 if(!f.code){out->current=info;s->resource_generation=info.resource_generation;}
 return factory_out(f);
}
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_source_change(
 ssx3_host_graphics_service *s,const struct ssx3_host_graphics_configuration *request,
 enum ssx3_graphics_service_source_action action,struct ssx3_graphics_service_source_receipt *out)
{
 if(!s||!request||!out||(unsigned)action>SSX3_GRAPHICS_SOURCE_FINISH)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);
 if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 if(s->cleanup_only||s->closing||s->reset_failed||!s->factory||!s->resources[s->selected])return outcome(SSX3_GRAPHICS_SERVICE_STATE);
 memset(out,0,sizeof *out);struct ssx3_graphics_service_outcome result=source_receipt(s,out);if(result.code)return result;
 if(s->loading||s->change_cancelled)return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
 if(s->change_active&&!same_configuration(request,&s->change_request))return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
 if(!s->change_active&&action==SSX3_GRAPHICS_SOURCE_FINISH)return outcome(SSX3_GRAPHICS_SERVICE_OK);
 if(!s->change_active&&action!=SSX3_GRAPHICS_SOURCE_PREPARE)return outcome(SSX3_GRAPHICS_SERVICE_STATE);
 struct ssx3_graphics_service_progress retired={0};result=service_pump(s,&retired,1);if(result.code)return result;
 struct ssx3_graphics_service_state st={0};result=ssx3_host_graphics_service_get_state(s,&st);if(result.code)return result;
 const ssx3_graphics_jobs_state *q=&st.queue;
 if(q->queued||q->claimed||q->done||q->acked||q->retiring||q->active_views||q->waiters||q->owner_active||
    (action!=SSX3_GRAPHICS_SOURCE_PREPARE&&(st.resource_holds||st.readback_holds)))return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
 for(uint32_t n=0;n<s->options.queue.capacity;n++)if(s->jobs[n].active)return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
 if(action==SSX3_GRAPHICS_SOURCE_PREPARE&&!s->change_active){
  if(s->options.factory.maximum_resources<2)return outcome(SSX3_GRAPHICS_SERVICE_STATE);
  if(s->resources[1u-s->selected])return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
  struct ssx3_host_graphics_plan plan={0};struct ssx3_host_graphics_outcome f=ssx3_host_graphics_factory_plan(request,&plan);if(f.code)return factory_out(f);
  s->change_active=1;s->change_cancelled=0;s->change_cancel_generation=0;s->change_old_generation=s->resource_generation;s->change_old=s->selected;s->change_request=*request;
  f=ssx3_host_graphics_factory_resource_create(s->factory,&s->resources[1u-s->selected],request);
  if(f.code==SSX3_HOST_GRAPHICS_BUSY&&!s->resources[1u-s->selected])s->change_active=0;
  else{s->change_error=f;if(!f.code)s->change_ready=1;}
  result=factory_out(f);
 }
 if(!result.code&&(action==SSX3_GRAPHICS_SOURCE_SELECT_NEW||action==SSX3_GRAPHICS_SOURCE_SELECT_OLD)){
  if(action==SSX3_GRAPHICS_SOURCE_SELECT_NEW&&!s->change_ready)result=outcome(SSX3_GRAPHICS_SERVICE_STATE);
  else{
   unsigned selected=action==SSX3_GRAPHICS_SOURCE_SELECT_NEW?1u-s->change_old:s->change_old;
   struct ssx3_host_graphics_resource_info info={0};
   struct ssx3_host_graphics_outcome f=ssx3_host_graphics_factory_resource_info(s->factory,s->resources[selected],&info);
   if(f.code)result=factory_out(f);
   else if(!info.ready||info.closing||info.device_lost||info.gpu_state_uncertain||!info.resource_generation)result=outcome(SSX3_GRAPHICS_SERVICE_STATE);
   else{s->selected=selected;s->resource_generation=info.resource_generation;out->current=info;}
  }
 }
 if(!result.code&&action==SSX3_GRAPHICS_SOURCE_FINISH){
  unsigned other=1u-s->selected;
  if(s->resources[other]){struct ssx3_host_graphics_outcome f=ssx3_host_graphics_factory_resource_destroy(s->factory,&s->resources[other]);result=factory_out(f);}
  if(!result.code){s->change_active=s->change_ready=s->change_cancelled=0;s->change_cancel_generation=s->change_old_generation=0;memset(&s->change_error,0,sizeof s->change_error);}
 }
 if(!result.code&&action==SSX3_GRAPHICS_SOURCE_PREPARE&&s->change_error.code)result=factory_out(s->change_error);
 struct ssx3_graphics_service_outcome observed=source_receipt(s,out);return result.code?result:observed;
}

struct ssx3_graphics_service_outcome ssx3_host_graphics_service_reset(
 ssx3_host_graphics_service *s,const struct ssx3_host_graphics_configuration *request,
 struct ssx3_graphics_service_reset_receipt *out){
 if(!s||!request||!out)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);
 if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 if(s->loading||s->change_active)return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
 if(s->cleanup_only||s->closing||s->reset_failed||!s->factory||!s->resources[s->selected])
  return outcome(SSX3_GRAPHICS_SERVICE_STATE);
 struct ssx3_host_graphics_plan plan={0};
 struct ssx3_host_graphics_outcome f=ssx3_host_graphics_factory_plan(request,&plan);
 if(f.code)return factory_out(f);
 struct ssx3_graphics_service_state st={0};
 struct ssx3_graphics_service_outcome o=ssx3_host_graphics_service_get_state(s,&st);
 if(o.code)return o;
 const ssx3_graphics_jobs_state *q=&st.queue;
 if(q->active_producers||q->queued||q->claimed||q->done||q->acked||q->retiring||
    q->active_views||q->waiters||q->owner_active||st.resource_holds||st.readback_holds)
  return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
 for(uint32_t n=0;n<s->options.queue.capacity;n++)if(s->jobs[n].active)
  return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
 struct ssx3_graphics_service_reset_receipt receipt={0};
 receipt.service_generation=s->generation;receipt.factory_generation=s->factory_generation;
 f=ssx3_host_graphics_factory_resource_info(s->factory,s->resources[s->selected],&receipt.old_resource);
 if(f.code)return factory_out(f);
 if(!ssx3_host_graphics_service_native_current(s)){
  fprintf(stderr,"SSX3_NATIVE_CURRENT_FIRST_REFUSAL stage=service_reset predicate=factory_native_current actual=0 required=1\n");
  return outcome(SSX3_GRAPHICS_SERVICE_STATE);
 }
 if(receipt.old_resource.views)return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
 if(receipt.old_resource.pending_operation||receipt.old_resource.pending_submission||receipt.old_resource.pending_attempt){
  const char *predicate=receipt.old_resource.pending_operation?"pending_operation":
   receipt.old_resource.pending_submission?"pending_submission":"pending_attempt";
  uint64_t actual=receipt.old_resource.pending_operation?receipt.old_resource.pending_operation:
   receipt.old_resource.pending_submission?receipt.old_resource.pending_submission:receipt.old_resource.pending_attempt;
  fprintf(stderr,"SSX3_VULKAN_RESET_FIRST_REFUSAL predicate=%s actual=%llu required=0\n",predicate,(unsigned long long)actual);
  return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
 }
 if(!receipt.old_resource.ready||receipt.old_resource.closing||receipt.old_resource.gpu_state_uncertain)
  return outcome(SSX3_GRAPHICS_SERVICE_STATE);
 /* No old incarnation is admitted once real SDK destruction begins, even
    when its actual failure leaves some objects for explicit final cleanup. */
 s->reset_failed=1;receipt.effects|=16;
 f=ssx3_host_graphics_factory_resource_destroy(s->factory,&s->resources[s->selected]);
 if(!s->resources[s->selected]){receipt.effects|=1;s->resource_generation=0;}
 if(f.code){*out=receipt;return factory_out(f);}
 if(!f.release_consumed||s->resources[s->selected]){*out=receipt;return outcome(SSX3_GRAPHICS_SERVICE_STATE);}
 f=ssx3_host_graphics_factory_resource_create(s->factory,&s->resources[s->selected],request);
 if(s->resources[s->selected])receipt.effects|=2;
 if(f.code){*out=receipt;return factory_out(f);}
 f=ssx3_host_graphics_factory_resource_info(s->factory,s->resources[s->selected],&receipt.new_resource);
 if(f.code){*out=receipt;return factory_out(f);}
 struct ssx3_host_graphics_resource_info *a=&receipt.old_resource,*b=&receipt.new_resource;
 if(!b->ready||b->closing||b->gpu_state_uncertain||!b->resource_generation||
 b->resource_generation==a->resource_generation||!b->color_generation[0]||
 !b->color_generation[1]||!b->depth_generation||
 b->color_generation[0]==a->color_generation[0]||b->color_generation[1]==a->color_generation[1]||
 b->depth_generation==a->depth_generation){*out=receipt;return outcome(SSX3_GRAPHICS_SERVICE_STATE);}
 s->resource_generation=b->resource_generation;s->reset_failed=0;receipt.effects|=4;
 *out=receipt;return outcome(SSX3_GRAPHICS_SERVICE_OK);
}

struct ssx3_graphics_service_outcome ssx3_host_graphics_service_viewport(
 ssx3_host_graphics_service *s,uint64_t expected,const struct ssx3_gpu_gl_viewport_request *q,
 struct ssx3_gpu_gl_viewport_receipt *out){
 if(!s||!q||!out)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);
 if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 if(s->loading)return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
 if(s->cleanup_only||s->closing||s->reset_failed||!s->resources[s->selected]||!expected||expected!=s->resource_generation)
  return outcome(SSX3_GRAPHICS_SERVICE_STATE);
 struct ssx3_graphics_service_state st={0};struct ssx3_graphics_service_outcome o=ssx3_host_graphics_service_get_state(s,&st);
 if(o.code)return o;
 const ssx3_graphics_jobs_state *j=&st.queue;
 if(j->active_producers||j->queued||j->claimed||j->done||j->acked||j->retiring||j->active_views||
 j->waiters||j->owner_active||st.readback_holds)return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
 for(uint32_t n=0;n<s->options.queue.capacity;n++)if(s->jobs[n].active)return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
 return factory_out(ssx3_host_graphics_factory_viewport(s->factory,s->resources[s->selected],q,out));
}

struct ssx3_graphics_service_outcome ssx3_host_graphics_service_loading_register(ssx3_host_graphics_service *s,const struct ssx3_loading_registration *reg){
 if(!s||!reg)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 if(s->loading||s->cleanup_only||s->closing||s->reset_failed)return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
#define LOADING_REG_EQ(a,b) do{uint64_t actual=(uint64_t)(a),required=(uint64_t)(b);if(actual!=required){fprintf(stderr,"SSX3_LOADING_FIRST_REFUSAL stage=register predicate=%s actual=%llu required=%llu\n",#a,(unsigned long long)actual,(unsigned long long)required);return outcome(SSX3_GRAPHICS_SERVICE_STALE);}}while(0)
 LOADING_REG_EQ(reg->owner!=NULL,1);LOADING_REG_EQ(reg->original_slot!=NULL,1);LOADING_REG_EQ(reg->generation!=0,1);LOADING_REG_EQ(reg->core_generation!=0,1);
 LOADING_REG_EQ(reg->service_generation,s->generation);LOADING_REG_EQ(reg->factory_generation,s->factory_generation);LOADING_REG_EQ(reg->resource_generation,s->resource_generation);LOADING_REG_EQ(reg->request_slots,8);
 LOADING_REG_EQ(reg->native_current!=NULL,1);LOADING_REG_EQ(reg->resolve!=NULL,1);LOADING_REG_EQ(reg->publish!=NULL,1);LOADING_REG_EQ(reg->retire!=NULL,1);LOADING_REG_EQ(reg->native_current(reg->opaque,reg),1);
#undef LOADING_REG_EQ
 ssx3_graphics_jobs_state queue_state={0};ssx3_graphics_jobs_outcome queue_status=ssx3_host_graphics_jobs_get_state(s->queue,&queue_state);if(queue_status.code)return queue_out(queue_status);
 if(queue_state.active_producers||queue_state.queued||queue_state.claimed||queue_state.done||queue_state.acked||queue_state.retiring||queue_state.active_views||queue_state.waiters||queue_state.owner_active)return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
 for(unsigned n=0;n<s->options.queue.capacity;n++)if(s->jobs[n].active)return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
 struct ssx3_host_graphics_outcome f=ssx3_host_graphics_factory_loading_bind(s->factory,s->resources[s->selected],reg);if(f.code)return factory_out(f);
 s->loading=reg;return outcome(SSX3_GRAPHICS_SERVICE_OK);
}
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_loading_unregister(ssx3_host_graphics_service *s,const struct ssx3_loading_registration *reg){
 if(!s||!reg)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 if(s->loading!=reg)return outcome(SSX3_GRAPHICS_SERVICE_STALE);
 for(unsigned n=0;n<s->options.queue.capacity;n++)if(s->jobs[n].active)return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
 struct ssx3_host_graphics_outcome f=ssx3_host_graphics_factory_loading_unbind(s->factory,s->resources[s->selected],reg);if(f.code)return factory_out(f);
 s->loading=NULL;return outcome(SSX3_GRAPHICS_SERVICE_OK);
}

/* MAIN-only abort of the exact still-CLAIMED native attempt. Published result
 * views cannot be stolen; they drain and settle through ordinary RETIRE. */
struct ssx3_graphics_service_outcome ssx3_host_graphics_service_loading_discard(ssx3_host_graphics_service *s,const struct ssx3_loading_registration *reg,uint64_t token){
 if(!s||!reg||!token)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 if(s->loading!=reg||reg->service_generation!=s->generation||reg->factory_generation!=s->factory_generation||reg->resource_generation!=s->resource_generation)return outcome(SSX3_GRAPHICS_SERVICE_STALE);
 struct service_job *j=NULL;for(unsigned n=0;n<s->options.queue.capacity;n++)if(s->jobs[n].active&&s->jobs[n].loading&&s->jobs[n].token==token)j=&s->jobs[n];
 if(!j||!j->pending||!j->loading_started||j->result_view.lease_generation||j->external||j->source_view.lease_id)return outcome(SSX3_GRAPHICS_SERVICE_BUSY);
 struct ssx3_host_graphics_outcome settled=ssx3_host_graphics_factory_loading_discard(s->factory,s->resources[s->selected],reg,token);
 if(settled.code)return factory_out(settled);
 j->loading_started=0;j->pending=0;
 struct ssx3_host_graphics_outcome first=j->loading_outcome;if(!first.code)first.code=SSX3_HOST_GRAPHICS_STATE;
 struct ssx3_loading_native_receipt *receipt=&j->loading_receipt;receipt->complete=0;receipt->effects|=SSX3_LOADING_NATIVE_DISPOSED;
 receipt->cleanup_result=settled.cause.retirement_result;receipt->has_cleanup_result=settled.cause.has_retirement_result;
 ssx3_graphics_job_result result_value={0};result_value.service_generation=s->generation;result_value.resource_generation=s->resource_generation;result_value.values[0]=7;
 failure(&result_value,first);if(settled.cause.has_retirement_result){result_value.cleanup_stage=SSX3_GPU_GL_WAIT;result_value.cleanup_sdk_error=settled.cause.retirement_result;result_value.cleanup_sdk_error_valid=1;}
 reg->publish(reg->opaque,reg,token,&j->ticket,receipt,&first);
 return queue_out(ssx3_host_graphics_jobs_complete(s->queue,&j->work,&result_value,NULL,0));
}

struct ssx3_graphics_service_outcome ssx3_host_graphics_service_texture(ssx3_host_graphics_service*s,uint64_t factory,const struct ssx3_texture_request*q){
 if(!s||!q)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);
 if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 int cleanup=q->action==SSX3_TEXTURE_DISCARD||q->action==SSX3_TEXTURE_UNBIND;
 if(!s->factory||factory!=s->factory_generation||
    (!cleanup&&(s->closing||s->cleanup_only||s->reset_failed||s->loading||!s->resources[s->selected])))
  return outcome(SSX3_GRAPHICS_SERVICE_STALE);
 return factory_out(ssx3_host_graphics_factory_texture(s->factory,q));
}

struct ssx3_graphics_service_outcome ssx3_host_graphics_service_draw(ssx3_host_graphics_service*s,uint64_t factory,uint64_t resource,uint32_t color,uint32_t stage,const struct ssx3_vk_runtime_draw_request*request,int resume,unsigned*pending){
 if(!s||!pending||(!resume&&!request))return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);
 if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 if(!s->factory||!s->resources[s->selected]||s->loading||factory!=s->factory_generation||resource!=s->resource_generation)return outcome(SSX3_GRAPHICS_SERVICE_STALE);
 if((!resume||resume==3)&&(s->closing||s->cleanup_only||s->reset_failed))return outcome(SSX3_GRAPHICS_SERVICE_STATE);
 *pending=1;
 struct ssx3_host_graphics_outcome draw=ssx3_host_graphics_factory_draw(s->factory,s->resources[s->selected],color,stage,request,resume);
 struct ssx3_host_graphics_resource_info i={0};struct ssx3_host_graphics_outcome info=ssx3_host_graphics_factory_resource_info(s->factory,s->resources[s->selected],&i);
 if(info.code)return factory_out(info);
 *pending=i.pending_operation==SSX3_GPU_RESOURCE_PENDING_DRAW;
 return factory_out(draw);
}

struct ssx3_graphics_service_outcome ssx3_host_graphics_service_draw_readback(ssx3_host_graphics_service*s,uint64_t factory,uint64_t resource,uint32_t color,void*rgba,void*depth,size_t bytes,unsigned*pending){
 if(!s||!rgba||!depth||!pending)return outcome(SSX3_GRAPHICS_SERVICE_ARGUMENT);
 if(!owner(s))return outcome(SSX3_GRAPHICS_SERVICE_THREAD);
 if(s->closing||s->cleanup_only||s->reset_failed||!s->factory||!s->resources[s->selected]||s->loading||factory!=s->factory_generation||resource!=s->resource_generation)return outcome(SSX3_GRAPHICS_SERVICE_STALE);
 *pending=1;
 struct ssx3_host_graphics_outcome read=ssx3_host_graphics_factory_draw_readback(s->factory,s->resources[s->selected],color,rgba,depth,bytes);
 struct ssx3_host_graphics_resource_info i={0};struct ssx3_host_graphics_outcome info=ssx3_host_graphics_factory_resource_info(s->factory,s->resources[s->selected],&i);
 if(info.code)return factory_out(info);*pending=i.pending_operation!=0;return factory_out(read);
}

enum ssx3_vk_status ssx3_host_graphics_service_native_image(ssx3_host_graphics_service *s,
                                                            struct ssx3_native_image_call *q)
{
 if(!q)return SSX3_VK_ARGUMENT;
 if(!owner(s))return SSX3_VK_THREAD;
 int cleanup=ssx3_native_image_call_is_cleanup(q);
 if(!s->factory||(!cleanup&&!ssx3_host_graphics_service_native_current(s)))return SSX3_VK_NOT_READY;
 return ssx3_host_graphics_factory_native_image(s->factory,s->resources[s->selected],q);
}
