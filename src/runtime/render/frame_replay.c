#include "runtime/render/frame_replay.h"
#include "rendering/renderer_clear.h"
#include "runtime/vulkan/antialias.h"
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

struct replay_image {
 struct replay_image *next;
 const struct ssx3_native_render_frame_resource *resource;
 struct ssx3_vk_image image;
 struct ssx3_native_render_frame_image_info info;
 unsigned written,owned_image;
};
struct replay_op {
 struct replay_op *next;
 const struct ssx3_native_render_frame_operation *source;
 struct ssx3_vk_runtime_draw_batch *batch;
 struct ssx3_vk_antialias *aa;
 VkImageView level_view;
 unsigned prepared;
};
struct ssx3_native_render_frame_replay {
 struct ssx3_native_render_frame_replay **slot;
 struct ssx3_vk_context *context;
 struct ssx3_native_render_frame_version *frame;
 struct ssx3_vk_runtime_pipeline_cache **cache;
 struct replay_image *images,*restore;
 struct replay_op *operations,*cursor;
 struct ssx3_native_image_clear clear;
 uint64_t attempt,submission;
 unsigned copy_owned,copy_submitted,phase,output_loans,borrowed,complete,initialized;
 VkImageLayout source_layout,source_resolve_layout;
 enum ssx3_vk_status failure;
};
enum { IDLE,RESTORE,COPY_WAIT,OPERATE,DRAW_WAIT,CLEAR_WAIT,AA_WAIT,FAILED };
static int owned(struct ssx3_native_render_frame_replay *r){return r&&r->slot&&*r->slot==r&&r->context&&r->context->original_self==r->context&&pthread_equal(r->context->creator,pthread_self());}
static struct replay_image *find(struct ssx3_native_render_frame_replay *r,const struct ssx3_native_render_frame_resource *v){for(struct replay_image *i=r->images;i;i=i->next)if(i->resource==v)return i;return NULL;}
static enum ssx3_vk_status add_image(struct ssx3_native_render_frame_replay *r,const struct ssx3_native_render_frame_resource *v,unsigned written){
 if(!v)return SSX3_VK_OK;struct replay_image *i=find(r,v);if(i){i->written|=written;return SSX3_VK_OK;}
 i=calloc(1,sizeof *i);if(!i)return SSX3_VK_NOMEM;
 if(!ssx3_native_render_frame_resource_info(v,&i->info)){free(i);return SSX3_VK_ARGUMENT;}
 i->resource=v;i->written=written;i->next=r->images;r->images=i;return SSX3_VK_OK;
}
static struct ssx3_vk_image *image(struct ssx3_native_render_frame_replay *r,const struct ssx3_native_render_frame_resource *v){
 struct replay_image *i=find(r,v);return !i?NULL:i->owned_image?&i->image:ssx3_native_render_frame_resource_initial(v);
}
enum ssx3_vk_status ssx3_native_render_frame_replay_create(struct ssx3_native_render_frame_replay **slot,struct ssx3_vk_context *c,struct ssx3_native_render_frame_version *f,struct ssx3_vk_runtime_pipeline_cache **cache){
 if(!slot||*slot||!c||c->original_self!=c||!f||ssx3_native_render_frame_version_context(f)!=c)return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 enum ssx3_vk_status s=ssx3_native_render_frame_version_borrow(f);if(s)return s;
 struct ssx3_native_render_frame_replay *r=calloc(1,sizeof *r);if(!r){ssx3_native_render_frame_version_release(f);return SSX3_VK_NOMEM;}
 r->slot=slot;r->context=c;r->frame=f;r->cache=cache;r->borrowed=1;*slot=r;
 struct replay_op **tail=&r->operations;
 for(const struct ssx3_native_render_frame_operation *op=ssx3_native_render_frame_first(f);op;op=ssx3_native_render_frame_next(op)){
  struct replay_op *p=calloc(1,sizeof *p);if(!p)return SSX3_VK_NOMEM;p->source=op;*tail=p;tail=&p->next;
  for(unsigned j=0;j<5;j++){s=add_image(r,ssx3_native_render_frame_resource(op,j),j<2);if(s)return s;}
 }
 s=add_image(r,ssx3_native_render_frame_output(f),0);if(s)return s;
 for(struct replay_image *i=r->images;i;i=i->next)if((i->owned_image=i->written||i->info.undefined)){
  struct ssx3_native_render_frame_image_info *a=&i->info;
  s=ssx3_vk_image_open_samples(c,&i->image,a->width,a->height,a->levels,a->format,a->usage|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT,a->aspect,a->depth_encoding,a->samples);if(s)return s;
 }
 r->initialized=1;return SSX3_VK_OK;
}
static void barrier(struct ssx3_vk_context *c,struct ssx3_vk_image *i,VkImageLayout old,VkImageLayout next){
 VkImageMemoryBarrier b={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.srcAccessMask=old==VK_IMAGE_LAYOUT_UNDEFINED?0:VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT,.dstAccessMask=VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT,.oldLayout=old,.newLayout=next,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.image=i->image,.subresourceRange={i->aspect,0,i->levels,0,1}};
 vkCmdPipelineBarrier(c->command,old==VK_IMAGE_LAYOUT_UNDEFINED?VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT:VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,0,0,NULL,0,NULL,1,&b);
}
static enum ssx3_vk_status copy_begin(struct ssx3_native_render_frame_replay *r,struct replay_image *i){
 struct ssx3_vk_context *c=r->context;struct ssx3_vk_image *src=ssx3_native_render_frame_resource_initial(i->resource),*dst=&i->image;
 if(!src||!src->layout_known||!dst->layout_known)return SSX3_VK_NOT_READY;
 if(src->resolve&&(!dst->resolve||!src->resolve->layout_known||!dst->resolve->layout_known))return SSX3_VK_NOT_READY;
 if(c->command_state!=SSX3_VK_IDLE||c->submission_in_use)return SSX3_VK_BUSY;
 r->copy_owned=1;enum ssx3_vk_status s=ssx3_vk_command_begin(c);if(s)return s;
 VkImageLayout sl=src->layout,dl=dst->layout;r->source_layout=sl;
 barrier(c,src,sl,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);barrier(c,dst,dl,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
 VkImageCopy regions[28];unsigned n=0;const VkImageAspectFlags aspects[]={VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_ASPECT_DEPTH_BIT,VK_IMAGE_ASPECT_STENCIL_BIT};
 for(unsigned a=0;a<3;a++)if(src->aspect&aspects[a])for(uint32_t l=0;l<src->levels;l++){
  if(n==28)return SSX3_VK_LIMIT;uint32_t w=src->width>>l,h=src->height>>l;if(!w)w=1;if(!h)h=1;
  regions[n++]=(VkImageCopy){.srcSubresource={aspects[a],l,0,1},.dstSubresource={aspects[a],l,0,1},.extent={w,h,1}};
 }
 vkCmdCopyImage(c->command,src->image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,dst->image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,n,regions);
 if(src->resolve){struct ssx3_vk_image *a=src->resolve,*b=dst->resolve;r->source_resolve_layout=a->layout;
  barrier(c,a,a->layout,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);barrier(c,b,b->layout,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
  vkCmdCopyImage(c->command,a->image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,b->image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,n,regions);
  barrier(c,a,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,r->source_resolve_layout);barrier(c,b,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_GENERAL);}
 barrier(c,src,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,sl);barrier(c,dst,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_GENERAL);
 uint64_t before=c->attempted;s=ssx3_vk_command_submit(c,0,NULL,NULL,0,NULL);if(c->attempted!=before)r->attempt=c->attempted;
 if(s){if(c->submission_in_use){src->layout_known=0;dst->layout_known=0;if(src->resolve){src->resolve->layout_known=0;dst->resolve->layout_known=0;}}return s;}
 r->submission=c->submitted;r->copy_submitted=1;src->layout_known=0;dst->layout_known=0;if(src->resolve){src->resolve->layout_known=0;dst->resolve->layout_known=0;}r->phase=COPY_WAIT;return SSX3_VK_OK;
}
static enum ssx3_vk_status prepare_draw(struct ssx3_native_render_frame_replay *r,struct replay_op *op){
 const struct ssx3_native_render_frame_operation *source=op->source;
 struct ssx3_vk_runtime_draw_target t={0};
 t.color=image(r,ssx3_native_render_frame_resource(source,0));t.depth=image(r,ssx3_native_render_frame_resource(source,1));
 t.texture=ssx3_vk_image_resolved(image(r,ssx3_native_render_frame_resource(source,2)));t.lightmap=ssx3_vk_image_resolved(image(r,ssx3_native_render_frame_resource(source,3)));t.reflection=ssx3_vk_image_resolved(image(r,ssx3_native_render_frame_resource(source,4)));
 if(!t.color||!ssx3_native_render_frame_color_level(source,&t.color_level))return SSX3_VK_ARGUMENT;
 if(t.color->levels>1){
  VkImageViewCreateInfo v={.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,.image=t.color->image,.viewType=VK_IMAGE_VIEW_TYPE_2D,.format=t.color->format,.components={VK_COMPONENT_SWIZZLE_IDENTITY,VK_COMPONENT_SWIZZLE_IDENTITY,VK_COMPONENT_SWIZZLE_IDENTITY,VK_COMPONENT_SWIZZLE_IDENTITY},.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,t.color_level,1,0,1}};
  VkResult result=vkCreateImageView(r->context->device,&v,NULL,&op->level_view);if(result!=VK_SUCCESS)return ssx3_vk_native_error(r->context,result,"replay view","create target mip view");t.color_view=op->level_view;
 }
 enum ssx3_vk_status s=ssx3_vk_runtime_draw_batch_open(r->context,r->cache,&op->batch,&t);if(s)return s;
 unsigned count=ssx3_native_render_frame_draw_count(source);
 for(unsigned n=0;n<count;n++){
  const struct ssx3_vk_runtime_draw_request *q=ssx3_native_render_frame_draw(source,n);if(!q)return SSX3_VK_ARGUMENT;
  struct ssx3_vk_runtime_draw_request copy=*q;copy.defer_submit=1;copy.source_readback=0;
  s=ssx3_vk_runtime_draw_batch_append(r->context,op->batch,&copy);if(s)return s;
 }
 op->prepared=1;return SSX3_VK_OK;
}
static enum ssx3_vk_status failed(struct ssx3_native_render_frame_replay *r,enum ssx3_vk_status s){if(s!=SSX3_VK_TIMEOUT){r->failure=s;r->phase=FAILED;}return s;}
enum ssx3_vk_status ssx3_native_render_frame_replay_finish(struct ssx3_native_render_frame_replay *r){
 if(!owned(r)||!r->initialized)return SSX3_VK_ARGUMENT;
 struct ssx3_vk_context *c=r->context;enum ssx3_vk_status s;
 if(r->phase==FAILED)return r->failure;
 for(;;){
  if(r->phase==COPY_WAIT){
   if(!r->copy_submitted||c->attempted!=r->attempt||c->submitted!=r->submission)return failed(r,SSX3_VK_BUSY);
   s=ssx3_vk_command_wait(c,SSX3_VK_WAIT_NS);if(s)return failed(r,s);
   struct ssx3_vk_image *src=ssx3_native_render_frame_resource_initial(r->restore->resource);
   src->layout=r->source_layout;src->layout_known=1;r->restore->image.layout=VK_IMAGE_LAYOUT_GENERAL;r->restore->image.layout_known=1;
   if(src->resolve){src->resolve->layout=r->source_resolve_layout;src->resolve->layout_known=1;r->restore->image.resolve->layout=VK_IMAGE_LAYOUT_GENERAL;r->restore->image.resolve->layout_known=1;}
   r->copy_owned=r->copy_submitted=0;r->restore=r->restore->next;r->phase=RESTORE;
  }
  if(r->phase==RESTORE){
   if(c->submission_in_use||c->command_state!=SSX3_VK_IDLE)return SSX3_VK_BUSY;
   while(r->restore&&!r->restore->owned_image)r->restore=r->restore->next;
   if(!r->restore){r->cursor=r->operations;r->phase=OPERATE;continue;}
   if(r->restore->info.undefined){r->restore->image.layout=VK_IMAGE_LAYOUT_UNDEFINED;r->restore->image.layout_known=1;if(r->restore->image.resolve){r->restore->image.resolve->layout=VK_IMAGE_LAYOUT_UNDEFINED;r->restore->image.resolve->layout_known=1;}r->restore=r->restore->next;continue;}
   s=copy_begin(r,r->restore);if(s)return failed(r,s);continue;
  }
  if(r->phase==DRAW_WAIT){s=ssx3_vk_runtime_draw_batch_wait(c,r->cursor->batch);if(s)return failed(r,s);r->cursor=r->cursor->next;r->phase=OPERATE;continue;}
  if(r->phase==CLEAR_WAIT){s=ssx3_native_image_clear_finish(&r->clear);if(s)return failed(r,s);s=ssx3_native_image_clear_close(&r->clear);if(s)return failed(r,s);r->cursor=r->cursor->next;r->phase=OPERATE;continue;}
  if(r->phase==AA_WAIT){s=ssx3_vk_antialias_finish(r->cursor->aa,SSX3_VK_WAIT_NS);if(s)return failed(r,s);r->cursor=r->cursor->next;r->phase=OPERATE;continue;}
  if(r->phase==OPERATE){
   if(c->submission_in_use||c->command_state!=SSX3_VK_IDLE)return SSX3_VK_BUSY;
   if(!r->cursor){r->phase=IDLE;r->complete=1;return SSX3_VK_OK;}
   struct replay_op *op=r->cursor;enum ssx3_native_render_frame_operation_kind k=ssx3_native_render_frame_kind(op->source);
   if(k==SSX3_RENDER_FRAME_ANTIALIAS){
    const struct ssx3_native_render_frame_antialias *a=ssx3_native_render_frame_antialias_value(op->source);
    if(!a)return failed(r,SSX3_VK_ARGUMENT);
    s=ssx3_vk_antialias_begin(c,&op->aa,image(r,ssx3_native_render_frame_resource(op->source,0)),(enum ssx3_vk_antialias_mode)a->mode,a->viewport);
    if(s)return failed(r,s);r->phase=AA_WAIT;continue;
   }
   if(k==SSX3_RENDER_FRAME_CLEAR){
    const struct ssx3_native_render_frame_clear *v=ssx3_native_render_frame_clear_value(op->source);uint32_t level;
    if(!v||!ssx3_native_render_frame_color_level(op->source,&level))return failed(r,SSX3_VK_ARGUMENT);
    ssx3_native_graphics_clear q={.aspects=v->aspects,.depth=v->depth,.stencil=v->stencil};memcpy(q.rgba,v->rgba,4);
    r->phase=CLEAR_WAIT;s=ssx3_native_image_clear_begin(c,&r->clear,image(r,ssx3_native_render_frame_resource(op->source,0)),level,image(r,ssx3_native_render_frame_resource(op->source,1)),&q);
    if(s)return failed(r,s);continue;
   }
   if(k!=SSX3_RENDER_FRAME_DRAW&&k!=SSX3_RENDER_FRAME_QUERY)return failed(r,SSX3_VK_ARGUMENT);
   if(!op->prepared){s=prepare_draw(r,op);if(s)return failed(r,s);}
   else {s=ssx3_vk_runtime_draw_batch_rearm(c,op->batch);if(s)return failed(r,s);}
   s=ssx3_vk_runtime_draw_batch_submit(c,op->batch);if(s)return failed(r,s);r->phase=DRAW_WAIT;continue;
  }
  return r->phase==IDLE&&r->complete?SSX3_VK_OK:SSX3_VK_ARGUMENT;
 }
}
enum ssx3_vk_status ssx3_native_render_frame_replay_execute(struct ssx3_native_render_frame_replay *r){
 if(!owned(r)||!r->initialized)return SSX3_VK_ARGUMENT;
 if(r->phase!=IDLE||r->output_loans)return SSX3_VK_BUSY;
 if(r->context->device_lost)return SSX3_VK_DEVICE_LOST;
 if(r->context->submission_in_use||r->context->command_state!=SSX3_VK_IDLE)return SSX3_VK_BUSY;
 r->complete=0;r->restore=r->images;r->phase=RESTORE;return ssx3_native_render_frame_replay_finish(r);
}
int ssx3_native_render_frame_replay_failed(const struct ssx3_native_render_frame_replay *r){return r&&r->phase==FAILED;}
int ssx3_native_render_frame_replay_has_draw(const struct ssx3_native_render_frame_replay *r){
 if(!r||!r->initialized)return 0;
 for(const struct replay_op *p=r->operations;p;p=p->next){
  enum ssx3_native_render_frame_operation_kind k=ssx3_native_render_frame_kind(p->source);
  if((k==SSX3_RENDER_FRAME_DRAW||k==SSX3_RENDER_FRAME_QUERY)&&ssx3_native_render_frame_draw_count(p->source))return 1;
 }
 return 0;
}
enum ssx3_vk_status ssx3_native_render_frame_replay_visibility_at(struct ssx3_native_render_frame_replay *r,unsigned index,unsigned draw_index,uint64_t *samples,unsigned *available){
 if(!owned(r)||!samples||!available||!r->complete||r->phase!=IDLE)return SSX3_VK_ARGUMENT;
 struct replay_op *p=r->operations;while(p&&index){p=p->next;--index;}
 if(!p||ssx3_native_render_frame_kind(p->source)!=SSX3_RENDER_FRAME_QUERY||!p->batch)return SSX3_VK_ARGUMENT;
 return ssx3_vk_runtime_draw_batch_visibility(r->context,p->batch,draw_index,samples,available);
}
enum ssx3_vk_status ssx3_native_render_frame_replay_visibility(struct ssx3_native_render_frame_replay *r,unsigned index,uint64_t *samples,unsigned *available){
 return ssx3_native_render_frame_replay_visibility_at(r,index,0,samples,available);
}
enum ssx3_vk_status ssx3_native_render_frame_replay_output_borrow(struct ssx3_native_render_frame_replay *r,struct ssx3_vk_image **out){
 if(!owned(r)||!out||*out||!r->complete||r->phase!=IDLE)return SSX3_VK_ARGUMENT;
 struct ssx3_vk_image *i=image(r,ssx3_native_render_frame_output(r->frame));if(!i||!i->layout_known||i->layout==VK_IMAGE_LAYOUT_UNDEFINED)return SSX3_VK_NOT_READY;
 i=ssx3_vk_image_resolved(i);if(!i||!i->layout_known||i->layout==VK_IMAGE_LAYOUT_UNDEFINED)return SSX3_VK_NOT_READY;
 if(r->output_loans==UINT32_MAX)return SSX3_VK_LIMIT;++r->output_loans;*out=i;return SSX3_VK_OK;
}
void ssx3_native_render_frame_replay_output_release(struct ssx3_native_render_frame_replay *r,struct ssx3_vk_image *i){if(owned(r)&&r->output_loans&&i==ssx3_vk_image_resolved(image(r,ssx3_native_render_frame_output(r->frame))))--r->output_loans;}
enum ssx3_vk_status ssx3_native_render_frame_replay_close(struct ssx3_native_render_frame_replay **slot){
 if(!slot||!*slot)return SSX3_VK_ARGUMENT;struct ssx3_native_render_frame_replay *r=*slot;if(!owned(r)||r->slot!=slot)return SSX3_VK_ARGUMENT;
 if(r->output_loans)return SSX3_VK_BUSY;struct ssx3_vk_context *c=r->context;enum ssx3_vk_status s;
 if(r->copy_owned){if(c->submission_in_use&&r->attempt!=c->attempted)return SSX3_VK_BUSY;s=ssx3_vk_retire_for_cleanup(c);if(s)return s;if(r->copy_submitted&&!c->device_lost){struct ssx3_vk_image *src=ssx3_native_render_frame_resource_initial(r->restore->resource);if(src){src->layout=r->source_layout;src->layout_known=1;if(src->resolve){src->resolve->layout=r->source_resolve_layout;src->resolve->layout_known=1;}}}r->copy_owned=0;}
 if(r->clear.active||r->clear.context||r->clear.command_owned||r->clear.submitted||r->clear.failed){
  /* Active is published together with context before command acquisition. */
  if(!r->clear.active)return SSX3_VK_NATIVE;
  s=ssx3_native_image_clear_close(&r->clear);if(s)return s;
 }
 if(r->cursor&&r->cursor->aa){s=ssx3_vk_antialias_close(&r->cursor->aa);if(s)return s;}
 /* Retire the actual currently submitted batch before visiting older
  * prepared batches: their close must not consume this later fence. */
 if(r->cursor&&r->cursor->batch){
  s=ssx3_vk_runtime_draw_batch_close(c,&r->cursor->batch);if(s)return s;
 }
 while(r->operations){struct replay_op *p=r->operations;if(p->aa){s=ssx3_vk_antialias_close(&p->aa);if(s)return s;}if(p->batch){s=ssx3_vk_runtime_draw_batch_close(c,&p->batch);if(s)return s;}if(p->level_view)vkDestroyImageView(c->device,p->level_view,NULL);r->operations=p->next;free(p);}
 while(r->images){struct replay_image *i=r->images;if(i->owned_image){s=ssx3_vk_image_close(c,&i->image);if(s)return s;}r->images=i->next;free(i);}
 if(r->borrowed)ssx3_native_render_frame_version_release(r->frame);free(r);*slot=NULL;return SSX3_VK_OK;
}
