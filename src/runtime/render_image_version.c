#include "rendering/render_image_version.h"
#include <pthread.h>
#include <stdlib.h>
struct ssx3_native_render_image_version {
 unsigned references;
 struct ssx3_vk_context *context;
 struct ssx3_vk_image image,*source;
 struct ssx3_vk_image *cache_image;
 VkImageLayout source_layout,resolve_layout;
 uint64_t attempt,submission;
 unsigned command_owned,submitted,complete;enum ssx3_vk_status failure;
};
static int owner(struct ssx3_native_render_image_version *v){
 return v&&v->references&&v->context&&v->context->original_self==v->context&&pthread_equal(v->context->creator,pthread_self());
}
static void barrier(struct ssx3_vk_context *c,struct ssx3_vk_image *image,VkImageLayout old,VkImageLayout next,VkPipelineStageFlags from,VkPipelineStageFlags to,VkAccessFlags src,VkAccessFlags dst){
 VkImageMemoryBarrier b={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.srcAccessMask=src,.dstAccessMask=dst,.oldLayout=old,.newLayout=next,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.image=image->image,.subresourceRange={image->aspect,0,image->levels,0,1}};
 vkCmdPipelineBarrier(c->command,from,to,0,0,NULL,0,NULL,1,&b);
}
enum ssx3_vk_status ssx3_native_render_image_version_open(struct ssx3_vk_context *c,struct ssx3_native_render_image_version **out,struct ssx3_vk_image *source){
 if(!c||c->original_self!=c||!out||*out||!source||source->owner!=c||source->original_self!=source||!source->image||!source->view||!source->memory||!source->layout_known||!(source->usage&VK_IMAGE_USAGE_TRANSFER_SRC_BIT))return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 /* Undefined content has no transferable prior value.  The frame owner must
  * represent its initializing clear rather than snapshot unspecified data. */
 if(source->layout==VK_IMAGE_LAYOUT_UNDEFINED)return SSX3_VK_NOT_READY;
 if(source->samples!=VK_SAMPLE_COUNT_1_BIT&&(!source->resolve||!source->resolve->layout_known||source->resolve->layout==VK_IMAGE_LAYOUT_UNDEFINED))return SSX3_VK_NOT_READY;
 if(c->device_lost)return SSX3_VK_DEVICE_LOST;
 if(source->content_version){struct ssx3_native_render_image_version *existing=source->content_version;
  if(!owner(existing)||existing->references==UINT32_MAX)return SSX3_VK_LIMIT;
  existing->references++;*out=existing;return ssx3_native_render_image_version_finish(existing);
 }
 if(c->closing||c->command_state!=SSX3_VK_IDLE||c->submission_in_use)return SSX3_VK_BUSY;
 struct ssx3_native_render_image_version *v=calloc(1,sizeof *v);if(!v)return SSX3_VK_NOMEM;
 v->references=2;v->context=c;v->source=source;v->cache_image=source;v->source_layout=source->layout;source->content_version=v;*out=v;
 VkImageUsageFlags usage=source->usage|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT;
 enum ssx3_vk_status status=ssx3_vk_image_open_samples(c,&v->image,source->width,source->height,source->levels,source->format,usage,source->aspect,source->depth_encoding,source->samples);
 if(status){v->failure=status;return status;}
 v->command_owned=1;status=ssx3_vk_command_begin(c);if(status){v->failure=status;return status;}
 VkPipelineStageFlags old_stage=v->source_layout==VK_IMAGE_LAYOUT_UNDEFINED?VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT:VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
 VkAccessFlags old_access=VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT;
 barrier(c,source,v->source_layout,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,old_stage,VK_PIPELINE_STAGE_TRANSFER_BIT,old_access,VK_ACCESS_TRANSFER_READ_BIT);
 barrier(c,&v->image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,VK_ACCESS_TRANSFER_WRITE_BIT);
 VkImageCopy regions[28];uint32_t count=0;
 const VkImageAspectFlags aspects[]={VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_ASPECT_DEPTH_BIT,VK_IMAGE_ASPECT_STENCIL_BIT};
 for(unsigned a=0;a<3;a++)if(source->aspect&aspects[a])for(uint32_t level=0;level<source->levels;level++){
  uint32_t w=source->width>>level,h=source->height>>level;if(!w)w=1;if(!h)h=1;
  regions[count++]=(VkImageCopy){.srcSubresource={aspects[a],level,0,1},.dstSubresource={aspects[a],level,0,1},.extent={w,h,1}};
 }
 vkCmdCopyImage(c->command,source->image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,v->image.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,count,regions);
 if(source->resolve){
  struct ssx3_vk_image *from=source->resolve,*to=v->image.resolve;v->resolve_layout=from->layout;
  barrier(c,from,v->resolve_layout,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT);
  barrier(c,to,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,VK_ACCESS_TRANSFER_WRITE_BIT);
  vkCmdCopyImage(c->command,from->image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,to->image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,count,regions);
  barrier(c,from,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,v->resolve_layout,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_ACCESS_TRANSFER_READ_BIT,VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT);
  barrier(c,to,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_GENERAL,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT);
 }
 if(v->source_layout!=VK_IMAGE_LAYOUT_UNDEFINED)barrier(c,source,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,v->source_layout,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_ACCESS_TRANSFER_READ_BIT,VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT);
 barrier(c,&v->image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_GENERAL,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT);
 uint64_t before=c->attempted;status=ssx3_vk_command_submit(c,0,NULL,NULL,0,NULL);
 if(c->attempted!=before)v->attempt=c->attempted;
 if(status){if(c->submission_in_use){source->layout_known=0;v->image.layout_known=0;if(source->resolve){source->resolve->layout_known=0;v->image.resolve->layout_known=0;}}v->failure=status;return status;}
 v->submitted=1;v->submission=c->submitted;source->layout_known=0;v->image.layout_known=0;
 if(source->resolve){source->resolve->layout_known=0;v->image.resolve->layout_known=0;}
 return ssx3_native_render_image_version_finish(v);
}
enum ssx3_vk_status ssx3_native_render_image_version_finish(struct ssx3_native_render_image_version *v){
 if(!owner(v))return SSX3_VK_ARGUMENT;if(v->complete)return SSX3_VK_OK;if(v->failure)return v->failure;
 struct ssx3_vk_context *c=v->context;
 if(!v->submitted||!v->attempt||v->attempt!=c->attempted||v->submission!=c->submitted)return SSX3_VK_NOT_READY;
 enum ssx3_vk_status status=ssx3_vk_command_wait(c,SSX3_VK_WAIT_NS);if(status){if(status!=SSX3_VK_TIMEOUT)v->failure=status;return status;}
 v->source->layout=v->source_layout==VK_IMAGE_LAYOUT_UNDEFINED?VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:v->source_layout;v->source->layout_known=1;
 if(v->source->resolve){v->source->resolve->layout=v->resolve_layout;v->source->resolve->layout_known=1;v->image.resolve->layout=VK_IMAGE_LAYOUT_GENERAL;v->image.resolve->layout_known=1;}
 v->image.layout=VK_IMAGE_LAYOUT_GENERAL;v->image.layout_known=1;v->source=NULL;v->command_owned=0;v->complete=1;return SSX3_VK_OK;
}
struct ssx3_vk_image *ssx3_native_render_image_version_image(struct ssx3_native_render_image_version *v){return owner(v)&&v->complete?&v->image:NULL;}
enum ssx3_vk_status ssx3_native_render_image_version_close(struct ssx3_native_render_image_version **slot){
 if(!slot||!*slot)return SSX3_VK_ARGUMENT;struct ssx3_native_render_image_version *v=*slot;if(!owner(v))return SSX3_VK_ARGUMENT;
 /* Keep a cached copy only while at least one retained frame uses it. This
  * lets adjacent frames share unchanged content without an unbounded cache. */
 if(v->cache_image){struct ssx3_vk_image *image=v->cache_image;
  if(slot==&image->content_version)v->cache_image=NULL;
  else if(v->references==2){image->content_version=NULL;v->cache_image=NULL;v->references--;}
 }
 if(v->references>1){v->references--;*slot=NULL;return SSX3_VK_OK;}
 struct ssx3_vk_context *c=v->context;
 if(c->submission_in_use&&(!v->attempt||c->attempted!=v->attempt))return SSX3_VK_BUSY;
 if(!v->command_owned&&!c->device_lost&&c->command_state!=SSX3_VK_IDLE)return SSX3_VK_BUSY;
 if(v->command_owned){enum ssx3_vk_status status=ssx3_vk_retire_for_cleanup(c);if(status)return status;
  /* Cleanup may establish a real fence retirement, not a completed version. */
  if(!c->device_lost&&v->submitted&&v->source){v->source->layout=v->source_layout==VK_IMAGE_LAYOUT_UNDEFINED?VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:v->source_layout;v->source->layout_known=1;if(v->source->resolve){v->source->resolve->layout=v->resolve_layout;v->source->resolve->layout_known=1;}}
  v->command_owned=0;v->source=NULL;
 }
 enum ssx3_vk_status status=ssx3_vk_image_close(c,&v->image);if(status)return status;
 free(v);*slot=NULL;return SSX3_VK_OK;
}
static enum ssx3_vk_status invalidate_one(struct ssx3_vk_image *image){
 if(!image->content_version)return SSX3_VK_OK;
 struct ssx3_native_render_image_version *v=image->content_version;
 if(!owner(v)||image->owner!=v->context)return SSX3_VK_ARGUMENT;
 /* Do not let a pending copy outlive its real source image. A terminal
  * failed submission still has to be retired, without publishing output. */
 enum ssx3_vk_status failure=SSX3_VK_OK;
 if(v->source){
  enum ssx3_vk_status status=ssx3_native_render_image_version_finish(v);
  if(status==SSX3_VK_TIMEOUT)return status;
  if(status){failure=status;if(v->command_owned){status=ssx3_vk_retire_for_cleanup(v->context);if(status)return status;
    if(!v->context->device_lost&&v->submitted){image->layout=v->source_layout;image->layout_known=1;if(image->resolve){image->resolve->layout=v->resolve_layout;image->resolve->layout_known=1;}}
    v->command_owned=0;}
   v->source=NULL;
  }
 }
 enum ssx3_vk_status status=ssx3_native_render_image_version_close(&image->content_version);
 return status?status:failure;
}
enum ssx3_vk_status ssx3_native_render_image_version_invalidate(struct ssx3_vk_image *image){
 if(!image)return SSX3_VK_ARGUMENT;
 if(image->resolve_parent)image=image->resolve_parent;
 if(image->resolve){enum ssx3_vk_status s=invalidate_one(image->resolve);if(s)return s;}
 return invalidate_one(image);
}
