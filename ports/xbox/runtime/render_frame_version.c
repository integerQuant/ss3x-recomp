#include "rendering/render_frame_version.h"
#include "rendering/renderer_clear.h"
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#define FRAME_IMAGES 5u
struct ssx3_native_render_frame_resource {
 struct ssx3_native_render_frame_resource *next;
 struct ssx3_native_render_frame_resource *image_next;
 struct ssx3_native_render_frame_version *frame;
 struct ssx3_vk_image *current;
 struct ssx3_native_render_image_version *initial;
 struct ssx3_native_render_frame_image_info info;
};
struct ssx3_native_render_frame_operation {
 struct ssx3_native_render_frame_operation *next;
 enum ssx3_native_render_frame_operation_kind kind;
 struct ssx3_native_render_frame_resource *resource[FRAME_IMAGES];
 struct ssx3_vk_image *source[FRAME_IMAGES];
 struct ssx3_native_frame_packet *packets[SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT];
 struct ssx3_native_render_frame_clear clear;
 struct ssx3_native_render_frame_antialias antialias;
 unsigned count,cursor;uint32_t color_level;
};
struct ssx3_native_render_frame_version {
 struct ssx3_native_render_frame_version **owner;
 struct ssx3_vk_context *context;
 struct ssx3_native_render_frame_operation *first,*last,*pending;
 struct ssx3_native_render_frame_resource *resources;
 struct ssx3_native_render_frame_resource *output;unsigned output_ready;
 unsigned sealed,closing,borrows;
};
static int owner(const struct ssx3_native_render_frame_version *f){return f&&f->owner&&*f->owner==f&&f->context&&f->context->original_self==f->context&&pthread_equal(f->context->creator,pthread_self());}
static struct ssx3_vk_image *identity(struct ssx3_vk_image *image){return image&&image->resolve_parent?image->resolve_parent:image;}
enum ssx3_vk_status ssx3_native_render_frame_version_open(struct ssx3_native_render_frame_version **out,struct ssx3_vk_context *c){
 if(!out||*out||!c||c->original_self!=c||!c->device)return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 struct ssx3_native_render_frame_version *f=calloc(1,sizeof *f);if(!f)return SSX3_VK_NOMEM;
 enum ssx3_vk_status status=ssx3_vk_child_open(c);if(status){free(f);return status;}
 f->owner=out;f->context=c;*out=f;return SSX3_VK_OK;
}
static enum ssx3_vk_status begin(struct ssx3_native_render_frame_version *f,const struct ssx3_vk_runtime_draw_target *target,enum ssx3_native_render_frame_operation_kind kind){
 if(!owner(f)||!target||(!target->color&&!target->depth)||f->sealed||f->closing||f->pending||f->output_ready)return SSX3_VK_ARGUMENT;
 if((target->color&&target->color->owner!=f->context)||(target->depth&&target->depth->owner!=f->context)||(target->color&&target->color_level>=target->color->levels))return SSX3_VK_ARGUMENT;
 struct ssx3_native_render_frame_operation *op=calloc(1,sizeof *op);if(!op)return SSX3_VK_NOMEM;
 op->kind=kind;op->source[0]=target->color;op->source[1]=target->depth;op->source[2]=identity(target->texture);op->source[3]=identity(target->lightmap);op->source[4]=identity(target->reflection);op->color_level=target->color_level;
 for(unsigned i=2;i<FRAME_IMAGES;i++)if(op->source[i]&&op->source[i]->owner!=f->context){free(op);return SSX3_VK_ARGUMENT;}
 f->pending=op;return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_native_render_frame_capture_draw(struct ssx3_native_render_frame_version *f,const struct ssx3_vk_runtime_draw_target *target,const struct ssx3_vk_runtime_draw_request *const *requests,unsigned count){
 if(!target||!target->color||!requests||!count||count>SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT)return SSX3_VK_ARGUMENT;
 if(!requests[0])return SSX3_VK_ARGUMENT;unsigned query=requests[0]->measure_visibility!=0;
 for(unsigned i=1;i<count;i++)if(!requests[i]||!!requests[i]->measure_visibility!=query)return SSX3_VK_ARGUMENT;
 enum ssx3_vk_status status=begin(f,target,query?SSX3_RENDER_FRAME_QUERY:SSX3_RENDER_FRAME_DRAW);if(status)return status;
 struct ssx3_native_render_frame_operation *op=f->pending;unsigned samples=0;
 for(unsigned i=0;i<count;i++){
  samples|=ssx3_vk_runtime_sample_mask(requests[i]);
  int error=ssx3_native_frame_packet_create(&op->packets[i],requests[i]);if(error)return error==ENOMEM?SSX3_VK_NOMEM:SSX3_VK_ARGUMENT;op->count++;
 }
 for(unsigned i=0;i<3;i++)if(!(samples&(1u<<i)))op->source[i+2]=NULL;
 return ssx3_native_render_frame_capture_finish(f);
}
enum ssx3_vk_status ssx3_native_render_frame_capture_clear(struct ssx3_native_render_frame_version *f,const struct ssx3_vk_runtime_draw_target *target,const struct ssx3_native_render_frame_clear *clear){
 if(!clear)return SSX3_VK_ARGUMENT;enum ssx3_vk_status status=begin(f,target,SSX3_RENDER_FRAME_CLEAR);if(status)return status;
 f->pending->clear=*clear;
 if(!(clear->aspects&SSX3_CLEAR_COLOR))f->pending->source[0]=NULL;
 if(!(clear->aspects&(SSX3_CLEAR_DEPTH|SSX3_CLEAR_STENCIL)))f->pending->source[1]=NULL;
 for(unsigned i=2;i<FRAME_IMAGES;i++)f->pending->source[i]=NULL;return ssx3_native_render_frame_capture_finish(f);
}
enum ssx3_vk_status ssx3_native_render_frame_capture_antialias(struct ssx3_native_render_frame_version *f,struct ssx3_vk_image *color,unsigned mode,const uint32_t viewport[4]){
 if(!color||!viewport||(mode!=1&&mode!=2)||!viewport[2]||!viewport[3]||viewport[0]>color->width||viewport[1]>color->height||viewport[2]>color->width-viewport[0]||viewport[3]>color->height-viewport[1]||color->levels!=1||color->aspect!=VK_IMAGE_ASPECT_COLOR_BIT||color->format!=VK_FORMAT_R8G8B8A8_UNORM||(color->usage&(VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT))!=(VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT))return SSX3_VK_ARGUMENT;
 struct ssx3_vk_runtime_draw_target target={.color=color};enum ssx3_vk_status s=begin(f,&target,SSX3_RENDER_FRAME_ANTIALIAS);if(s)return s;
 f->pending->antialias.mode=mode;memcpy(f->pending->antialias.viewport,viewport,sizeof f->pending->antialias.viewport);
 return ssx3_native_render_frame_capture_finish(f);
}
static enum ssx3_vk_status acquire(struct ssx3_native_render_frame_version *f,struct ssx3_vk_image *image,struct ssx3_native_render_frame_resource **out){
 struct ssx3_native_render_frame_resource *r=*out;
 if(!r){for(r=f->resources;r;r=r->next)if(r->current==image)break;
  if(!r){if(image->original_self!=image||image->owner!=f->context||!image->image||!image->view||!image->memory||!(image->usage&VK_IMAGE_USAGE_TRANSFER_SRC_BIT))return SSX3_VK_ARGUMENT;
   if(!image->layout_known)return SSX3_VK_NOT_READY;
   r=calloc(1,sizeof *r);if(!r)return SSX3_VK_NOMEM;
   r->current=image;r->frame=f;r->info=(struct ssx3_native_render_frame_image_info){image->width,image->height,image->levels,image->format,image->usage,image->aspect,image->depth_encoding,image->layout==VK_IMAGE_LAYOUT_UNDEFINED,image->samples};
   r->next=f->resources;f->resources=r;r->image_next=image->frame_users;image->frame_users=r;
  }
  *out=r;
 }
 if(r->info.undefined)return SSX3_VK_OK;
 return r->initial?ssx3_native_render_image_version_finish(r->initial):ssx3_native_render_image_version_open(f->context,&r->initial,image);
}
enum ssx3_vk_status ssx3_native_render_frame_capture_finish(struct ssx3_native_render_frame_version *f){
 if(!owner(f)||!f->pending||f->sealed)return SSX3_VK_ARGUMENT;struct ssx3_native_render_frame_operation *op=f->pending;
 while(op->cursor<FRAME_IMAGES){unsigned i=op->cursor;if(!op->source[i]){op->cursor++;continue;}
  enum ssx3_vk_status status=acquire(f,op->source[i],&op->resource[i]);if(status)return status;
  op->source[i]=NULL;op->cursor++;
 }
 /* Real target writes will change the live image. Earlier frames retain their
  * immutable baseline; a later frame must capture the resulting contents. */
 for(unsigned i=0;i<2;i++)if(op->resource[i]&&op->resource[i]->current){enum ssx3_vk_status s=ssx3_native_render_image_version_invalidate(op->resource[i]->current);if(s)return s;}
 return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_native_render_frame_capture_commit(struct ssx3_native_render_frame_version *f,unsigned count){
 if(!owner(f)||!f->pending||f->pending->cursor!=FRAME_IMAGES||f->sealed)return SSX3_VK_ARGUMENT;
 struct ssx3_native_render_frame_operation *op=f->pending;
 if(op->kind==SSX3_RENDER_FRAME_CLEAR||op->kind==SSX3_RENDER_FRAME_ANTIALIAS){if(count)return SSX3_VK_ARGUMENT;}
 else {if(!count||count>op->count)return SSX3_VK_ARGUMENT;for(unsigned i=count;i<op->count;i++)ssx3_native_frame_packet_destroy(&op->packets[i]);op->count=count;}
 f->pending=NULL;if(f->last)f->last->next=op;else f->first=op;f->last=op;return SSX3_VK_OK;
}
static void free_operation(struct ssx3_native_render_frame_operation *op){for(unsigned i=0;i<op->count;i++)ssx3_native_frame_packet_destroy(&op->packets[i]);free(op);}
static void unlink_image(struct ssx3_native_render_frame_resource *r){
 if(!r->current)return;struct ssx3_native_render_frame_resource **p=&r->current->frame_users;
 while(*p&&*p!=r)p=&(*p)->image_next;if(*p)*p=r->image_next;
 r->current=NULL;r->image_next=NULL;
}
void ssx3_native_render_frame_image_detach(struct ssx3_vk_image *image){
 image=identity(image);
 if(image)while(image->frame_users){struct ssx3_native_render_frame_resource *r=image->frame_users;
  if(r->frame->output==r){r->frame->output=NULL;r->frame->output_ready=0;}unlink_image(r);}
}
static int committed_resource(const struct ssx3_native_render_frame_version *f,const struct ssx3_native_render_frame_resource *r){
 for(const struct ssx3_native_render_frame_operation *op=f->first;op;op=op->next)
  for(unsigned i=0;i<FRAME_IMAGES;i++)if(op->resource[i]==r)return 1;
 return 0;
}
enum ssx3_vk_status ssx3_native_render_frame_capture_abort(struct ssx3_native_render_frame_version *f){
 if(!owner(f))return SSX3_VK_ARGUMENT;if(!f->pending)return SSX3_VK_OK;
 /* Uncommitted versions can include a partial copy; retire its real command
  * before dropping the borrowed source. Previously committed versions stay. */
 struct ssx3_native_render_frame_resource **link=&f->resources;
 while(*link){struct ssx3_native_render_frame_resource *r=*link;
  if(committed_resource(f,r)){link=&r->next;continue;}
  if(r->current&&r->initial&&r->current->content_version==r->initial){enum ssx3_vk_status s=ssx3_native_render_image_version_invalidate(r->current);if(s)return s;}
  if(r->initial){enum ssx3_vk_status s=ssx3_native_render_image_version_close(&r->initial);if(s)return s;}
  *link=r->next;unlink_image(r);for(unsigned i=0;i<FRAME_IMAGES;i++)if(f->pending->resource[i]==r)f->pending->resource[i]=NULL;free(r);
 }
 free_operation(f->pending);f->pending=NULL;return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_native_render_frame_external_write(struct ssx3_native_render_frame_version *f,struct ssx3_vk_image *image){
 image=identity(image);
 if(!owner(f)||!image||image->original_self!=image||image->owner!=f->context||f->pending||f->sealed||f->closing)return SSX3_VK_ARGUMENT;
 enum ssx3_vk_status status=ssx3_native_render_image_version_invalidate(image);if(status)return status;
 for(struct ssx3_native_render_frame_resource *r=f->resources;r;r=r->next)if(r->current==image){if(f->output==r){f->output=NULL;f->output_ready=0;}unlink_image(r);}
 return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_native_render_frame_prepare_output(struct ssx3_native_render_frame_version *f,struct ssx3_vk_image *image){
 image=identity(image);
 if(!owner(f)||!image||f->sealed||f->closing||f->pending||f->output_ready)return SSX3_VK_ARGUMENT;
 if(f->output&&f->output->current!=image)return SSX3_VK_ARGUMENT;
 enum ssx3_vk_status status=acquire(f,image,&f->output);if(!status)f->output_ready=1;return status;
}
const struct ssx3_native_render_frame_resource *ssx3_native_render_frame_output(const struct ssx3_native_render_frame_version *f){return f&&f->sealed?f->output:NULL;}
int ssx3_native_render_frame_version_seal(struct ssx3_native_render_frame_version *f){if(!owner(f)||f->sealed||f->closing||f->pending||!f->output_ready)return 0;f->sealed=1;for(struct ssx3_native_render_frame_resource *r=f->resources;r;r=r->next)unlink_image(r);return 1;}
enum ssx3_vk_status ssx3_native_render_frame_version_borrow(struct ssx3_native_render_frame_version *f){
 if(!owner(f)||!f->sealed||f->closing)return SSX3_VK_ARGUMENT;
 if(f->borrows==UINT32_MAX)return SSX3_VK_LIMIT;
 ++f->borrows;return SSX3_VK_OK;
}
void ssx3_native_render_frame_version_release(struct ssx3_native_render_frame_version *f){
 if(owner(f)&&f->borrows)--f->borrows;
}
struct ssx3_vk_context *ssx3_native_render_frame_version_context(struct ssx3_native_render_frame_version *f){return owner(f)&&f->sealed?f->context:NULL;}
void ssx3_native_render_frame_version_swap(struct ssx3_native_render_frame_version **a,struct ssx3_native_render_frame_version **b){
 struct ssx3_native_render_frame_version *v=*a;*a=*b;*b=v;
 if(*a)(*a)->owner=a;if(*b)(*b)->owner=b;
}
const struct ssx3_native_render_frame_operation *ssx3_native_render_frame_first(const struct ssx3_native_render_frame_version *f){return f&&f->sealed?f->first:NULL;}
const struct ssx3_native_render_frame_operation *ssx3_native_render_frame_next(const struct ssx3_native_render_frame_operation *op){return op?op->next:NULL;}
enum ssx3_native_render_frame_operation_kind ssx3_native_render_frame_kind(const struct ssx3_native_render_frame_operation *op){return op?op->kind:SSX3_RENDER_FRAME_INVALID;}
unsigned ssx3_native_render_frame_draw_count(const struct ssx3_native_render_frame_operation *op){return op?op->count:0;}
const struct ssx3_vk_runtime_draw_request *ssx3_native_render_frame_draw(const struct ssx3_native_render_frame_operation *op,unsigned index){return op&&index<op->count?ssx3_native_frame_packet_request(op->packets[index]):NULL;}
const struct ssx3_native_render_frame_resource *ssx3_native_render_frame_resource(const struct ssx3_native_render_frame_operation *op,unsigned index){return op&&index<FRAME_IMAGES?op->resource[index]:NULL;}
struct ssx3_vk_image *ssx3_native_render_frame_resource_initial(const struct ssx3_native_render_frame_resource *r){return r&&r->initial?ssx3_native_render_image_version_image(r->initial):NULL;}
int ssx3_native_render_frame_resource_info(const struct ssx3_native_render_frame_resource *r,struct ssx3_native_render_frame_image_info *out){if(!r||!out)return 0;*out=r->info;return 1;}
const struct ssx3_native_render_frame_clear *ssx3_native_render_frame_clear_value(const struct ssx3_native_render_frame_operation *op){return op&&op->kind==SSX3_RENDER_FRAME_CLEAR?&op->clear:NULL;}
const struct ssx3_native_render_frame_antialias *ssx3_native_render_frame_antialias_value(const struct ssx3_native_render_frame_operation *op){return op&&op->kind==SSX3_RENDER_FRAME_ANTIALIAS?&op->antialias:NULL;}
int ssx3_native_render_frame_color_level(const struct ssx3_native_render_frame_operation *op,uint32_t *out){if(!op||!out)return 0;*out=op->color_level;return 1;}
enum ssx3_vk_status ssx3_native_render_frame_version_close(struct ssx3_native_render_frame_version **slot){
 if(!slot||!*slot)return SSX3_VK_ARGUMENT;struct ssx3_native_render_frame_version *f=*slot;if(!owner(f)||f->owner!=slot)return SSX3_VK_ARGUMENT;
 if(f->borrows)return SSX3_VK_BUSY;
 f->closing=1;if(f->pending){enum ssx3_vk_status s=ssx3_native_render_frame_capture_abort(f);if(s)return s;}
 while(f->resources){struct ssx3_native_render_frame_resource *r=f->resources;if(r->initial){enum ssx3_vk_status s=ssx3_native_render_image_version_close(&r->initial);if(s)return s;}f->resources=r->next;unlink_image(r);free(r);}
 while(f->first){struct ssx3_native_render_frame_operation *op=f->first;f->first=op->next;free_operation(op);}
 if(!f->context->device_lost&&(f->context->submission_in_use||f->context->command_state!=SSX3_VK_IDLE))return SSX3_VK_BUSY;
 enum ssx3_vk_status status=ssx3_vk_child_close(f->context);if(status)return status;
 free(f);*slot=NULL;return SSX3_VK_OK;
}
