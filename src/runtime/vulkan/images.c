#include "platform/common/render_limits.h"
/* Vulkan images/transfer. Main freeze7be2770ed421ea79. */
#include "runtime/vulkan/images.h"
#include "runtime/vulkan/runtime_draw.h"
#include "runtime/vulkan/msaa_broadcast.h"
#include "runtime/render/image_version.h"
#include "runtime/render/texture_decode.h"
#include <stdlib.h>
#include "runtime/render/frame_version.h"
#include "runtime/render/depth_logical_pack.h"
#include <fenv.h>
#include <float.h>
#include <stdarg.h>
#if defined(__x86_64__) || defined(__i386__)
#include <xmmintrin.h>
#endif
_Static_assert(sizeof(float)==4 && FLT_RADIX==2 && FLT_MANT_DIG==24 && FLT_MAX_EXP==128,"Vulkan F32 readback requires IEEE binary32");
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static enum ssx3_vk_status refuse(struct ssx3_vk_context*c,enum ssx3_vk_status s,const char*op,const char*d){
 if(c&&!c->error.status){c->error.status=s;c->error.result=VK_SUCCESS;c->error.has_result=0;
 snprintf(c->error.operation,sizeof c->error.operation,"%s",op);
 snprintf(c->error.detail,sizeof c->error.detail,"%s",d?d:"");}return s;
}
static enum ssx3_vk_status refusef(struct ssx3_vk_context*c,enum ssx3_vk_status s,const char*op,const char*fmt,...){
 char d[256];va_list args;va_start(args,fmt);vsnprintf(d,sizeof d,fmt,args);va_end(args);return refuse(c,s,op,d);
}
static int nearest(void){
 if(fegetround()!=FE_TONEAREST)return 0;
#if defined(__x86_64__) || defined(__i386__)
 if((_mm_getcsr()&_MM_ROUND_MASK)!=_MM_ROUND_NEAREST)return 0;
#endif
 return 1;
}
static enum ssx3_vk_status rounding_refused(struct ssx3_vk_context*c,const char*op){
 unsigned mxcsr=0;
#if defined(__x86_64__) || defined(__i386__)
 mxcsr=_mm_getcsr()&_MM_ROUND_MASK;
#endif
 return refusef(c,SSX3_VK_PROFILE,op,"FE rounding actual=%d required=%d; MXCSR round bits actual=%#x required=0",fegetround(),FE_TONEAREST,mxcsr);
}
static enum ssx3_vk_status context(struct ssx3_vk_context*c,const char*op,unsigned cleanup){
 if(!c||c->original_self!=c||!c->owner_cookie)return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return refuse(c,SSX3_VK_THREAD,op,"creator thread required");
 if(!c->device)return refuse(c,SSX3_VK_NOT_READY,op,"actual VkDevice absent");
 if(!cleanup&&(c->closing||c->device_lost))return refuse(c,c->device_lost?SSX3_VK_DEVICE_LOST:SSX3_VK_NOT_READY,op,"closing or terminal device");
 return SSX3_VK_OK;
}
static enum ssx3_vk_status idle(struct ssx3_vk_context*c,const char*op){
 if(c->command_state==SSX3_VK_POISONED)return refuse(c,c->device_lost?SSX3_VK_DEVICE_LOST:SSX3_VK_NATIVE,op,"uncertain command quarantined");
 if(c->command_state!=SSX3_VK_IDLE)return refusef(c,SSX3_VK_BUSY,op,"command_state actual=%u required=%u; no implicit settle/replay",c->command_state,SSX3_VK_IDLE);
 return SSX3_VK_OK;
}
/* Semantic emptiness does not depend on struct padding representations. */
static int empty_image(const struct ssx3_vk_image*i){
 return i&&!i->original_self&&!i->resolve&&!i->samples&&!i->owner&&!i->owner_cookie&&!i->image&&!i->view&&!i->memory&&!i->allocation_size&&!i->reserved_size&&
 !i->width&&!i->height&&!i->levels&&!i->format&&!i->usage&&!i->aspect&&!i->layout&&!i->layout_known&&!i->depth_encoding&&!i->registered&&!i->image_id&&!i->content_version&&!i->frame_users;
}
static int empty_buffer(const struct ssx3_vk_buffer*b){
 return !b->original_self&&!b->owner&&!b->owner_cookie&&!b->buffer&&!b->memory&&!b->mapped&&!b->size&&!b->allocation_size&&!b->properties&&!b->registered;
}
static int empty_transfer(const struct ssx3_vk_transfer*t){
 return t&&!t->broadcast&&!t->extra_images[0]&&!t->extra_images[1]&&!t->extra_layouts[0]&&!t->extra_layouts[1]&&!t->original_self&&!t->owner&&!t->owner_cookie&&empty_buffer(&t->staging)&&!t->active&&!t->submitted&&!t->submission&&!t->attempt&&
 !t->loading_kind&&!t->loading_stage&&!t->loading_mask&&!t->loading_a&&!t->loading_b&&
 !t->loading_rgba[0]&&!t->loading_rgba[1]&&!t->loading_rgba[2]&&!t->loading_rgba[3]&&!t->loading_depth&&!t->loading_stencil;
}
static int image_owner(struct ssx3_vk_context*c,const struct ssx3_vk_image*i){return i&&i->original_self==i&&i->owner==c&&i->owner_cookie==c->owner_cookie&&i->registered;}
static int image_ready(struct ssx3_vk_context*c,const struct ssx3_vk_image*i){
 if(!image_owner(c,i)||!i->image||!i->view||!i->memory)return 0;
 if(i->samples==VK_SAMPLE_COUNT_1_BIT)return !i->resolve;
 return (i->samples==VK_SAMPLE_COUNT_2_BIT||i->samples==VK_SAMPLE_COUNT_4_BIT)&&i->resolve&&i->resolve->resolve_parent==i&&i->resolve->samples==VK_SAMPLE_COUNT_1_BIT&&i->resolve->width==i->width&&i->resolve->height==i->height&&i->resolve->format==i->format&&image_ready(c,i->resolve);
}
static int transfer_owner(struct ssx3_vk_context*c,const struct ssx3_vk_transfer*t){return t&&t->original_self==t&&t->owner==c&&t->owner_cookie==c->owner_cookie;}
static void reset_error(struct ssx3_vk_context*c){memset(&c->error,0,sizeof c->error);}
static enum ssx3_vk_status native(struct ssx3_vk_context*c,VkResult r,const char*op){return ssx3_vk_native_error(c,r,op,NULL);}
static int overlap(const void*a,size_t an,const void*b,size_t bn){uintptr_t av=(uintptr_t)a,bv=(uintptr_t)b;return an&&bn&&(av<=bv?bv-av<an:av-bv<bn);}
static enum ssx3_vk_status image_open_one(struct ssx3_vk_context*c,struct ssx3_vk_image*i,uint32_t w,uint32_t h,uint32_t levels,VkFormat f,VkImageUsageFlags usage,VkImageAspectFlags aspect,unsigned encoding,VkSampleCountFlagBits samples){
 enum ssx3_vk_status s=context(c,"image_open",0);if(s)return s;s=idle(c,"image_open");if(s)return s;
 if(!empty_image(i))return refuse(c,SSX3_VK_ARGUMENT,"image_open","semantically empty original image required");
 unsigned maxlevels=1;for(uint32_t n=w>h?w:h;n>1;n>>=1)maxlevels++;
 if((samples!=VK_SAMPLE_COUNT_1_BIT&&samples!=VK_SAMPLE_COUNT_2_BIT&&samples!=VK_SAMPLE_COUNT_4_BIT)||(samples!=VK_SAMPLE_COUNT_1_BIT&&levels!=1))return refuse(c,SSX3_VK_PROFILE,"image_open","unsupported sample count or multisample mip levels");
 if(!w||!h||w>8192||h>8192||!levels||levels>maxlevels||levels>14)return refusef(c,SSX3_VK_LIMIT,"image_open","geometry actual=%ux%u levels=%u; axes required1..8192 levels required1..%u",w,h,levels,maxlevels);
 VkImageUsageFlags allowed=VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
 if(!usage||(usage&~allowed))return refusef(c,SSX3_VK_PROFILE,"image_open","usage actual=%#x required nonzero subset=%#x",usage,allowed);
 /* Every admitted owner creates an actual view. Transfer-only images cannot
  * satisfy VkImageViewCreateInfo-image-04441 and are rejected before effects. */
 VkImageUsageFlags view_usage=VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
 if(!(usage&view_usage))return refusef(c,SSX3_VK_PROFILE,"image_open","usage actual=%#x required at least one view-compatible bit from=%#x",usage,view_usage);
 unsigned bc=ssx3_vk_block_bytes(f);
 if(!((bc&&c->enabled_features.textureCompressionBC&&aspect==VK_IMAGE_ASPECT_COLOR_BIT&&
       encoding==SSX3_VK_DEPTH_NONE&&samples==VK_SAMPLE_COUNT_1_BIT&&(usage&VK_IMAGE_USAGE_SAMPLED_BIT)&&
       !(usage&(VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT)))||
 (f==VK_FORMAT_R8G8B8A8_UNORM&&aspect==VK_IMAGE_ASPECT_COLOR_BIT&&encoding==SSX3_VK_DEPTH_NONE&&!(usage&VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT))||
 (f==VK_FORMAT_D32_SFLOAT&&aspect==VK_IMAGE_ASPECT_DEPTH_BIT&&encoding==SSX3_VK_DEPTH_FLOAT32&&levels==1&&!(usage&(VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT)))||
 (f==VK_FORMAT_D32_SFLOAT_S8_UINT&&aspect==(VK_IMAGE_ASPECT_DEPTH_BIT|VK_IMAGE_ASPECT_STENCIL_BIT)&&encoding==SSX3_VK_DEPTH_LOGICAL_D24S8_FROM_F32&&levels==1&&!(usage&(VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT)))))
 return refusef(c,SSX3_VK_PROFILE,"image_open","format/aspect/encoding actual=%d/%#x/%u; unsupported color, BC or depth profile",f,aspect,encoding);
 VkFormatFeatureFlags required=bc?VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT:0;
 if(usage&VK_IMAGE_USAGE_TRANSFER_SRC_BIT)required|=VK_FORMAT_FEATURE_TRANSFER_SRC_BIT;
 if(usage&VK_IMAGE_USAGE_TRANSFER_DST_BIT)required|=VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
 if(usage&VK_IMAGE_USAGE_SAMPLED_BIT)required|=VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT;
 if(usage&VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT)required|=VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT|VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT;
 if(usage&VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT)required|=VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT;
 reset_error(c);VkFormatProperties props;vkGetPhysicalDeviceFormatProperties(c->physical,f,&props);
 if((props.optimalTilingFeatures&required)!=required){char d[192];snprintf(d,sizeof d,"format=%d optimal=%#x required=%#x",f,props.optimalTilingFeatures,required);return refuse(c,SSX3_VK_PROFILE,"vkGetPhysicalDeviceFormatProperties",d);}
 VkImageFormatProperties limits;VkResult r=vkGetPhysicalDeviceImageFormatProperties(c->physical,f,VK_IMAGE_TYPE_2D,VK_IMAGE_TILING_OPTIMAL,usage,0,&limits);
 if(r!=VK_SUCCESS)return native(c,r,"vkGetPhysicalDeviceImageFormatProperties");
 if(w>limits.maxExtent.width||h>limits.maxExtent.height||levels>limits.maxMipLevels||!(limits.sampleCounts&samples))return refusef(c,SSX3_VK_LIMIT,"image_open","actual geometry=%ux%u/%u max=%ux%u/%u samples=%#x required sample1",w,h,levels,limits.maxExtent.width,limits.maxExtent.height,limits.maxMipLevels,limits.sampleCounts);
 s=ssx3_vk_child_open(c);if(s)return s;i->original_self=i;i->owner=c;i->owner_cookie=c->owner_cookie;i->registered=1;i->image_id=++c->next_image_id;
 i->samples=samples;i->width=w;i->height=h;i->levels=levels;i->format=f;i->usage=usage;i->aspect=aspect;i->depth_encoding=encoding;i->layout=VK_IMAGE_LAYOUT_UNDEFINED;i->layout_known=1;
 VkImageCreateInfo ci={.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,.imageType=VK_IMAGE_TYPE_2D,.format=f,.extent={w,h,1},.mipLevels=levels,.arrayLayers=1,.samples=samples,.tiling=VK_IMAGE_TILING_OPTIMAL,.usage=usage,.sharingMode=VK_SHARING_MODE_EXCLUSIVE,.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED};
 VkImage created_image=VK_NULL_HANDLE;r=vkCreateImage(c->device,&ci,NULL,&created_image);if(r!=VK_SUCCESS)return native(c,r,"vkCreateImage");i->image=created_image;
 VkMemoryRequirements req;vkGetImageMemoryRequirements(c->device,i->image,&req);uint32_t type;
 s=ssx3_vk_memory_type(c,req.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,0,&type);if(s)return s;
 s=ssx3_vk_memory_reserve(c,req.size);if(s)return s;i->reserved_size=req.size;
 VkMemoryAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=req.size,.memoryTypeIndex=type};
 VkDeviceMemory allocated_memory=VK_NULL_HANDLE;r=vkAllocateMemory(c->device,&ai,NULL,&allocated_memory);
 if(r!=VK_SUCCESS){native(c,r,"vkAllocateMemory(image)");struct ssx3_vk_error prior=c->error;s=ssx3_vk_memory_release(c,i->reserved_size);if(!s)i->reserved_size=0;c->error=prior;return prior.status;}
 i->memory=allocated_memory;i->allocation_size=req.size;r=vkBindImageMemory(c->device,i->image,i->memory,0);if(r!=VK_SUCCESS)return native(c,r,"vkBindImageMemory");
 VkImageViewCreateInfo vi={.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,.image=i->image,.viewType=VK_IMAGE_VIEW_TYPE_2D,.format=f,.components={VK_COMPONENT_SWIZZLE_IDENTITY,VK_COMPONENT_SWIZZLE_IDENTITY,VK_COMPONENT_SWIZZLE_IDENTITY,VK_COMPONENT_SWIZZLE_IDENTITY},.subresourceRange={aspect,0,levels,0,1}};
 VkImageView created_view=VK_NULL_HANDLE;r=vkCreateImageView(c->device,&vi,NULL,&created_view);if(r!=VK_SUCCESS)return native(c,r,"vkCreateImageView");i->view=created_view;return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_image_open(struct ssx3_vk_context*c,struct ssx3_vk_image*i,uint32_t w,uint32_t h,uint32_t levels,VkFormat f,VkImageUsageFlags usage,VkImageAspectFlags aspect,unsigned encoding){
 return image_open_one(c,i,w,h,levels,f,usage,aspect,encoding,VK_SAMPLE_COUNT_1_BIT);
}
enum ssx3_vk_status ssx3_vk_image_open_samples(struct ssx3_vk_context*c,struct ssx3_vk_image*i,uint32_t w,uint32_t h,uint32_t levels,VkFormat f,VkImageUsageFlags usage,VkImageAspectFlags aspect,unsigned encoding,VkSampleCountFlagBits samples){
 enum ssx3_vk_status s=image_open_one(c,i,w,h,levels,f,usage,aspect,encoding,samples);if(s||samples==VK_SAMPLE_COUNT_1_BIT)return s;
 i->resolve=calloc(1,sizeof *i->resolve);if(!i->resolve)return refuse(c,SSX3_VK_NOMEM,"image_open","resolve owner allocation failed");
 s=image_open_one(c,i->resolve,w,h,levels,f,usage,aspect,encoding,VK_SAMPLE_COUNT_1_BIT);
 if(i->resolve->original_self==i->resolve)i->resolve->resolve_parent=i;return s;
}
struct ssx3_vk_image *ssx3_vk_image_resolved(struct ssx3_vk_image*i){return i&&i->resolve?i->resolve:i;}
enum ssx3_vk_status ssx3_vk_image_close(struct ssx3_vk_context*c,struct ssx3_vk_image*i){
 if(!i)return SSX3_VK_ARGUMENT;
 if(empty_image(i))return SSX3_VK_OK;
 enum ssx3_vk_status s=context(c,"image_close",1);if(s)return s;
 if(!image_owner(c,i))return refuse(c,SSX3_VK_ARGUMENT,"image_close","copied or wrong-core image");
 s=ssx3_native_render_image_version_invalidate(i);if(s)return s;
 ssx3_native_render_frame_image_detach(i);
 if(!c->device_lost){s=idle(c,"image_close");if(s)return s;}struct ssx3_vk_error prior=c->error;
 /* Actual attempted-submit fence retirement, including cached loss, must
  * qualify disposal BEFORE the first native view/image/memory destruction. */
 s=ssx3_vk_retire_for_cleanup(c);if(s)return s;
 s=ssx3_vk_runtime_pipeline_caches_forget_image(c,i);if(s)return s;
 if(i->resolve){s=ssx3_vk_image_close(c,i->resolve);if(s)return s;free(i->resolve);i->resolve=NULL;}
 if(i->view){vkDestroyImageView(c->device,i->view,NULL);i->view=VK_NULL_HANDLE;}
 if(i->image){vkDestroyImage(c->device,i->image,NULL);i->image=VK_NULL_HANDLE;}
 if(i->memory){vkFreeMemory(c->device,i->memory,NULL);i->memory=VK_NULL_HANDLE;i->allocation_size=0;}
 if(i->reserved_size){s=ssx3_vk_memory_release(c,i->reserved_size);if(s)return s;i->reserved_size=0;}
 s=ssx3_vk_child_close(c);if(s)return s;memset(i,0,sizeof*i);if(prior.status)c->error=prior;return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_image_barrier(struct ssx3_vk_context*c,const struct ssx3_vk_image*i,VkImageLayout old,VkImageLayout next,VkPipelineStageFlags src,VkPipelineStageFlags dst,VkAccessFlags reads,VkAccessFlags writes){
 enum ssx3_vk_status s=context(c,"image_barrier",0);if(s)return s;
 if(!image_ready(c,i))return refuse(c,SSX3_VK_ARGUMENT,"image_barrier","original complete same-core image required");
 if(c->command_state!=SSX3_VK_RECORDING||!src||!dst)return refuse(c,SSX3_VK_ARGUMENT,"image_barrier","recording command and nonzero stage masks required");
 VkImageMemoryBarrier b={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.srcAccessMask=reads,.dstAccessMask=writes,.oldLayout=old,.newLayout=next,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.image=i->image,.subresourceRange={i->aspect,0,i->levels,0,1}};
 vkCmdPipelineBarrier(c->command,src,dst,0,0,NULL,0,NULL,1,&b);return SSX3_VK_OK;
}

enum ssx3_vk_status ssx3_vk_transfer_close(struct ssx3_vk_context*c,struct ssx3_vk_transfer*t){
 if(!t)return SSX3_VK_ARGUMENT;
 if(empty_transfer(t))return SSX3_VK_OK;
 enum ssx3_vk_status s=context(c,"transfer_close",1);if(s)return s;
 if(!transfer_owner(c,t))return refuse(c,SSX3_VK_ARGUMENT,"transfer_close","copied or wrong-core scratch");
 struct ssx3_vk_error prior=c->error;
 if(c->submission_in_use&&(!t->active||!t->attempt||t->attempt!=c->attempted))
  return refusef(c,SSX3_VK_BUSY,"transfer_close","scratch active=%u attempt=%llu required core attempted=%llu; foreign attempt cannot be settled",t->active,(unsigned long long)t->attempt,(unsigned long long)c->attempted);
 if(!c->device_lost&&t->active&&(c->command_state==SSX3_VK_RECORDING||c->command_state==SSX3_VK_EXECUTABLE)){
  if(t->submitted||c->submission_in_use)return refuse(c,SSX3_VK_NATIVE,"transfer_close","accepted or possibly in-use command cannot be discarded");
  s=ssx3_vk_command_discard(c);if(s)return s;
 }
 /* Loss from submit is not retirement. This performs the actual bounded
  * attempt fence wait even when cached loss exists; SUCCESS/LOSS authorize
  * disposal only. A current timeout/error retains the whole owner prefix. */
 s=ssx3_vk_retire_for_cleanup(c);if(s)return s;
 if(!c->device_lost){s=idle(c,"transfer_close");if(s)return s;}
 if(t->broadcast){s=ssx3_vk_msaa_broadcast_close(&t->broadcast);if(s)return s;}
 s=ssx3_vk_buffer_close(c,&t->staging);if(s)return s;
 memset(t,0,sizeof*t);if(prior.status)c->error=prior;return SSX3_VK_OK;
}
static enum ssx3_vk_status prepare(struct ssx3_vk_context*c,struct ssx3_vk_transfer*t,const char*op){
 enum ssx3_vk_status s=context(c,op,0);if(s)return s;s=idle(c,op);if(s)return s;
 if(!t)return refuse(c,SSX3_VK_ARGUMENT,op,"persistent scratch absent");
 if(!empty_transfer(t)){
  if(!transfer_owner(c,t)||t->active)return refuse(c,SSX3_VK_BUSY,op,"original idle scratch required; explicitly discard outstanding operation");
  s=ssx3_vk_transfer_close(c,t);if(s)return s;
 }
 t->original_self=t;t->owner=c;t->owner_cookie=c->owner_cookie;reset_error(c);return SSX3_VK_OK;
}
static enum ssx3_vk_status begin(struct ssx3_vk_context*c,struct ssx3_vk_transfer*t){
 /* Own the attempted command even when native begin fails unsubmitted in
  * EXECUTABLE state. Explicit close then discards that exact native prefix. */
 t->active=1;return ssx3_vk_command_begin(c);
}
void ssx3_vk_transfer_broadcast_complete(struct ssx3_vk_transfer *t)
{if(t&&t->original_self==t&&t->owner&&t->submitted&&t->attempt==t->owner->attempted&&t->owner->command_state==SSX3_VK_IDLE&&t->owner->completed>=t->submission)ssx3_vk_msaa_broadcast_complete(t->broadcast);}
static enum ssx3_vk_status submit(struct ssx3_vk_context*c,struct ssx3_vk_transfer*t,struct ssx3_vk_image*a,struct ssx3_vk_image*b,VkImageLayout next){
 uint64_t before=c->attempted;
 enum ssx3_vk_status s=ssx3_vk_command_submit(c,0,NULL,NULL,0,NULL);
 if(c->attempted!=before)t->attempt=c->attempted;
 if(!s||c->command_state==SSX3_VK_PENDING||c->command_state==SSX3_VK_POISONED){
  a->layout_known=0;if(b)b->layout_known=0;
  for(unsigned n=0;n<2;n++)if(t->extra_images[n])t->extra_images[n]->layout_known=0;
  ssx3_vk_msaa_broadcast_pending(t->broadcast);
 }
 if(s)return s;
 t->submitted=1;t->submission=c->submitted;
 s=ssx3_vk_command_wait(c,SSX3_VK_WAIT_NS);if(s)return s;
 a->layout=next;a->layout_known=1;if(b){b->layout=next;b->layout_known=1;}
 for(unsigned n=0;n<2;n++)if(t->extra_images[n]){t->extra_images[n]->layout=t->extra_layouts[n];t->extra_images[n]->layout_known=1;}
 ssx3_vk_transfer_broadcast_complete(t);t->active=0;return SSX3_VK_OK;
}
static enum ssx3_vk_status to_transfer(struct ssx3_vk_context*c,struct ssx3_vk_image*i,VkImageLayout next,VkAccessFlags access,unsigned discard){
 if(!i->layout_known&&!discard)return refuse(c,SSX3_VK_NOT_READY,"image_transition","uncertain layout; explicit fresh wholeclear required");
 VkImageLayout old=i->layout_known?i->layout:VK_IMAGE_LAYOUT_UNDEFINED;
 return ssx3_vk_image_barrier(c,i,old,next,old==VK_IMAGE_LAYOUT_UNDEFINED?VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT:VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,old==VK_IMAGE_LAYOUT_UNDEFINED?0:VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT,access);
}
enum ssx3_vk_status ssx3_vk_images_copy_color(struct ssx3_vk_context*c,struct ssx3_vk_transfer*t,struct ssx3_vk_image*source,struct ssx3_vk_image*destination){
 enum ssx3_vk_status s=context(c,"copy color",0);if(s)return s;
 if(!image_ready(c,source)||!image_ready(c,destination)||source==destination||source->format!=VK_FORMAT_R8G8B8A8_UNORM||destination->format!=source->format||!(source->usage&VK_IMAGE_USAGE_TRANSFER_SRC_BIT)||!(destination->usage&VK_IMAGE_USAGE_TRANSFER_DST_BIT)||source->width!=destination->width||source->height!=destination->height||!source->layout_known)return SSX3_VK_ARGUMENT;
 struct ssx3_vk_image *a=ssx3_vk_image_resolved(source),*b=ssx3_vk_image_resolved(destination);
 if(!a||!b||a==b)return SSX3_VK_ARGUMENT;
 if(!a->layout_known||a->layout==VK_IMAGE_LAYOUT_UNDEFINED)return SSX3_VK_NOT_READY;
 s=ssx3_native_render_image_version_invalidate(destination);if(s)return s;ssx3_native_render_frame_image_detach(destination);if(b!=destination)ssx3_native_render_frame_image_detach(b);
 s=prepare(c,t,"copy color");if(s)return s;
 unsigned exact=source->samples>1&&source->samples==destination->samples;
 if(destination->samples>1&&!exact){s=ssx3_vk_msaa_broadcast_prepare(c,&t->broadcast,destination);if(s)return s;}
 s=begin(c,t);if(s)return s;
 VkImageCopy region={.srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.extent={source->width,source->height,1}};
 if(exact){
  s=to_transfer(c,source,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_ACCESS_TRANSFER_READ_BIT,0);if(s)return s;
  s=to_transfer(c,destination,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_ACCESS_TRANSFER_WRITE_BIT,1);if(s)return s;
  vkCmdCopyImage(c->command,source->image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,destination->image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&region);
  s=ssx3_vk_image_barrier(c,destination,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT);if(s)return s;
  t->extra_images[0]=source;t->extra_images[1]=destination;t->extra_layouts[0]=t->extra_layouts[1]=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
 }
 s=to_transfer(c,a,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_ACCESS_TRANSFER_READ_BIT,0);if(s)return s;
 s=to_transfer(c,b,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_ACCESS_TRANSFER_WRITE_BIT,1);if(s)return s;
 vkCmdCopyImage(c->command,a->image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,b->image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&region);
 s=ssx3_vk_image_barrier(c,b,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT);if(s)return s;
 if(t->broadcast){s=ssx3_vk_msaa_broadcast_record(t->broadcast,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);if(s)return s;}
 return submit(c,t,a,b,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
}
static void buffer_barrier(struct ssx3_vk_context*c,struct ssx3_vk_buffer*b,unsigned upload){
 VkBufferMemoryBarrier x={.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,.srcAccessMask=upload?VK_ACCESS_HOST_WRITE_BIT:VK_ACCESS_TRANSFER_WRITE_BIT,.dstAccessMask=upload?VK_ACCESS_TRANSFER_READ_BIT:VK_ACCESS_HOST_READ_BIT,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.buffer=b->buffer,.offset=0,.size=VK_WHOLE_SIZE};
 vkCmdPipelineBarrier(c->command,upload?VK_PIPELINE_STAGE_HOST_BIT:VK_PIPELINE_STAGE_TRANSFER_BIT,upload?VK_PIPELINE_STAGE_TRANSFER_BIT:VK_PIPELINE_STAGE_HOST_BIT,0,0,NULL,1,&x,0,NULL);
}
static enum ssx3_vk_status image_upload_range(struct ssx3_vk_context*c,struct ssx3_vk_transfer*t,struct ssx3_vk_image*i,uint32_t first,uint32_t count,const struct ssx3_vk_image_level*levels){
 enum ssx3_vk_status s=context(c,"upload_sampled",0);if(s)return s;
 struct ssx3_vk_image *parent=i;i=ssx3_vk_image_resolved(i);
 if(!image_ready(c,i)||(i->format!=VK_FORMAT_R8G8B8A8_UNORM&&!ssx3_vk_block_bytes(i->format))||!(i->usage&VK_IMAGE_USAGE_TRANSFER_DST_BIT)||!(i->usage&VK_IMAGE_USAGE_SAMPLED_BIT)||!i->layout_known)return refuse(c,SSX3_VK_ARGUMENT,"upload_sampled","same-core known-layout sampled/transfer destination required");
 if(!levels||!count||count>14||first>=i->levels||count>i->levels-first)return refusef(c,SSX3_VK_ARGUMENT,"upload_sampled","supplied first=%u count=%u available=%u nonnull=%u",first,count,i->levels,levels!=NULL);
 unsigned block=ssx3_vk_block_bytes(i->format);size_t expanded=0;
 VkBufferImageCopy regions[14];memset(regions,0,sizeof regions);size_t total=0;uint32_t w=i->width>>first,h=i->height>>first;
 if(!w)w=1;if(!h)h=1;
 for(uint32_t n=0;n<count;n++){
  size_t stride=block?(size_t)((w+3)/4)*block:(size_t)w*4;
  size_t bytes=stride*(block?(h+3)/4:h);
  if(block?(!levels[n].blocks||levels[n].rgba||levels[n].block_format!=i->format):!levels[n].rgba)
   return refuse(c,SSX3_VK_ARGUMENT,"upload_sampled","payload format does not match image");
  if(levels[n].width!=w||levels[n].height!=h||levels[n].row_stride!=stride||levels[n].bytes!=bytes||bytes>64u*1024u*1024u-total)
   return refusef(c,SSX3_VK_LIMIT,"upload_sampled","level=%u actual=%ux%u bytes=%zu stride=%zu required=%ux%u bytes=%zu stride=%zu",n,levels[n].width,levels[n].height,levels[n].bytes,levels[n].row_stride,w,h,bytes,stride);
  expanded+=(size_t)w*h*4;
  regions[n]=(VkBufferImageCopy){.bufferOffset=total,.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,first+n,0,1},.imageExtent={w,h,1}};total+=bytes;w=w>1?w/2:1;h=h>1?h/2:1;
 }
 s=ssx3_native_render_image_version_invalidate(parent);if(s)return s;
 ssx3_native_render_frame_image_detach(parent);if(i!=parent)ssx3_native_render_frame_image_detach(i);
 s=prepare(c,t,"upload_sampled");if(s)return s;
 if(parent!=i){s=ssx3_vk_msaa_broadcast_prepare(c,&t->broadcast,parent);if(s)return s;}
 s=ssx3_vk_buffer_open(c,&t->staging,total,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);if(s)return s;
 for(uint32_t n=0;n<count;n++){s=ssx3_vk_buffer_write(c,&t->staging,regions[n].bufferOffset,block?levels[n].blocks:levels[n].rgba,levels[n].bytes);if(s)return s;}
 s=begin(c,t);if(s)return s;buffer_barrier(c,&t->staging,1);
 s=to_transfer(c,i,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_ACCESS_TRANSFER_WRITE_BIT,0);if(s)return s;
 vkCmdCopyBufferToImage(c->command,t->staging.buffer,i->image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,count,regions);
 s=ssx3_vk_image_barrier(c,i,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT);if(s)return s;
 if(t->broadcast){s=ssx3_vk_msaa_broadcast_record(t->broadcast,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);if(s)return s;}
 s=submit(c,t,i,NULL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
 if(!s&&block&&c->profiling_enabled){c->bc_upload_bytes+=total;c->bc_expanded_bytes+=expanded;}
 return s;
}
enum ssx3_vk_status ssx3_vk_image_upload_sampled(struct ssx3_vk_context *c,struct ssx3_vk_transfer *t,
 struct ssx3_vk_image *i,uint32_t first,uint32_t count,const struct ssx3_vk_image_level *levels)
{
 if(!levels||!count||count>14||!i)return SSX3_VK_ARGUMENT;
 if(levels->rgba||!levels->blocks||i->format!=VK_FORMAT_R8G8B8A8_UNORM)
  return image_upload_range(c,t,i,first,count,levels);
 enum ssx3_vk_status s=context(c,"expand_blocks",0);if(s)return s;
 if(!image_ready(c,i)||first>=i->levels||count>i->levels-first)return SSX3_VK_ARGUMENT;
 struct ssx3_vk_image_level decoded[14]={0};
 size_t total=0;
 for(unsigned n=0;n<count;n++){
  const struct ssx3_vk_image_level *src=&levels[n];
  unsigned block=ssx3_vk_block_bytes(src->block_format);
  unsigned w=i->width>>(first+n),h=i->height>>(first+n);
  if(!w)w=1;if(!h)h=1;
  size_t stride=(size_t)((w+3)/4)*block,bytes=(size_t)w*h*4;
  if(!block||!src->blocks||src->rgba||src->block_format!=levels->block_format||
     src->width!=w||src->height!=h||src->row_stride!=stride||src->bytes!=stride*((h+3)/4)||
     bytes>64u*1024u*1024u-total){s=SSX3_VK_LIMIT;break;}
  total+=bytes;
  unsigned char *rgba=malloc(bytes);
  if(!rgba){s=SSX3_VK_NOMEM;break;}
  decoded[n]=(struct ssx3_vk_image_level){.rgba=rgba,.width=w,.height=h,.row_stride=(size_t)w*4,.bytes=bytes};
  unsigned dxt=block==8?SSX3_GPU_DXT1:src->block_format==VK_FORMAT_BC2_UNORM_BLOCK?SSX3_GPU_DXT3:SSX3_GPU_DXT5;
  if(ssx3_gpu_texture_decode_2d_edges(dxt,w,h,src->blocks,src->bytes,rgba,bytes,(size_t)w*4)!=SSX3_GPU_DECODE_OK){
   s=SSX3_VK_PIXELS;break;
  }
 }
 if(!s)s=image_upload_range(c,t,i,first,count,decoded);
 for(unsigned n=0;n<count;n++)free((void *)decoded[n].rgba);
 return s;
}
enum ssx3_vk_status ssx3_vk_image_upload_rgba(struct ssx3_vk_context*c,struct ssx3_vk_transfer*t,struct ssx3_vk_image*i,uint32_t count,const struct ssx3_vk_image_level*levels){
 if(!i||count!=i->levels||i->format!=VK_FORMAT_R8G8B8A8_UNORM)return SSX3_VK_ARGUMENT;
 return image_upload_range(c,t,i,0,count,levels);
}
enum ssx3_vk_status ssx3_vk_image_upload_rgba_level(struct ssx3_vk_context*c,struct ssx3_vk_transfer*t,struct ssx3_vk_image*i,uint32_t level,const struct ssx3_vk_image_level*pixels){
 if(!i||i->format!=VK_FORMAT_R8G8B8A8_UNORM)return SSX3_VK_ARGUMENT;
 return image_upload_range(c,t,i,level,1,pixels);
}
enum ssx3_vk_status ssx3_vk_image_upload_initial_color(struct ssx3_vk_context*c,
 struct ssx3_vk_transfer*t,struct ssx3_vk_image*i,const void*rgba,size_t bytes){
 enum ssx3_vk_status s=context(c,"initial_color",0);if(s)return s;
 struct ssx3_vk_image *parent=i;i=ssx3_vk_image_resolved(i);
 if(!image_ready(c,i)||i->format!=VK_FORMAT_R8G8B8A8_UNORM||i->levels!=1||
    !(i->usage&VK_IMAGE_USAGE_TRANSFER_DST_BIT)||!i->layout_known||
    i->layout!=VK_IMAGE_LAYOUT_UNDEFINED||!rgba||
    bytes!=(size_t)i->width*i->height*4)
  return refuse(c,SSX3_VK_ARGUMENT,"initial_color","fresh actual color and exact source required");
 s=ssx3_native_render_image_version_invalidate(parent);if(s)return s;
 ssx3_native_render_frame_image_detach(parent);if(i!=parent)ssx3_native_render_frame_image_detach(i);
 s=prepare(c,t,"initial_color");if(s)return s;
 if(parent!=i){s=ssx3_vk_msaa_broadcast_prepare(c,&t->broadcast,parent);if(s)return s;}
 s=ssx3_vk_buffer_open(c,&t->staging,bytes,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
  VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);if(s)return s;
 s=ssx3_vk_buffer_write(c,&t->staging,0,rgba,bytes);if(s)return s;
 s=begin(c,t);if(s)return s;buffer_barrier(c,&t->staging,1);
 s=to_transfer(c,i,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_ACCESS_TRANSFER_WRITE_BIT,0);if(s)return s;
 VkBufferImageCopy region={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
  .imageExtent={i->width,i->height,1}};
 vkCmdCopyBufferToImage(c->command,t->staging.buffer,i->image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&region);
 if(t->broadcast){s=ssx3_vk_msaa_broadcast_record(t->broadcast,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);if(s)return s;}
 return submit(c,t,i,NULL,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
}
static int pair(struct ssx3_vk_context*c,struct ssx3_vk_image*color,struct ssx3_vk_image*depth,VkImageUsageFlags usage){
 return image_ready(c,color)&&color->format==VK_FORMAT_R8G8B8A8_UNORM&&color->levels==1&&(color->usage&usage)==usage&&
 (!depth||(depth!=color&&image_ready(c,depth)&&depth->levels==1&&depth->width==color->width&&depth->height==color->height&&(depth->usage&usage)==usage&&(depth->depth_encoding==SSX3_VK_DEPTH_FLOAT32||depth->depth_encoding==SSX3_VK_DEPTH_LOGICAL_D24S8_FROM_F32)));
}
enum ssx3_vk_status ssx3_vk_images_clear(struct ssx3_vk_context*c,struct ssx3_vk_transfer*t,struct ssx3_vk_image*color,struct ssx3_vk_image*depth,const unsigned char rgba[4],double value,uint32_t stencil){
 enum ssx3_vk_status s=context(c,"images_clear",0);if(s)return s;
 if(!pair(c,color,depth,VK_IMAGE_USAGE_TRANSFER_DST_BIT)||!rgba||!isfinite(value)||value<0||value>1||stencil>255)return refuse(c,SSX3_VK_ARGUMENT,"images_clear","complete same-core images/finite depth0..1/stencil0..255 required");
 if(depth&&depth->depth_encoding==SSX3_VK_DEPTH_LOGICAL_D24S8_FROM_F32&&!nearest())return rounding_refused(c,"images_clear");
 /* At RNE, binary32 error <=2^-25 on[.5,1); multiplied by
  * (2^24-1) remains <.5. Smaller intervals tighter; endpoints exact.
  * Thus the logical q round-trips through actual F32 without a nativeD24 claim. */
 float actual=(float)value;if(depth&&depth->depth_encoding==SSX3_VK_DEPTH_LOGICAL_D24S8_FROM_F32){uint32_t q=(uint32_t)floor(value*16777215.0+0.5);actual=(float)((double)q/16777215.0);}
 VkClearColorValue cv={.float32={rgba[0]/255.0f,rgba[1]/255.0f,rgba[2]/255.0f,rgba[3]/255.0f}};
 s=ssx3_native_render_image_version_invalidate(color);if(s)return s;
 if(depth){s=ssx3_native_render_image_version_invalidate(depth);if(s)return s;}
 ssx3_native_render_frame_image_detach(color);if(depth)ssx3_native_render_frame_image_detach(depth);
 s=prepare(c,t,"images_clear");if(s)return s;s=begin(c,t);if(s)return s;
 s=to_transfer(c,color,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_ACCESS_TRANSFER_WRITE_BIT,1);if(s)return s;
 VkImageSubresourceRange cr={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};vkCmdClearColorImage(c->command,color->image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,&cv,1,&cr);
 if(color->resolve){s=to_transfer(c,color->resolve,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_ACCESS_TRANSFER_WRITE_BIT,1);if(s)return s;vkCmdClearColorImage(c->command,color->resolve->image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,&cv,1,&cr);}
 if(depth){s=to_transfer(c,depth,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_ACCESS_TRANSFER_WRITE_BIT,1);if(s)return s;VkClearDepthStencilValue dv={actual,stencil};VkImageSubresourceRange dr={depth->aspect,0,1,0,1};vkCmdClearDepthStencilImage(c->command,depth->image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,&dv,1,&dr);if(depth->resolve){s=to_transfer(c,depth->resolve,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_ACCESS_TRANSFER_WRITE_BIT,1);if(s)return s;vkCmdClearDepthStencilImage(c->command,depth->resolve->image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,&dv,1,&dr);}}
 if(color->resolve)color->resolve->layout_known=0;if(depth&&depth->resolve)depth->resolve->layout_known=0;
 s=submit(c,t,color,depth,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
 if(!s){if(color->resolve){color->resolve->layout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;color->resolve->layout_known=1;}if(depth&&depth->resolve){depth->resolve->layout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;depth->resolve->layout_known=1;}}return s;
}

enum ssx3_vk_status ssx3_vk_images_readback(struct ssx3_vk_context*c,struct ssx3_vk_transfer*t,struct ssx3_vk_image*color,struct ssx3_vk_image*depth,void*rgba,size_t rgba_bytes,void*depth_out,size_t depth_bytes){
 enum ssx3_vk_status s=context(c,"images_readback",0);if(s)return s;
 color=ssx3_vk_image_resolved(color);depth=depth?ssx3_vk_image_resolved(depth):NULL;
 if(!pair(c,color,depth,VK_IMAGE_USAGE_TRANSFER_SRC_BIT)||!color->layout_known||color->layout==VK_IMAGE_LAYOUT_UNDEFINED||(depth&&(!depth->layout_known||depth->layout==VK_IMAGE_LAYOUT_UNDEFINED)))return refuse(c,SSX3_VK_NOT_READY,"images_readback","complete initialized known-layout source images required");
 size_t pixels=(size_t)color->width*color->height,n=pixels*4,total=n;unsigned recorded_here=0;
 if(!rgba||rgba_bytes!=n||(depth?(!depth_out||depth_bytes!=n):depth_out||depth_bytes)||overlap(rgba,n,depth_out,depth_bytes))return refuse(c,SSX3_VK_ARGUMENT,"images_readback","exact disjoint color/depth output spans required");
 if(depth&&depth->depth_encoding==SSX3_VK_DEPTH_LOGICAL_D24S8_FROM_F32&&!nearest())return rounding_refused(c,"images_readback");
 if(depth)total+=n;
 if(depth&&depth->depth_encoding==SSX3_VK_DEPTH_LOGICAL_D24S8_FROM_F32)total+=pixels;
 unsigned char*copy=malloc(total);if(!copy)return refuse(c,SSX3_VK_NOMEM,"images_readback","atomic candidate allocation failed");
 s=prepare(c,t,"images_readback");if(s)goto done;
 s=ssx3_vk_buffer_open(c,&t->staging,total,VK_BUFFER_USAGE_TRANSFER_DST_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT|VK_MEMORY_PROPERTY_HOST_CACHED_BIT);if(s)goto done;
 s=begin(c,t);if(s)goto done;recorded_here=1;
 s=to_transfer(c,color,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_ACCESS_TRANSFER_READ_BIT,0);if(s)goto done;
 VkBufferImageCopy region={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={color->width,color->height,1}};
 vkCmdCopyImageToBuffer(c->command,color->image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,t->staging.buffer,1,&region);
 if(depth){s=to_transfer(c,depth,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_ACCESS_TRANSFER_READ_BIT,0);if(s)goto done;
  region.bufferOffset=n;region.imageSubresource.aspectMask=VK_IMAGE_ASPECT_DEPTH_BIT;
  vkCmdCopyImageToBuffer(c->command,depth->image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,t->staging.buffer,1,&region);
  if(depth->depth_encoding==SSX3_VK_DEPTH_LOGICAL_D24S8_FROM_F32){region.bufferOffset=n*2;region.imageSubresource.aspectMask=VK_IMAGE_ASPECT_STENCIL_BIT;
   vkCmdCopyImageToBuffer(c->command,depth->image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,t->staging.buffer,1,&region);}
 }
 buffer_barrier(c,&t->staging,0);s=submit(c,t,color,depth,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);if(s)goto done;
 /* Distinct checked host plane reads after one genuine transfer fence. Neither
  * caller plane is touched if the later depth read refuses. */
 s=ssx3_vk_buffer_read(c,&t->staging,0,copy,n);if(s)goto done;
 if(depth){s=ssx3_vk_buffer_read(c,&t->staging,n,copy+n,total-n);if(s)goto done;
  for(size_t p=0;p<pixels;p++){float actual;memcpy(&actual,copy+n+p*4,4);
   if(!isfinite(actual)||actual<0||actual>1){s=refuse(c,SSX3_VK_PIXELS,"images_readback","actual copied depth nonfinite/outside0..1");goto done;}}
  if(depth->depth_encoding==SSX3_VK_DEPTH_LOGICAL_D24S8_FROM_F32){if(!nearest()){s=rounding_refused(c,"images_readback_conversion");goto done;}ssx3_gpu_depth_logical_pack(copy+n,copy+n*2,pixels);}
 }
 memcpy(rgba,copy,n);if(depth)memcpy(depth_out,copy+n,n);
done:
 /* Even a post-fence host-read refusal keeps the discarded resource candidate
  * conservatively uncertain; only explicit fresh wholeclear restores it. */
 if(s&&recorded_here&&(t->submitted||c->command_state==SSX3_VK_POISONED)){color->layout_known=0;if(depth)depth->layout_known=0;}
 free(copy);return s;
}
enum ssx3_vk_status ssx3_vk_viewport_record(struct ssx3_vk_context*c,const VkViewport*v,const VkRect2D*r,struct ssx3_vk_viewport_effects*out){
 enum ssx3_vk_status s=context(c,"viewport_record",0);if(s)return s;s=idle(c,"viewport_record");if(s)return s;
 if(!v||!r||!out||!isfinite(v->x)||!isfinite(v->y)||!isfinite(v->width)||!isfinite(v->height)||!isfinite(v->minDepth)||!isfinite(v->maxDepth)||v->x!=0||v->y!=0||v->width<1||v->height<1||v->width>SSX3_HOST_RENDER_MAX_AXIS||v->height>SSX3_HOST_RENDER_MAX_AXIS||floorf(v->width)!=v->width||floorf(v->height)!=v->height||(uint64_t)v->width*(uint64_t)v->height*4u>SSX3_HOST_RENDER_MAX_BYTES||v->minDepth!=0||v->maxDepth!=1||r->offset.x||r->offset.y||r->extent.width!=(uint32_t)v->width||r->extent.height!=(uint32_t)v->height)return refuse(c,SSX3_VK_PROFILE,"viewport_record","supported viewport/scissor depth0..1 required");
 if(c->properties.limits.maxViewportDimensions[0]<(uint32_t)v->width||c->properties.limits.maxViewportDimensions[1]<(uint32_t)v->height||c->properties.limits.viewportBoundsRange[0]>0||c->properties.limits.viewportBoundsRange[1]<v->width||c->properties.limits.viewportBoundsRange[1]<v->height)return refuse(c,SSX3_VK_LIMIT,"viewport_record","actual viewport limits refused");
 reset_error(c);struct ssx3_vk_viewport_effects e={0};e.viewport=*v;e.scissor=*r;e.attempted=1;
 s=ssx3_vk_command_begin(c);if(s)goto end;
 vkCmdSetViewport(c->command,0,1,v);vkCmdSetScissor(c->command,0,1,r);e.recorded=1;
 s=ssx3_vk_command_submit(c,0,NULL,NULL,0,NULL);if(s)goto end;
 e.submitted=1;e.submission=c->submitted;s=ssx3_vk_command_wait(c,SSX3_VK_WAIT_NS);if(!s)e.fence_completed=1;
end:*out=e;return s;
}


/* A normal finite continuation may establish layout/content facts. The
 * disposal helper deliberately cannot enter this path or promote completion. */
static enum ssx3_vk_status loading_transfer_finish(struct ssx3_vk_context*c,
 struct ssx3_vk_transfer*t,VkImageLayout layout){
 if(!transfer_owner(c,t)||!t->loading_kind)return SSX3_VK_ARGUMENT;
 if(t->loading_stage==2)return SSX3_VK_OK;
 if(c->device_lost)return SSX3_VK_DEVICE_LOST;
 if(!t->submitted||!t->submission||!t->attempt||t->attempt!=c->attempted)
  return refuse(c,SSX3_VK_NATIVE,"loading transfer resume","no accepted exact submission; discard only");
 enum ssx3_vk_status status;
 if(c->command_state==SSX3_VK_PENDING){status=ssx3_vk_command_wait(c,SSX3_VK_WAIT_NS);if(status)return status;}
 if(c->command_state!=SSX3_VK_IDLE||c->completed<t->submission)
  return refuse(c,SSX3_VK_NATIVE,"loading transfer resume","normal fence completion absent");
 t->loading_a->layout=layout;t->loading_a->layout_known=1;
 if(t->loading_b){t->loading_b->layout=layout;t->loading_b->layout_known=1;}
 if(t->loading_kind==1){if(t->loading_a->resolve){t->loading_a->resolve->layout=layout;t->loading_a->resolve->layout_known=1;}if(t->loading_b&&t->loading_b->resolve){t->loading_b->resolve->layout=layout;t->loading_b->resolve->layout_known=1;}}
 t->active=0;t->loading_stage=2;reset_error(c);return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_images_clear_selected(struct ssx3_vk_context*c,
 struct ssx3_vk_transfer*t,struct ssx3_vk_image*color,struct ssx3_vk_image*depth,
 uint32_t mask,const unsigned char rgba[4],double value,uint32_t stencil){
 enum ssx3_vk_status status=context(c,"loading clear",0);if(status)return status;
 if(!pair(c,color,depth,VK_IMAGE_USAGE_TRANSFER_DST_BIT)||!depth||!rgba||
  (mask!=3&&mask!=0xf3)||value!=1.0||stencil)
  return refuse(c,SSX3_VK_PROFILE,"loading clear","exact3/F3 full color/depth1/stencil0 profile required");
 if(!nearest())return rounding_refused(c,"loading clear");
 struct ssx3_vk_image*a=(mask&0xf0)?color:depth,*b=(mask&0xf0)?depth:NULL;
 if(t&&t->loading_kind){
  if(t->loading_kind!=1||t->loading_a!=a||t->loading_b!=b||t->loading_mask!=mask||
   memcmp(t->loading_rgba,rgba,4)||t->loading_depth!=value||t->loading_stencil!=stencil)
   return refuse(c,SSX3_VK_ARGUMENT,"loading clear resume","different exact operation");
  return loading_transfer_finish(c,t,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
 }
 status=ssx3_native_render_image_version_invalidate(a);if(status)return status;
 if(b){status=ssx3_native_render_image_version_invalidate(b);if(status)return status;}
 ssx3_native_render_frame_image_detach(a);if(b)ssx3_native_render_frame_image_detach(b);
 status=prepare(c,t,"loading clear");if(status)return status;
 t->loading_kind=1;t->loading_mask=mask;t->loading_a=a;t->loading_b=b;
 memcpy(t->loading_rgba,rgba,4);t->loading_depth=value;t->loading_stencil=stencil;
 status=begin(c,t);if(status)return status;
 if(mask&0xf0){
  status=to_transfer(c,color,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_ACCESS_TRANSFER_WRITE_BIT,1);if(status)return status;
  VkClearColorValue cv={.float32={rgba[0]/255.0f,rgba[1]/255.0f,rgba[2]/255.0f,rgba[3]/255.0f}};
  VkImageSubresourceRange range={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
  vkCmdClearColorImage(c->command,color->image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,&cv,1,&range);
  if(color->resolve){status=to_transfer(c,color->resolve,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_ACCESS_TRANSFER_WRITE_BIT,1);if(status)return status;vkCmdClearColorImage(c->command,color->resolve->image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,&cv,1,&range);}
 }
 status=to_transfer(c,depth,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_ACCESS_TRANSFER_WRITE_BIT,1);if(status)return status;
 VkClearDepthStencilValue dv={1.0f,0};VkImageSubresourceRange range={depth->aspect,0,1,0,1};
 vkCmdClearDepthStencilImage(c->command,depth->image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,&dv,1,&range);
 if(depth->resolve){status=to_transfer(c,depth->resolve,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_ACCESS_TRANSFER_WRITE_BIT,1);if(status)return status;vkCmdClearDepthStencilImage(c->command,depth->resolve->image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,&dv,1,&range);}
 if(a->resolve)a->resolve->layout_known=0;if(b&&b->resolve)b->resolve->layout_known=0;
 status=submit(c,t,a,b,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
 if(!status){if(a->resolve){a->resolve->layout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;a->resolve->layout_known=1;}if(b&&b->resolve){b->resolve->layout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;b->resolve->layout_known=1;}t->loading_stage=2;}return status;
}
enum ssx3_vk_status ssx3_vk_image_transport_undefined_rgba(struct ssx3_vk_context*c,
 struct ssx3_vk_transfer*t,struct ssx3_vk_image*color,void*rgba,size_t bytes){
 color=ssx3_vk_image_resolved(color);
 enum ssx3_vk_status status=context(c,"undefined color transport",0);if(status)return status;
 if(!pair(c,color,NULL,VK_IMAGE_USAGE_TRANSFER_SRC_BIT)||!rgba||bytes!=(size_t)color->width*color->height*4)
  return refuse(c,SSX3_VK_ARGUMENT,"undefined color transport","same-core RGBA37/exact owned output required");
 if(t&&t->loading_kind){
  if(t->loading_kind!=2||t->loading_a!=color||t->loading_b)return SSX3_VK_ARGUMENT;
  status=loading_transfer_finish(c,t,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);if(status)return status;
 }else{
  if(!color->layout_known||color->layout!=VK_IMAGE_LAYOUT_UNDEFINED)
   return refuse(c,SSX3_VK_PROFILE,"undefined color transport","only initial knownUNDEFINED image admitted");
  status=prepare(c,t,"undefined color transport");if(status)return status;
  t->loading_kind=2;t->loading_a=color;
  status=ssx3_vk_buffer_open(c,&t->staging,bytes,VK_BUFFER_USAGE_TRANSFER_DST_BIT,
   VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT|VK_MEMORY_PROPERTY_HOST_CACHED_BIT);if(status)return status;
  status=begin(c,t);if(status)return status;
  status=to_transfer(c,color,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_ACCESS_TRANSFER_READ_BIT,0);if(status)return status;
  VkBufferImageCopy region={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={color->width,color->height,1}};
  vkCmdCopyImageToBuffer(c->command,color->image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,t->staging.buffer,1,&region);
  buffer_barrier(c,&t->staging,0);
  status=submit(c,t,color,NULL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);if(status)return status;
  t->loading_stage=2;
 }
 /* Real transferred bytes, not defined pixels or a pixel-success oracle. */
 return ssx3_vk_buffer_read(c,&t->staging,0,rgba,bytes);
}

enum ssx3_vk_status ssx3_vk_images_readback_finish(struct ssx3_vk_context*c,
 struct ssx3_vk_transfer*t,struct ssx3_vk_image*color,struct ssx3_vk_image*depth,
 void*rgba,size_t bytes,void*packed,size_t depth_bytes){
 enum ssx3_vk_status status=context(c,"readback continuation",0);if(status)return status;
 color=ssx3_vk_image_resolved(color);depth=depth?ssx3_vk_image_resolved(depth):NULL;
 if(!color)return SSX3_VK_ARGUMENT;
 size_t pixels=(size_t)color->width*color->height,n=pixels*4,total=depth?n*2+pixels:n;
 if(!pair(c,color,depth,VK_IMAGE_USAGE_TRANSFER_SRC_BIT)||!transfer_owner(c,t)||t->loading_kind||!t->submitted||
  !t->attempt||t->attempt!=c->attempted||t->submission!=c->submitted||!rgba||bytes!=n||
  (depth?(!packed||depth_bytes!=n):packed||depth_bytes)||t->staging.size!=total||overlap(rgba,n,packed,depth_bytes))
  return refuse(c,SSX3_VK_ARGUMENT,"readback continuation","exact original submitted defined transfer/output required");
 if(depth&&depth->depth_encoding!=SSX3_VK_DEPTH_LOGICAL_D24S8_FROM_F32)return SSX3_VK_PROFILE;
 if(depth&&!nearest())return rounding_refused(c,"readback continuation");
 if(c->command_state==SSX3_VK_PENDING){status=ssx3_vk_command_wait(c,SSX3_VK_WAIT_NS);if(status)return status;}
 if(c->command_state!=SSX3_VK_IDLE||c->completed<t->submission)return SSX3_VK_NOT_READY;
 color->layout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;color->layout_known=1;
 if(depth){depth->layout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;depth->layout_known=1;}
 t->active=0;reset_error(c);
 unsigned char*copy=malloc(total);if(!copy)return refuse(c,SSX3_VK_NOMEM,"readback continuation allocation","malloc refused; no output publication");
 status=ssx3_vk_buffer_read(c,&t->staging,0,copy,n);if(status)goto end;
 if(depth){status=ssx3_vk_buffer_read(c,&t->staging,n,copy+n,total-n);if(status)goto end;
  for(size_t i=0;i<pixels;i++){float v;memcpy(&v,copy+n+i*4,4);if(!isfinite(v)||v<0||v>1){status=refuse(c,SSX3_VK_PIXELS,"readback continuation","actual depth nonfinite/outside0..1");goto end;}}
  for(size_t i=0;i<pixels;i++){float v;memcpy(&v,copy+n+i*4,4);uint32_t q=(uint32_t)floor((double)v*16777215.0+0.5),word=(q<<8)|copy[n*2+i];for(unsigned b=0;b<4;b++)copy[n+i*4+b]=(unsigned char)(word>>(8*b));}
 }
 memcpy(rgba,copy,n);if(depth)memcpy(packed,copy+n,n);
end:
 if(status){color->layout_known=0;if(depth)depth->layout_known=0;}free(copy);return status;
}
