#include "platform/common/video_driver.h"
#include "runtime/vulkan/present.h"
#include "runtime/vulkan/present_draw.h"
#include "runtime/vulkan/surface.h"
#include "platform/common/video_limits.h"
#include "platform/common/frame_profile.h"
#include <SDL.h>
#include <SDL_vulkan.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#define IMAGE_LIMIT 16u
struct ssx3_vk_present {
 ssx3_vk_present **owner;pthread_t thread;SDL_Window *window;uint32_t window_id,width,height;
 struct ssx3_vk_context *core;struct ssx3_vk_timing timing;VkSurfaceKHR surface;VkSwapchainKHR swapchain;
 VkCommandPool command_pool;VkCommandBuffer command;VkFence command_fence;
 struct ssx3_vk_present_draw *draw,*current_draw;struct ssx3_gpu_present_loan *image_loan;struct ssx3_vk_image *image_source;unsigned capture_pending,cpu_ready;enum ssx3_vk_status draw_error,cpu_error;
 uint32_t image_viewport[4];unsigned image_opaque,image_gamma,image_scale;unsigned char image_gamma_bytes[768];
 enum ssx3_vk_command_state command_state;unsigned command_in_use;
 uint64_t command_submitted;
 enum ssx3_host_video_presentation mode;
 VkFormat format;VkImage images[IMAGE_LIMIT];VkSemaphore ready[IMAGE_LIMIT];
 VkFence retired[IMAGE_LIMIT],acquire;unsigned image_count,index;
 unsigned registered,acquiring,acquired,submitted,read,queued,finished,closing,quarantined,supports_readback;
 unsigned acquire_in_use,present_in_use,queue_before_wait;
 unsigned attempt_policy; /* 0=no attempt, 1=defined, 2=first undefined. */
 VkResult acquire_retirement_result,present_retirement_result;
 unsigned has_acquire_retirement_result,has_present_retirement_result;
 struct ssx3_vk_error cleanup_error;unsigned has_cleanup_error;
 unsigned layouts[IMAGE_LIMIT],present_pending[IMAGE_LIMIT];
 struct ssx3_vk_buffer upload,readback;unsigned char *conversion;
 size_t bytes;uint64_t diagnostic_epoch;PFN_vkReleaseSwapchainImagesEXT release_images;
 struct ssx3_vk_present_effect effect;struct ssx3_vk_error error;
 struct ssx3_vk_present_terminal terminal;
};
static enum ssx3_vk_status check(ssx3_vk_present *p){
 if(!p||!p->owner||*p->owner!=p)return SSX3_VK_ARGUMENT;
 return pthread_equal(p->thread,pthread_self())?SSX3_VK_OK:SSX3_VK_THREAD;
}
static void terminal_record(ssx3_vk_present *p,enum ssx3_vk_present_terminal_kind kind,VkResult result,const char *operation){
 if(p->terminal.kind==SSX3_VK_PRESENT_TERMINAL_DEVICE_LOST||
  (p->terminal.kind!=SSX3_VK_PRESENT_TERMINAL_NONE&&kind!=SSX3_VK_PRESENT_TERMINAL_DEVICE_LOST))return;
 memset(&p->terminal,0,sizeof p->terminal);p->terminal.kind=kind;
 p->terminal.error.status=kind==SSX3_VK_PRESENT_TERMINAL_DEVICE_LOST?SSX3_VK_DEVICE_LOST:SSX3_VK_NATIVE;
 p->terminal.error.result=result;p->terminal.error.has_result=1;
 snprintf(p->terminal.error.operation,sizeof p->terminal.error.operation,"%s",operation);
 snprintf(p->terminal.error.detail,sizeof p->terminal.error.detail,"Actual terminal native result; distinct from first cause and current disposal wait; no normal reuse");
}
static enum ssx3_vk_status terminal_refusal(ssx3_vk_present *p){
 p->effect.stage=SSX3_VK_PRESENT_RELEASE;
 return p->terminal.kind==SSX3_VK_PRESENT_TERMINAL_DEVICE_LOST?SSX3_VK_DEVICE_LOST:SSX3_VK_NATIVE;
}
static enum ssx3_vk_status policy(ssx3_vk_present *p,enum ssx3_vk_status s,enum ssx3_vk_present_stage stage,const char *op,const char *detail){
 if(p->error.status){
  memset(&p->cleanup_error,0,sizeof p->cleanup_error);p->cleanup_error.status=s;
  snprintf(p->cleanup_error.operation,sizeof p->cleanup_error.operation,"%s",op);
  snprintf(p->cleanup_error.detail,sizeof p->cleanup_error.detail,"%s",detail?detail:"");
  p->has_cleanup_error=1;p->effect.stage=stage;return s;
 }
 memset(&p->error,0,sizeof p->error);p->error.status=s;
 snprintf(p->error.operation,sizeof p->error.operation,"%s",op);
 snprintf(p->error.detail,sizeof p->error.detail,"%s",detail?detail:"");p->effect.stage=stage;return s;
}
static enum ssx3_vk_status native(ssx3_vk_present *p,VkResult r,enum ssx3_vk_present_stage stage,const char *op){
 if(r==VK_ERROR_DEVICE_LOST)terminal_record(p,SSX3_VK_PRESENT_TERMINAL_DEVICE_LOST,r,op);
 else if(r==VK_ERROR_SURFACE_LOST_KHR&&(stage==SSX3_VK_PRESENT_OPEN||stage==SSX3_VK_PRESENT_ACQUIRE||stage==SSX3_VK_PRESENT_QUEUE||stage==SSX3_VK_PRESENT_RELEASE))
  terminal_record(p,SSX3_VK_PRESENT_TERMINAL_SURFACE_LOST,r,op);
 enum ssx3_vk_status s=ssx3_vk_native_error(p->core,r,op,NULL);
 if(s){
  if(!p->error.status)p->error=p->core->error;
  else {
   memset(&p->cleanup_error,0,sizeof p->cleanup_error);p->cleanup_error.status=s;
   p->cleanup_error.result=r;p->cleanup_error.has_result=1;
   snprintf(p->cleanup_error.operation,sizeof p->cleanup_error.operation,"%s",op);
   snprintf(p->cleanup_error.detail,sizeof p->cleanup_error.detail,"Actual current native refusal; same-attempt first cause retained separately");
   p->has_cleanup_error=1;
  }
  p->effect.stage=stage;
 }
 if(r==VK_ERROR_UNKNOWN||r==VK_ERROR_VALIDATION_FAILED_EXT)p->quarantined=1;
 return s;
}
static enum ssx3_vk_status lower(ssx3_vk_present *p,enum ssx3_vk_status s,enum ssx3_vk_present_stage stage,const char *operation){
 /* Operational wrappers enter only a previously nonlost creator context;
  * cleanup wrappers on cached loss already have the exact sticky terminal.
  * This newly observed wrapper LOSS is not inferred from older core.error. */
 if(s==SSX3_VK_DEVICE_LOST&&p->terminal.kind!=SSX3_VK_PRESENT_TERMINAL_DEVICE_LOST)
  terminal_record(p,SSX3_VK_PRESENT_TERMINAL_DEVICE_LOST,VK_ERROR_DEVICE_LOST,operation);
 if(s){
  if(!p->error.status){
   if(p->core->error.status)p->error=p->core->error;
   else {memset(&p->error,0,sizeof p->error);p->error.status=s;snprintf(p->error.operation,sizeof p->error.operation,"%s",operation);}
  }else {
   /* Cooperating status is current. Its core.error may be an older cause;
    * never relabel that cached VkResult as this operation's actual result. */
   memset(&p->cleanup_error,0,sizeof p->cleanup_error);p->cleanup_error.status=s;
   snprintf(p->cleanup_error.operation,sizeof p->cleanup_error.operation,"%s",operation);
   snprintf(p->cleanup_error.detail,sizeof p->cleanup_error.detail,"Current cooperating backend refusal; no current raw VkResult asserted; same-attempt first cause retained");
   p->has_cleanup_error=1;
  }
  p->effect.stage=stage;
  if(p->command_state==SSX3_VK_POISONED&&!p->core->device_lost)p->quarantined=1;}
 return s;
}
/* The presenter owns this command stream independently of the renderer's
 * command pool. Both streams submit on the same MAIN-owned queue. */
static enum ssx3_vk_status command_open(ssx3_vk_present *p){
 VkCommandPoolCreateInfo pool={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
  .queueFamilyIndex=p->core->queue_family,.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT};
 VkResult r=vkCreateCommandPool(p->core->device,&pool,NULL,&p->command_pool);
 if(r!=VK_SUCCESS)return native(p,r,SSX3_VK_PRESENT_OPEN,"vkCreateCommandPool present");
 VkCommandBufferAllocateInfo a={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
  .commandPool=p->command_pool,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1};
 r=vkAllocateCommandBuffers(p->core->device,&a,&p->command);
 if(r!=VK_SUCCESS)return native(p,r,SSX3_VK_PRESENT_OPEN,"vkAllocateCommandBuffers present");
 VkFenceCreateInfo f={.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
 r=vkCreateFence(p->core->device,&f,NULL,&p->command_fence);
 return r==VK_SUCCESS?SSX3_VK_OK:native(p,r,SSX3_VK_PRESENT_OPEN,"vkCreateFence present command");
}
static enum ssx3_vk_status command_begin(ssx3_vk_present *p){
 if(p->command_state!=SSX3_VK_IDLE||p->command_in_use)
  return policy(p,SSX3_VK_BUSY,SSX3_VK_PRESENT_TRANSFER,"present command begin","command still owned");
 VkResult r=vkResetCommandPool(p->core->device,p->command_pool,0);
 if(r!=VK_SUCCESS){p->command_state=SSX3_VK_POISONED;return native(p,r,SSX3_VK_PRESENT_TRANSFER,"vkResetCommandPool present");}
 VkCommandBufferBeginInfo b={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
 r=vkBeginCommandBuffer(p->command,&b);
 if(r!=VK_SUCCESS){p->command_state=SSX3_VK_EXECUTABLE;return native(p,r,SSX3_VK_PRESENT_TRANSFER,"vkBeginCommandBuffer present");}
 p->command_state=SSX3_VK_RECORDING;
 enum ssx3_vk_status timing=ssx3_vk_timing_begin(p->core,&p->timing,p->command,1);
 if(timing&&p->core->command_state==SSX3_VK_POISONED&&!p->core->device_lost)p->command_state=SSX3_VK_POISONED;
 return timing?lower(p,timing,SSX3_VK_PRESENT_TRANSFER,"vkCreateQueryPool/timing"):SSX3_VK_OK;
}
static enum ssx3_vk_status command_submit(ssx3_vk_present *p,VkSemaphore signal){
 if(p->command_state!=SSX3_VK_RECORDING||p->command_in_use||p->command_submitted==UINT64_MAX)
  return policy(p,SSX3_VK_BUSY,SSX3_VK_PRESENT_TRANSFER,"present command submit","command not ready");
 ssx3_vk_timing_end(&p->timing,p->command);
 VkResult r=vkEndCommandBuffer(p->command);p->command_state=SSX3_VK_EXECUTABLE;
 if(r!=VK_SUCCESS)return native(p,r,SSX3_VK_PRESENT_TRANSFER,"vkEndCommandBuffer present");
 r=vkResetFences(p->core->device,1,&p->command_fence);
 if(r!=VK_SUCCESS)return native(p,r,SSX3_VK_PRESENT_TRANSFER,"vkResetFences present command");
 VkSubmitInfo i={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&p->command,
  .signalSemaphoreCount=signal?1u:0u,.pSignalSemaphores=signal?&signal:NULL};
 p->command_in_use=1;uint64_t timing_submit=ssx3_vk_timing_clock(&p->timing);
 if(p->timing.pool){p->timing.pending=1;p->timing.serial=p->command_submitted+1;}
 r=vkQueueSubmit(p->core->queue,1,&i,p->command_fence);
 uint64_t timing_after=ssx3_vk_timing_clock(&p->timing);
 if(timing_submit&&timing_after>=timing_submit)p->timing.submit_ns=timing_after-timing_submit;
 else if(timing_submit)p->timing.clock_failed=1;
 if(r!=VK_SUCCESS){
  if(r==VK_ERROR_OUT_OF_HOST_MEMORY||r==VK_ERROR_OUT_OF_DEVICE_MEMORY){p->command_in_use=0;p->timing.pending=0;}
  else p->command_state=SSX3_VK_POISONED;
  return native(p,r,SSX3_VK_PRESENT_TRANSFER,"vkQueueSubmit present");
 }
 p->command_submitted++;p->command_state=SSX3_VK_PENDING;return SSX3_VK_OK;
}
static enum ssx3_vk_status command_retire(ssx3_vk_present *p,unsigned cleanup){
 if(p->command_in_use){
  if(p->command_state==SSX3_VK_POISONED&&!p->core->device_lost)
   return policy(p,SSX3_VK_NATIVE,SSX3_VK_PRESENT_RELEASE,"present command retirement","uncertain submission remains owned");
  uint64_t timing_wait=ssx3_vk_timing_clock(&p->timing);
  VkResult r=cleanup?vkWaitForFences(p->core->device,1,&p->command_fence,VK_TRUE,SSX3_VK_WAIT_NS):
   ssx3_vk_wait_fence(p->core,p->command_fence,SSX3_VK_WAIT_NS,1);
  ssx3_vk_timing_waited(&p->timing,timing_wait);
  if(r!=VK_SUCCESS&&r!=VK_ERROR_DEVICE_LOST)return native(p,r,SSX3_VK_PRESENT_RELEASE,"vkWaitForFences present command");
  p->command_in_use=0;
  enum ssx3_vk_status timing=ssx3_vk_timing_retire(p->core,&p->timing,r);
  if(timing){
   if(p->core->command_state==SSX3_VK_POISONED&&!p->core->device_lost)p->command_state=SSX3_VK_POISONED;
   (void)lower(p,timing,SSX3_VK_PRESENT_READBACK,"vkGetQueryPoolResults/timing");
  }
  if(r==VK_ERROR_DEVICE_LOST){p->command_state=SSX3_VK_POISONED;(void)native(p,r,SSX3_VK_PRESENT_RELEASE,"vkWaitForFences present command");return cleanup?SSX3_VK_OK:SSX3_VK_DEVICE_LOST;}
  if(p->core->device_lost){p->command_state=SSX3_VK_POISONED;return cleanup?SSX3_VK_OK:SSX3_VK_DEVICE_LOST;}
  if(timing&&p->command_state==SSX3_VK_POISONED)return timing;
  p->command_state=SSX3_VK_IDLE;return cleanup?SSX3_VK_OK:timing;
 }
 if(p->core->device_lost)return cleanup?SSX3_VK_OK:SSX3_VK_DEVICE_LOST;
 if(p->command_state==SSX3_VK_POISONED)return policy(p,SSX3_VK_NATIVE,SSX3_VK_PRESENT_RELEASE,"present command retirement","poisoned command remains owned");
 if(p->command_state!=SSX3_VK_IDLE){
  VkResult r=vkResetCommandPool(p->core->device,p->command_pool,0);
  if(r!=VK_SUCCESS){p->command_state=SSX3_VK_POISONED;return native(p,r,SSX3_VK_PRESENT_RELEASE,"vkResetCommandPool present cleanup");}
  p->command_state=SSX3_VK_IDLE;
 }
 return SSX3_VK_OK;
}
static enum ssx3_vk_status fence_wait(ssx3_vk_present *p,VkFence f,enum ssx3_vk_present_stage stage,const char *op){
 VkResult r=ssx3_vk_wait_fence(p->core,f,SSX3_VK_WAIT_NS,f==p->acquire?2:3);
 if(f==p->acquire){p->acquire_retirement_result=r;p->has_acquire_retirement_result=1;
  if(r==VK_SUCCESS||r==VK_ERROR_DEVICE_LOST)p->acquire_in_use=0;}
 else if(p->index<p->image_count&&f==p->retired[p->index]){p->present_retirement_result=r;p->has_present_retirement_result=1;
  if(r==VK_SUCCESS||r==VK_ERROR_DEVICE_LOST)p->present_in_use=0;}
 return native(p,r,stage,op);
}
static int live(ssx3_vk_present *p){return p->window&&SDL_GetWindowFromID(p->window_id)==p->window;}
static enum ssx3_vk_status dimensions(ssx3_vk_present *p){
 int w=0,h=0;if(!live(p))return policy(p,SSX3_VK_NOT_READY,SSX3_VK_PRESENT_ACQUIRE,"SDL window","window withdrawn");
 SDL_Vulkan_GetDrawableSize(p->window,&w,&h);
 if((SDL_GetWindowFlags(p->window)&SDL_WINDOW_MINIMIZED)||w!=(int)p->width||h!=(int)p->height){
  char d[160];snprintf(d,sizeof d,"actual drawable=%dx%d flags=0x%x required=%ux%u nonminimized",w,h,SDL_GetWindowFlags(p->window),p->width,p->height);
  return policy(p,SSX3_VK_NOT_READY,SSX3_VK_PRESENT_ACQUIRE,"SDL_Vulkan_GetDrawableSize",d);}
 return SSX3_VK_OK;
}
static enum ssx3_vk_status semaphore_open(ssx3_vk_present *p,unsigned i){
 VkSemaphoreCreateInfo s={.sType=VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
 VkSemaphore handle=VK_NULL_HANDLE;VkResult r=vkCreateSemaphore(p->core->device,&s,NULL,&handle);
 enum ssx3_vk_status status=native(p,r,SSX3_VK_PRESENT_OPEN,"vkCreateSemaphore");
 if(r==VK_SUCCESS)p->ready[i]=handle;
 return status;
}
static enum ssx3_vk_status fence_open(ssx3_vk_present *p,VkFence *slot,const char *operation){
 VkFenceCreateInfo f={.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};VkFence handle=VK_NULL_HANDLE;
 VkResult r=vkCreateFence(p->core->device,&f,NULL,&handle);
 enum ssx3_vk_status s=native(p,r,SSX3_VK_PRESENT_OPEN,operation);
 if(r==VK_SUCCESS)*slot=handle;
 return s;
}
static VkPresentModeKHR presentation_mode(enum ssx3_host_video_presentation mode)
{
 static const VkPresentModeKHR modes[]={VK_PRESENT_MODE_FIFO_KHR,VK_PRESENT_MODE_IMMEDIATE_KHR,VK_PRESENT_MODE_MAILBOX_KHR,VK_PRESENT_MODE_FIFO_RELAXED_KHR};
 return modes[(unsigned)mode];
}
static enum ssx3_vk_status query_modes(ssx3_vk_present *p,uint32_t *mask)
{
 VkPresentModeKHR modes[256];uint32_t count=256;
 VkResult r=vkGetPhysicalDeviceSurfacePresentModesKHR(p->core->physical,p->surface,&count,modes);
 if(r==VK_INCOMPLETE)return SSX3_VK_BUSY;
 if(r!=VK_SUCCESS)return native(p,r,SSX3_VK_PRESENT_OPEN,"vkGetPhysicalDeviceSurfacePresentModesKHR");
 if(!count||count>256)return policy(p,SSX3_VK_LIMIT,SSX3_VK_PRESENT_OPEN,"surface present modes","required complete 1..256 modes");
 uint32_t found=0;
 for(uint32_t i=0;i<count;i++)for(unsigned j=0;j<SSX3_HOST_VIDEO_PRESENT_COUNT;j++)
  if(modes[i]==presentation_mode((enum ssx3_host_video_presentation)j))found|=1u<<j;
 if(!(found&(1u<<SSX3_HOST_VIDEO_PRESENT_FIFO)))return policy(p,SSX3_VK_PROFILE,SSX3_VK_PRESENT_OPEN,"surface present modes","required FIFO baseline");
 *mask=found;return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_present_modes(ssx3_vk_present *p,uint32_t *mask)
{
 enum ssx3_vk_status s=check(p);if(s)return s;if(!mask)return SSX3_VK_ARGUMENT;
 if(p->terminal.kind!=SSX3_VK_PRESENT_TERMINAL_NONE)return terminal_refusal(p);
 if(p->core->device_lost)return SSX3_VK_DEVICE_LOST;
 if(p->closing||p->quarantined||!p->surface||!p->swapchain||!p->core->physical||!live(p))return SSX3_VK_BUSY;
 return query_modes(p,mask);
}
static enum ssx3_vk_status make_swapchain(ssx3_vk_present *p){
 VkSurfaceCapabilitiesKHR c;VkResult r=vkGetPhysicalDeviceSurfaceCapabilitiesKHR(p->core->physical,p->surface,&c);
 enum ssx3_vk_status s=native(p,r,SSX3_VK_PRESENT_OPEN,"vkGetPhysicalDeviceSurfaceCapabilitiesKHR");if(s)return s;
 const VkImageUsageFlags usage=VK_IMAGE_USAGE_TRANSFER_DST_BIT;
 if((c.supportedUsageFlags&usage)!=usage||!(c.supportedTransforms&VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR)||!(c.supportedCompositeAlpha&VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR)){
  char d[192];snprintf(d,sizeof d,"usage=0x%x transform=0x%x alpha=0x%x require transferDST/identity/opaque",c.supportedUsageFlags,c.supportedTransforms,c.supportedCompositeAlpha);
  return policy(p,SSX3_VK_PROFILE,SSX3_VK_PRESENT_OPEN,"surface capabilities",d);}
 if((c.currentExtent.width!=UINT32_MAX&&(c.currentExtent.width!=p->width||c.currentExtent.height!=p->height))||
  p->width<c.minImageExtent.width||p->width>c.maxImageExtent.width||p->height<c.minImageExtent.height||p->height>c.maxImageExtent.height){
  char d[192];snprintf(d,sizeof d,"current=%ux%u min=%ux%u max=%ux%u required=%ux%u",c.currentExtent.width,c.currentExtent.height,c.minImageExtent.width,c.minImageExtent.height,c.maxImageExtent.width,c.maxImageExtent.height,p->width,p->height);
  return policy(p,SSX3_VK_PROFILE,SSX3_VK_PRESENT_OPEN,"surface extent",d);}
 VkSurfaceFormatKHR formats[256];uint32_t count=256;
 r=vkGetPhysicalDeviceSurfaceFormatsKHR(p->core->physical,p->surface,&count,formats);
 s=native(p,r,SSX3_VK_PRESENT_OPEN,"vkGetPhysicalDeviceSurfaceFormatsKHR");if(s)return s;
 if(!count||count>256)return policy(p,SSX3_VK_LIMIT,SSX3_VK_PRESENT_OPEN,"surface formats","required complete1..256 formats");
 p->format=VK_FORMAT_UNDEFINED;
 for(uint32_t i=0;i<count;i++)if(formats[i].colorSpace==VK_COLOR_SPACE_SRGB_NONLINEAR_KHR&&formats[i].format==VK_FORMAT_R8G8B8A8_UNORM)p->format=formats[i].format;
 if(p->format==VK_FORMAT_UNDEFINED)for(uint32_t i=0;i<count;i++)if(formats[i].colorSpace==VK_COLOR_SPACE_SRGB_NONLINEAR_KHR&&formats[i].format==VK_FORMAT_B8G8R8A8_UNORM)p->format=formats[i].format;
 if(p->format==VK_FORMAT_UNDEFINED&&count==1&&formats[0].format==VK_FORMAT_UNDEFINED&&formats[0].colorSpace==VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)p->format=VK_FORMAT_R8G8B8A8_UNORM;
 if(p->format==VK_FORMAT_UNDEFINED)return policy(p,SSX3_VK_PROFILE,SSX3_VK_PRESENT_OPEN,"surface format","required RGBA8/BGRA8 UNORM SRGB_NONLINEAR");
 VkFormatProperties fp;vkGetPhysicalDeviceFormatProperties(p->core->physical,p->format,&fp);
 if((fp.optimalTilingFeatures&(VK_FORMAT_FEATURE_TRANSFER_DST_BIT|VK_FORMAT_FEATURE_BLIT_DST_BIT))!=(VK_FORMAT_FEATURE_TRANSFER_DST_BIT|VK_FORMAT_FEATURE_BLIT_DST_BIT))
  return policy(p,SSX3_VK_PROFILE,SSX3_VK_PRESENT_OPEN,"surface format features","required optimal transferDST and blitDST");
 p->supports_readback=(c.supportedUsageFlags&VK_IMAGE_USAGE_TRANSFER_SRC_BIT)&&(fp.optimalTilingFeatures&VK_FORMAT_FEATURE_TRANSFER_SRC_BIT);
 uint32_t supported=0;s=query_modes(p,&supported);if(s)return s;
 if(!(supported&(1u<<(unsigned)p->mode)))return policy(p,SSX3_VK_PROFILE,SSX3_VK_PRESENT_OPEN,"surface present mode","requested mode unsupported");
 uint32_t n=c.minImageCount;if(n<IMAGE_LIMIT)n++;if(c.maxImageCount&&n>c.maxImageCount)n=c.maxImageCount;
 if(!n||n>IMAGE_LIMIT)return policy(p,SSX3_VK_LIMIT,SSX3_VK_PRESENT_OPEN,"surface image count","required1..16 images");
 VkSwapchainCreateInfoKHR info={.sType=VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,.surface=p->surface,.minImageCount=n,
 .imageFormat=p->format,.imageColorSpace=VK_COLOR_SPACE_SRGB_NONLINEAR_KHR,.imageExtent={p->width,p->height},.imageArrayLayers=1,
 .imageUsage=usage|(p->supports_readback?VK_IMAGE_USAGE_TRANSFER_SRC_BIT:0),.imageSharingMode=VK_SHARING_MODE_EXCLUSIVE,.preTransform=VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR,
 .compositeAlpha=VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,.presentMode=presentation_mode(p->mode),.clipped=VK_FALSE,.oldSwapchain=VK_NULL_HANDLE};
 VkSwapchainKHR handle=VK_NULL_HANDLE;r=vkCreateSwapchainKHR(p->core->device,&info,NULL,&handle);
 s=native(p,r,SSX3_VK_PRESENT_OPEN,"vkCreateSwapchainKHR");if(s)return s;p->swapchain=handle;
 VkImage images[IMAGE_LIMIT];count=IMAGE_LIMIT;r=vkGetSwapchainImagesKHR(p->core->device,p->swapchain,&count,images);
 s=native(p,r,SSX3_VK_PRESENT_OPEN,"vkGetSwapchainImagesKHR");if(s)return s;
 if(!count||count>IMAGE_LIMIT)return policy(p,SSX3_VK_LIMIT,SSX3_VK_PRESENT_OPEN,"swapchain images","required complete1..16 images");
 memcpy(p->images,images,count*sizeof *images);p->image_count=count;
 for(unsigned i=0;i<count;i++){
  s=semaphore_open(p,i);if(s)return s;
  s=fence_open(p,&p->retired[i],"vkCreateFence present");if(s)return s;}
 return fence_open(p,&p->acquire,"vkCreateFence acquire");
}
enum ssx3_vk_status ssx3_vk_present_open_mode(ssx3_vk_present **out,struct ssx3_vk_context *shared,SDL_Window *window,uint32_t w,uint32_t h,enum ssx3_host_video_presentation mode){
 if(!out||*out||!shared||!window||(unsigned)mode>=SSX3_HOST_VIDEO_PRESENT_COUNT||!w||!h||w>SSX3_HOST_VIDEO_OUTPUT_MAX_AXIS||h>SSX3_HOST_VIDEO_OUTPUT_MAX_AXIS||(uint64_t)w*h*4>SIZE_MAX||(uint64_t)w*h*4>SSX3_HOST_VIDEO_OUTPUT_MAX_BYTES)return SSX3_VK_ARGUMENT;
 ssx3_vk_present *p=calloc(1,sizeof *p);if(!p)return SSX3_VK_NOMEM;
 p->owner=out;p->core=shared;p->thread=pthread_self();p->mode=mode;p->window=window;p->window_id=SDL_GetWindowID(window);p->width=w;p->height=h;p->bytes=(size_t)w*h*4;*out=p;
 const char *driver=SDL_GetCurrentVideoDriver();
 if(!ssx3_host_video_driver_supported(driver)||!(SDL_GetWindowFlags(window)&SDL_WINDOW_VULKAN))
  return policy(p,SSX3_VK_PROFILE,SSX3_VK_PRESENT_OPEN,"SDL Vulkan driver","required a supported native SDL Vulkan window");
 enum ssx3_vk_status s=dimensions(p);if(s)return s;
 unsigned n=0;if(!SDL_Vulkan_GetInstanceExtensions(window,&n,NULL)||n>61)
  return policy(p,SSX3_VK_EXTENSION,SSX3_VK_PRESENT_OPEN,"SDL_Vulkan_GetInstanceExtensions",SDL_GetError());
 const char *names[64];if(!SDL_Vulkan_GetInstanceExtensions(window,&n,names))
  return policy(p,SSX3_VK_EXTENSION,SSX3_VK_PRESENT_OPEN,"SDL_Vulkan_GetInstanceExtensions",SDL_GetError());
 const char *extra[]={VK_KHR_SURFACE_EXTENSION_NAME,VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME,VK_EXT_SURFACE_MAINTENANCE_1_EXTENSION_NAME};
 for(unsigned i=0;i<3;i++){unsigned j=0;while(j<n&&strcmp(extra[i],names[j]))j++;if(j==n)names[n++]=extra[i];}
 if(!p->core->initialized){
  s=lower(p,ssx3_vk_instance_open(p->core,n,names),SSX3_VK_PRESENT_OPEN,"ssx3_vk_instance_open");if(s)return s;
 }
 VkSurfaceKHR surface=VK_NULL_HANDLE;
 if(!SDL_Vulkan_CreateSurface(window,p->core->instance,&surface))return policy(p,SSX3_VK_NATIVE,SSX3_VK_PRESENT_OPEN,"SDL_Vulkan_CreateSurface",SDL_GetError());
 p->surface=surface;
 /* Fresh construction has no previous failing SDK operation. Only this
  * qualified envelope can identify G1 surface-support SURFACE_LOST here. */
 unsigned fresh_device_error=p->core->error.status==SSX3_VK_OK;
 if(!p->core->device)s=lower(p,ssx3_vk_device_open(p->core,p->surface),SSX3_VK_PRESENT_OPEN,"ssx3_vk_device_open");
 else {
  VkBool32 supported=VK_FALSE;VkResult result=vkGetPhysicalDeviceSurfaceSupportKHR(
   p->core->physical,p->core->queue_family,p->surface,&supported);
  if(result!=VK_SUCCESS)return native(p,result,SSX3_VK_PRESENT_OPEN,"vkGetPhysicalDeviceSurfaceSupportKHR");
  if(!supported)return policy(p,SSX3_VK_PROFILE,SSX3_VK_PRESENT_OPEN,"present queue","shared queue cannot present to replacement surface");
  s=SSX3_VK_OK;
 }
 if(s&&fresh_device_error&&p->core->error.has_result&&p->core->error.result==VK_ERROR_SURFACE_LOST_KHR)
  terminal_record(p,SSX3_VK_PRESENT_TERMINAL_SURFACE_LOST,p->core->error.result,p->core->error.operation);
 if(s)return s;
 const VkPhysicalDeviceLimits *limits=&p->core->properties.limits;
 if(w>limits->maxImageDimension2D||h>limits->maxImageDimension2D||w>limits->maxFramebufferWidth||h>limits->maxFramebufferHeight||
    w>limits->maxViewportDimensions[0]||h>limits->maxViewportDimensions[1]||limits->viewportBoundsRange[0]>0.0f||
    (float)w>limits->viewportBoundsRange[1]||(float)h>limits->viewportBoundsRange[1])
  return policy(p,SSX3_VK_LIMIT,SSX3_VK_PRESENT_OPEN,"output limits","drawable exceeds actual image, framebuffer or viewport limits");
 s=lower(p,ssx3_vk_child_open(p->core),SSX3_VK_PRESENT_OPEN,"ssx3_vk_child_open");if(s)return s;p->registered=1;
 p->release_images=(PFN_vkReleaseSwapchainImagesEXT)vkGetDeviceProcAddr(p->core->device,"vkReleaseSwapchainImagesEXT");
 if(!p->release_images)return policy(p,SSX3_VK_EXTENSION,SSX3_VK_PRESENT_OPEN,"vkReleaseSwapchainImagesEXT","required enabled EXT maintenance1 function");
 s=command_open(p);if(s)return s;
 s=make_swapchain(p);if(s)return s;
 p->effect.stage=SSX3_VK_PRESENT_NONE;return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_present_open(ssx3_vk_present **out,struct ssx3_vk_context *shared,SDL_Window *window,uint32_t w,uint32_t h)
{return ssx3_vk_present_open_mode(out,shared,window,w,h,SSX3_HOST_VIDEO_PRESENT_FIFO);}
static enum ssx3_vk_status cpu_transport_open(ssx3_vk_present *p){
 if(p->cpu_ready)return SSX3_VK_OK;if(p->cpu_error)return p->cpu_error;
 if(!p->supports_readback)return policy(p,SSX3_VK_PROFILE,SSX3_VK_PRESENT_OPEN,"present readback","surface lacks transfer source support");
 enum ssx3_vk_status s=lower(p,ssx3_vk_buffer_open(p->core,&p->upload,p->bytes,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT),SSX3_VK_PRESENT_OPEN,"ssx3_vk_buffer_open upload");
 if(!s)s=lower(p,ssx3_vk_buffer_open(p->core,&p->readback,p->bytes,VK_BUFFER_USAGE_TRANSFER_DST_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT),SSX3_VK_PRESENT_OPEN,"ssx3_vk_buffer_open readback");
 if(!s){p->conversion=malloc(p->bytes);if(!p->conversion)s=policy(p,SSX3_VK_NOMEM,SSX3_VK_PRESENT_OPEN,"channel conversion","native transfer allocation");}
 if(s){p->cpu_error=s;return s;}p->cpu_ready=1;return SSX3_VK_OK;
}
static void swizzle(unsigned char *out,const unsigned char *in,size_t n){for(size_t i=0;i<n;i+=4){unsigned char r=in[i],g=in[i+1],b=in[i+2],a=in[i+3];out[i]=b;out[i+1]=g;out[i+2]=r;out[i+3]=a;}}
static void image_barrier(ssx3_vk_present *p,VkImageLayout old,VkImageLayout next,VkAccessFlags src,VkAccessFlags dst,VkPipelineStageFlags a,VkPipelineStageFlags b){
 VkImageMemoryBarrier barrier={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.srcAccessMask=src,.dstAccessMask=dst,.oldLayout=old,.newLayout=next,
 .srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.image=p->images[p->index],.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
 vkCmdPipelineBarrier(p->command,a,b,0,0,NULL,0,NULL,1,&barrier);
}
static void record(ssx3_vk_present *p){
 VkBufferMemoryBarrier b={.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_HOST_WRITE_BIT,.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT,
 .srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.buffer=p->upload.buffer,.offset=0,.size=p->bytes};
 VkBufferMemoryBarrier host[2]={b,b};host[1].srcAccessMask=VK_ACCESS_HOST_READ_BIT;host[1].dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;host[1].buffer=p->readback.buffer;
 vkCmdPipelineBarrier(p->command,VK_PIPELINE_STAGE_HOST_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,p->attempt_policy==2?1:2,host,0,NULL);
 image_barrier(p,p->layouts[p->index]?VK_IMAGE_LAYOUT_PRESENT_SRC_KHR:VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,0,VK_ACCESS_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
 VkBufferImageCopy c={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={p->width,p->height,1}};
 vkCmdCopyBufferToImage(p->command,p->upload.buffer,p->images[p->index],VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&c);
 if(p->attempt_policy==2){
  image_barrier(p,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,VK_ACCESS_TRANSFER_WRITE_BIT,0,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT);
  return;
 }
 image_barrier(p,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
 vkCmdCopyImageToBuffer(p->command,p->images[p->index],VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,p->readback.buffer,1,&c);
 b.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;b.dstAccessMask=VK_ACCESS_HOST_READ_BIT;b.buffer=p->readback.buffer;
 vkCmdPipelineBarrier(p->command,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,0,NULL,1,&b,0,NULL);
 image_barrier(p,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,VK_ACCESS_TRANSFER_READ_BIT,0,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT);
}
static enum ssx3_vk_status acquire_complete(ssx3_vk_present *p){
 if(!p->acquiring)return SSX3_VK_OK;
 enum ssx3_vk_status s=fence_wait(p,p->acquire,SSX3_VK_PRESENT_ACQUIRE,"vkWaitForFences acquire");if(s)return s;
 p->acquiring=0;p->acquired=1;p->effect.acquired=1;return SSX3_VK_OK;
}
static enum ssx3_vk_status transfer_complete(ssx3_vk_present *p){
 if(!p->submitted||p->effect.transfer_completed)return SSX3_VK_OK;
 enum ssx3_vk_status s=command_retire(p,0);if(s)return s;
 if(p->image_source&&p->image_source->layout==VK_IMAGE_LAYOUT_UNDEFINED)p->image_source->layout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
 if(p->image_source&&p->draw)ssx3_vk_present_draw_commit(p->draw);
 p->effect.transfer_completed=1;p->layouts[p->index]=1;return SSX3_VK_OK;
}
static enum ssx3_vk_status retire(ssx3_vk_present *p){
 if(!p->queued||p->effect.present_retired)return SSX3_VK_OK;
 enum ssx3_vk_status s=fence_wait(p,p->retired[p->index],SSX3_VK_PRESENT_RETIRE,"vkWaitForFences present");if(s)return s;
 p->present_pending[p->index]=0;p->effect.present_retired=1;p->finished=1;return SSX3_VK_OK;
}
static void reset_attempt(ssx3_vk_present *p){
 p->acquiring=p->acquired=p->submitted=p->read=p->queued=p->finished=0;
 p->queue_before_wait=0;p->attempt_policy=0;p->image_loan=NULL;p->image_source=NULL;
 p->acquire_in_use=p->present_in_use=0;p->has_acquire_retirement_result=p->has_present_retirement_result=0;
 memset(&p->effect,0,sizeof p->effect);p->effect.diagnostic_epoch=p->diagnostic_epoch;
}
static enum ssx3_vk_status execute(ssx3_vk_present *p,const unsigned char *data,size_t n,unsigned char *out,struct ssx3_vk_present_effect *effect,unsigned undefined,struct ssx3_gpu_present_loan *loan,struct ssx3_vk_image *repaint,const uint32_t *viewport,unsigned opaque,const unsigned char *gamma,unsigned scale,unsigned submit_only){
 enum ssx3_vk_status s=check(p);if(s)return s;
 if(loan&&!loan->ready)return policy(p,SSX3_VK_NOT_READY,SSX3_VK_PRESENT_NONE,"present execute","image loan preparation has not completed");
 struct ssx3_vk_image *image=loan?loan->image:repaint;unsigned gpu=image!=NULL;
 if((!gpu&&(!data||(!undefined&&!out)||n!=p->bytes||n>UINTPTR_MAX-(uintptr_t)data||(!undefined&&(n>UINTPTR_MAX-(uintptr_t)out||((uintptr_t)data<(uintptr_t)out+n&&(uintptr_t)out<(uintptr_t)data+n)))))||(gpu&&(!viewport||(loan&&loan->device!=p->core)||image->owner!=p->core||(scale!=1&&scale!=2)||(scale==2&&((image->width&1u)||(image->height&1u)))))||!effect)return policy(p,SSX3_VK_ARGUMENT,SSX3_VK_PRESENT_NONE,"present execute","required packed valid transport/effect, defined readback and exact byte count");
 p->has_cleanup_error=0;memset(&p->cleanup_error,0,sizeof p->cleanup_error);
 p->effect.diagnostic_epoch=p->diagnostic_epoch;
 if(p->terminal.kind!=SSX3_VK_PRESENT_TERMINAL_NONE){s=terminal_refusal(p);goto done;}
 if(p->closing||p->quarantined||p->core->device_lost){s=policy(p,p->core->device_lost?SSX3_VK_DEVICE_LOST:SSX3_VK_BUSY,SSX3_VK_PRESENT_NONE,"present execute","owner closing, quarantined or device lost");goto done;}
 /* A timed-out capture still reads the current snapshot. Retire its actual
  * fence before recording or publishing work that can replace that image. */
 if(p->capture_pending){s=command_retire(p,0);if(s)goto done;p->capture_pending=0;}
 if(!p->swapchain){s=policy(p,SSX3_VK_NOT_READY,SSX3_VK_PRESENT_OPEN,"present execute","partial create owner");goto done;}
 if(!gpu){s=cpu_transport_open(p);if(s)goto done;}
 if(p->finished){reset_attempt(p);p->effect.diagnostic_epoch=p->diagnostic_epoch;}
 if(p->attempt_policy&&p->attempt_policy!=(gpu?(loan?3u:4u):(undefined?2u:1u))){s=policy(p,SSX3_VK_ARGUMENT,SSX3_VK_PRESENT_NONE,"pending content policy","retry policy differs from frozen attempt");goto done;}
 if(gpu&&p->attempt_policy&&(p->image_loan!=loan||p->image_source!=image||memcmp(p->image_viewport,viewport,sizeof p->image_viewport)||p->image_opaque!=opaque||p->image_scale!=scale||p->image_gamma!=(gamma!=NULL)||(gamma&&memcmp(p->image_gamma_bytes,gamma,768)))){s=policy(p,SSX3_VK_ARGUMENT,SSX3_VK_PRESENT_TRANSFER,"pending image","retry input changed");goto done;}
 if(undefined&&p->attempt_policy&&!gpu){
  unsigned same=1;
  for(size_t i=0;i<n;i+=4){const unsigned char *stored=p->conversion;
   if(p->format==VK_FORMAT_B8G8R8A8_UNORM)same&=stored[i]==data[i+2]&&stored[i+1]==data[i+1]&&stored[i+2]==data[i]&&stored[i+3]==data[i+3];
   else same&=!memcmp(stored+i,data+i,4);
  }
  if(!same){s=policy(p,SSX3_VK_ARGUMENT,SSX3_VK_PRESENT_UPLOAD,"pending transport input","retry bytes differ from immutable transport, not a pixel oracle");goto done;}
 }
 if(!p->acquiring&&!p->acquired&&!p->submitted&&!p->queued){
  s=dimensions(p);if(s)goto done;
  if(p->diagnostic_epoch==UINT64_MAX){s=policy(p,SSX3_VK_LIMIT,SSX3_VK_PRESENT_ACQUIRE,"diagnostic epoch","actual=UINT64_MAX required<UINT64_MAX before new native attempt");goto done;}
  /* Freeze policy/input before the fresh native diagnostic boundary. A
   * preflight refusal never erases the previous attempt's first cause. */
  p->attempt_policy=gpu?(loan?3u:4u):(undefined?2u:1u);p->effect.content_defined=loan?loan->defined:(repaint?1:!undefined);
  if(gpu){p->image_loan=loan;p->image_source=image;memcpy(p->image_viewport,viewport,sizeof p->image_viewport);p->image_opaque=opaque;p->image_scale=scale;p->image_gamma=gamma!=NULL;if(gamma)memcpy(p->image_gamma_bytes,gamma,768);}
  if(undefined&&!gpu){if(p->format==VK_FORMAT_B8G8R8A8_UNORM)swizzle(p->conversion,data,n);else memcpy(p->conversion,data,n);}
  p->effect.diagnostic_epoch=++p->diagnostic_epoch;
  memset(&p->error,0,sizeof p->error);memset(&p->core->error,0,sizeof p->core->error);
  s=native(p,vkResetFences(p->core->device,1,&p->acquire),SSX3_VK_PRESENT_ACQUIRE,"vkResetFences acquire");if(s)goto done;
  p->acquire_in_use=1;p->has_acquire_retirement_result=0;
  uint64_t acquire_start=p->core->profiling_enabled?ssx3_frame_profile_clock(CLOCK_MONOTONIC):0;
  uint32_t index=0;VkResult r=vkAcquireNextImageKHR(p->core->device,p->swapchain,SSX3_VK_WAIT_NS,VK_NULL_HANDLE,p->acquire,&index);
  if(acquire_start){
   uint64_t end=ssx3_frame_profile_clock(CLOCK_MONOTONIC);
   if(end>acquire_start+250000)ssx3_frame_profile_log("NATIVE_ACQUIRE_WAIT start_ns=%llu monotonic_ns=%llu result=%d\n",
    (unsigned long long)acquire_start,(unsigned long long)end,(int)r);
  }
  p->effect.acquire_result=r;
  if(r!=VK_SUCCESS&&r!=VK_SUBOPTIMAL_KHR){
   if(r==VK_TIMEOUT||r==VK_NOT_READY||r==VK_ERROR_OUT_OF_HOST_MEMORY||r==VK_ERROR_OUT_OF_DEVICE_MEMORY||r==VK_ERROR_OUT_OF_DATE_KHR||r==VK_ERROR_SURFACE_LOST_KHR||r==VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT)p->acquire_in_use=0;
   else if(r!=VK_ERROR_DEVICE_LOST)p->quarantined=1;
   s=native(p,r,SSX3_VK_PRESENT_ACQUIRE,"vkAcquireNextImageKHR");goto done;}
  p->index=index;p->effect.suboptimal=r==VK_SUBOPTIMAL_KHR;p->acquiring=1;
 }
 s=acquire_complete(p);if(s)goto done;
 if(p->index>=p->image_count){p->quarantined=1;s=policy(p,SSX3_VK_NATIVE,SSX3_VK_PRESENT_ACQUIRE,"acquired index","native index outside enumerated swapchain");goto done;}
 if(!p->submitted){
  if(gpu&&(p->core->submission_in_use||p->core->command_state!=SSX3_VK_IDLE)){s=policy(p,SSX3_VK_BUSY,SSX3_VK_PRESENT_TRANSFER,"renderer command","source renderer command remains owned");goto done;}
  if(p->command_state!=SSX3_VK_IDLE){char detail[160];snprintf(detail,sizeof detail,"actual command_state=%u required=%u; discard unsubmitted failed command before fresh attempt",(unsigned)p->command_state,(unsigned)SSX3_VK_IDLE);
   s=policy(p,SSX3_VK_BUSY,SSX3_VK_PRESENT_TRANSFER,"present command",detail);goto done;}
  if(!gpu){
   if(!undefined){if(p->format==VK_FORMAT_B8G8R8A8_UNORM)swizzle(p->conversion,data,n);else memcpy(p->conversion,data,n);}
   s=lower(p,ssx3_vk_buffer_write(p->core,&p->upload,0,p->conversion,n),SSX3_VK_PRESENT_UPLOAD,"ssx3_vk_buffer_write");if(s)goto done;
  }else {if(p->draw_error){s=p->draw_error;goto done;}if(!p->draw){s=lower(p,ssx3_vk_present_draw_open(&p->draw,p->core,p->width,p->height),SSX3_VK_PRESENT_OPEN,"present draw open");if(s){p->draw_error=s;goto done;}}}
  if(!p->ready[p->index]){s=semaphore_open(p,p->index);if(s)goto done;}
  s=command_begin(p);if(s)goto done;
  if(gpu){s=lower(p,ssx3_vk_present_draw_record(p->draw,p->command,image,p->images[p->index],p->layouts[p->index]?VK_IMAGE_LAYOUT_PRESENT_SRC_KHR:VK_IMAGE_LAYOUT_UNDEFINED,viewport,opaque,gamma!=NULL,gamma,scale),SSX3_VK_PRESENT_TRANSFER,"present draw record");if(s)goto done;}else record(p);
  s=command_submit(p,p->ready[p->index]);if(s)goto done;
  p->submitted=1;p->effect.submitted=1;p->effect.submission=p->command_submitted;
  p->queue_before_wait=submit_only&&loan&&p->mode==SSX3_HOST_VIDEO_PRESENT_IMMEDIATE;
 }else if(!gpu){
  unsigned same=1;const unsigned char *stored=p->upload.mapped;
  for(size_t i=0;i<n;i+=4){if(p->format==VK_FORMAT_B8G8R8A8_UNORM){same&=stored[i]==data[i+2]&&stored[i+1]==data[i+1]&&stored[i+2]==data[i]&&stored[i+3]==data[i+3];}else same&=!memcmp(stored+i,data+i,4);}
  if(!same){s=policy(p,SSX3_VK_ARGUMENT,SSX3_VK_PRESENT_UPLOAD,"pending input","retry bytes differ from frozen upload");goto done;}
 }
 if(submit_only)goto done;
 unsigned profiling=ssx3_frame_profile_enabled();
 uint64_t started=profiling?ssx3_frame_profile_clock(CLOCK_MONOTONIC):0;
 if(!p->queue_before_wait){s=transfer_complete(p);if(s)goto done;}
 if(!undefined&&!gpu){
  /* External core function gives fixtures the precise WSI-only readback seam. */
  s=lower(p,ssx3_vk_buffer_read(p->core,&p->readback,0,out,n),SSX3_VK_PRESENT_READBACK,"ssx3_vk_buffer_read");if(s)goto done;
  p->effect.readback_performed=1;
  if(p->format==VK_FORMAT_B8G8R8A8_UNORM)swizzle(out,out,n);
  p->effect.pixel_oracle_checked=1;
  if(memcmp(data,out,n)){s=policy(p,SSX3_VK_PIXELS,SSX3_VK_PRESENT_READBACK,"present readback equality","actual native transfer bytes differ from frozen input");goto done;}
  p->read=1;
 }
 uint64_t before_queue=profiling?ssx3_frame_profile_clock(CLOCK_MONOTONIC):0;
 uint64_t after_queue=before_queue,logged=before_queue;
 if(!p->queued){
  s=native(p,vkResetFences(p->core->device,1,&p->retired[p->index]),SSX3_VK_PRESENT_QUEUE,"vkResetFences present");if(s)goto done;
  VkSwapchainPresentFenceInfoEXT f={.sType=VK_STRUCTURE_TYPE_SWAPCHAIN_PRESENT_FENCE_INFO_EXT,.swapchainCount=1,.pFences=&p->retired[p->index]};
  VkPresentInfoKHR info={.sType=VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,.pNext=&f,.waitSemaphoreCount=1,.pWaitSemaphores=&p->ready[p->index],.swapchainCount=1,.pSwapchains=&p->swapchain,.pImageIndices=&p->index};
  p->present_in_use=1;p->has_present_retirement_result=0;
  struct ssx3_frame_profile_stamp start={0},end={0};if(profiling)start=ssx3_frame_profile_now();
  VkResult r=vkQueuePresentKHR(p->core->queue,&info);
  if(profiling){end=ssx3_frame_profile_now();ssx3_frame_profile_log("NATIVE_PRESENT_TIMING context=%llu presenter=%p submission=%llu start_ns=%llu monotonic_ns=%llu wall_ns=%llu cpu_ns=%llu clock_valid=%u result=%d accepted=%u image_index=%u acquire_suboptimal=%u\n",
   (unsigned long long)p->core->owner_cookie,(void *)p,(unsigned long long)p->effect.submission,(unsigned long long)start.wall_ns,(unsigned long long)end.wall_ns,
   (unsigned long long)ssx3_frame_profile_delta(start.wall_ns,end.wall_ns),(unsigned long long)ssx3_frame_profile_delta(start.cpu_ns,end.cpu_ns),ssx3_frame_profile_valid(start,end),(int)r,(unsigned)(r==VK_SUCCESS||r==VK_SUBOPTIMAL_KHR),(unsigned)p->index,(unsigned)p->effect.suboptimal);}
  if(profiling){after_queue=end.wall_ns;logged=ssx3_frame_profile_clock(CLOCK_MONOTONIC);}
  p->effect.present_invoked=1;p->effect.present_result=r;
  if(r==VK_SUCCESS||r==VK_SUBOPTIMAL_KHR||r==VK_ERROR_OUT_OF_DATE_KHR||r==VK_ERROR_SURFACE_LOST_KHR||r==VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT||r==VK_ERROR_PRESENT_TIMING_QUEUE_FULL_EXT){
   p->queued=1;p->acquired=0;p->present_pending[p->index]=1;
   p->effect.present_accepted=r==VK_SUCCESS||r==VK_SUBOPTIMAL_KHR;p->effect.suboptimal|=r==VK_SUBOPTIMAL_KHR;
   if(r==VK_ERROR_SURFACE_LOST_KHR){s=native(p,r,SSX3_VK_PRESENT_QUEUE,"vkQueuePresentKHR");goto done;}
  }else{
   if(r==VK_ERROR_OUT_OF_HOST_MEMORY||r==VK_ERROR_OUT_OF_DEVICE_MEMORY)p->present_in_use=0;
   else if(r!=VK_ERROR_DEVICE_LOST)p->quarantined=1;
   s=native(p,r,SSX3_VK_PRESENT_QUEUE,"vkQueuePresentKHR");goto done;}
 }
 if(p->queue_before_wait){s=transfer_complete(p);if(s)goto done;}
 uint64_t before_retire=profiling?ssx3_frame_profile_clock(CLOCK_MONOTONIC):0;
 s=retire(p);if(s)goto done;
 if(profiling){
  uint64_t finished=ssx3_frame_profile_clock(CLOCK_MONOTONIC);
  if(ssx3_frame_profile_delta(started,finished)>=1000000||!(p->effect.submission%240u))
   ssx3_frame_profile_log("NATIVE_PRESENT_PHASES submission=%llu monotonic_ns=%llu overlap=%u before_queue_ns=%llu queue_ns=%llu log_ns=%llu after_queue_ns=%llu retire_ns=%llu\n",
    (unsigned long long)p->effect.submission,(unsigned long long)finished,p->queue_before_wait,
    (unsigned long long)ssx3_frame_profile_delta(started,before_queue),
    (unsigned long long)ssx3_frame_profile_delta(before_queue,after_queue),
    (unsigned long long)ssx3_frame_profile_delta(after_queue,logged),
    (unsigned long long)ssx3_frame_profile_delta(logged,before_retire),
    (unsigned long long)ssx3_frame_profile_delta(before_retire,finished));
 }
 if(!p->effect.present_accepted){s=native(p,p->effect.present_result,SSX3_VK_PRESENT_QUEUE,"vkQueuePresentKHR rejected");goto done;}
 if(gpu){struct ssx3_vk_present_draw *old=p->current_draw;p->current_draw=p->draw;p->draw=old;}
 p->effect.stage=SSX3_VK_PRESENT_NONE;s=SSX3_VK_OK;
done:
 *effect=p->effect;return s;
}
enum ssx3_vk_status ssx3_vk_present_execute(ssx3_vk_present *p,const unsigned char *data,size_t n,unsigned char *out,struct ssx3_vk_present_effect *effect){
 return execute(p,data,n,out,effect,0,NULL,NULL,NULL,0,NULL,1,0);
}
enum ssx3_vk_status ssx3_vk_present_execute_undefined(ssx3_vk_present *p,const unsigned char *data,size_t n,struct ssx3_vk_present_effect *effect){
 return execute(p,data,n,NULL,effect,1,NULL,NULL,NULL,0,NULL,1,0);
}
enum ssx3_vk_status ssx3_vk_present_submit_image_scaled(ssx3_vk_present *p,struct ssx3_gpu_present_loan *loan,const uint32_t viewport[4],unsigned opaque,const unsigned char *gamma,unsigned scale,struct ssx3_vk_present_effect *effect){
 return execute(p,NULL,0,NULL,effect,0,loan,NULL,viewport,opaque,gamma,scale,1);
}
enum ssx3_vk_status ssx3_vk_present_execute_image_scaled(ssx3_vk_present *p,struct ssx3_gpu_present_loan *loan,const uint32_t viewport[4],unsigned opaque,const unsigned char *gamma,unsigned scale,struct ssx3_vk_present_effect *effect){
 return execute(p,NULL,0,NULL,effect,0,loan,NULL,viewport,opaque,gamma,scale,0);
}
enum ssx3_vk_status ssx3_vk_present_execute_image(ssx3_vk_present *p,struct ssx3_gpu_present_loan *loan,const uint32_t viewport[4],unsigned opaque,const unsigned char *gamma,struct ssx3_vk_present_effect *effect){
 return ssx3_vk_present_execute_image_scaled(p,loan,viewport,opaque,gamma,1,effect);
}
enum ssx3_vk_status ssx3_vk_present_execute_native_image_scaled(ssx3_vk_present *p,struct ssx3_vk_image *image,const uint32_t viewport[4],unsigned opaque,const unsigned char *gamma,unsigned scale,struct ssx3_vk_present_effect *effect){
 if(!image)return SSX3_VK_ARGUMENT;
 return execute(p,NULL,0,NULL,effect,0,NULL,image,viewport,opaque,gamma,scale,0);
}
enum ssx3_vk_status ssx3_vk_present_execute_native_image(ssx3_vk_present *p,struct ssx3_vk_image *image,const uint32_t viewport[4],unsigned opaque,const unsigned char *gamma,struct ssx3_vk_present_effect *effect){
 return ssx3_vk_present_execute_native_image_scaled(p,image,viewport,opaque,gamma,1,effect);
}
enum ssx3_vk_status ssx3_vk_present_repaint_gamma_scaled(ssx3_vk_present *p,const uint32_t viewport[4],unsigned opaque,const unsigned char gamma[768],unsigned scale,struct ssx3_vk_present_effect *effect){
 if(!p||!p->current_draw||!gamma)return SSX3_VK_ARGUMENT;
 return execute(p,NULL,0,NULL,effect,0,NULL,ssx3_vk_present_draw_source(p->current_draw),viewport,opaque,gamma,scale,0);
}
enum ssx3_vk_status ssx3_vk_present_repaint_gamma(ssx3_vk_present *p,const uint32_t viewport[4],unsigned opaque,const unsigned char gamma[768],struct ssx3_vk_present_effect *effect){
 return ssx3_vk_present_repaint_gamma_scaled(p,viewport,opaque,gamma,1,effect);
}
enum ssx3_vk_status ssx3_vk_present_capture_image(ssx3_vk_present *p,void *out,size_t bytes){
 enum ssx3_vk_status s=check(p);if(s)return s;
 if(p->core->device_lost)return SSX3_VK_DEVICE_LOST;
 if(!p->current_draw||!out||bytes!=p->bytes||p->closing||p->terminal.kind!=SSX3_VK_PRESENT_TERMINAL_NONE)return SSX3_VK_NOT_READY;
 if(!p->capture_pending){
  if(p->core->submission_in_use||p->core->command_state!=SSX3_VK_IDLE)return SSX3_VK_BUSY;
  s=command_begin(p);if(s)return s;
  s=lower(p,ssx3_vk_present_draw_capture_record(p->current_draw,p->command),SSX3_VK_PRESENT_READBACK,"present capture record");if(s){enum ssx3_vk_status cleanup=command_retire(p,1);return cleanup?cleanup:s;}
  s=command_submit(p,VK_NULL_HANDLE);if(s)return s;p->capture_pending=1;
 }
 s=command_retire(p,0);if(s)return s;p->capture_pending=0;
 return lower(p,ssx3_vk_present_draw_capture_read(p->current_draw,out,bytes),SSX3_VK_PRESENT_READBACK,"present capture read");
}
static enum ssx3_vk_status cleanup_blocked(ssx3_vk_present *p,enum ssx3_vk_status status,VkResult result,unsigned valid,enum ssx3_vk_present_stage stage,const char *operation){
 memset(&p->cleanup_error,0,sizeof p->cleanup_error);p->cleanup_error.status=status;
 p->cleanup_error.result=valid?result:VK_SUCCESS;p->cleanup_error.has_result=valid;
 snprintf(p->cleanup_error.operation,sizeof p->cleanup_error.operation,"%s",operation);
 snprintf(p->cleanup_error.detail,sizeof p->cleanup_error.detail,"%s; original native cause remains separate; all applicable use proofs required before disposal",
  valid?"Actual current disposal wait refused":"Current cleanup preflight refused without a native wait/result");
 p->has_cleanup_error=1;p->effect.stage=stage;return status;
}
static enum ssx3_vk_status cleanup_wait(ssx3_vk_present *p,VkFence fence,enum ssx3_vk_present_stage stage,const char *operation){
 /* Raw actual call even when device_lost is cached. This is disposal only. */
 VkResult r=vkWaitForFences(p->core->device,1,&fence,VK_TRUE,SSX3_VK_WAIT_NS);
 if(stage==SSX3_VK_PRESENT_ACQUIRE){p->acquire_retirement_result=r;p->has_acquire_retirement_result=1;}
 else {p->present_retirement_result=r;p->has_present_retirement_result=1;}
 if(r==VK_SUCCESS||r==VK_ERROR_DEVICE_LOST){
  if(r==VK_ERROR_DEVICE_LOST)(void)native(p,r,stage,operation);
  p->has_cleanup_error=0;memset(&p->cleanup_error,0,sizeof p->cleanup_error);
  return SSX3_VK_OK;
 }
 enum ssx3_vk_status s=native(p,r,stage,operation);
 return cleanup_blocked(p,s,r,1,stage,operation);
}
static enum ssx3_vk_status cleanup_command(ssx3_vk_present *p){
 if(!p->command_pool)return SSX3_VK_OK;
 enum ssx3_vk_status s=command_retire(p,1);
 if(!s&&!p->core->device_lost&&p->submitted&&p->image_source){
  if(p->image_source->layout==VK_IMAGE_LAYOUT_UNDEFINED)p->image_source->layout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
  if(p->draw)ssx3_vk_present_draw_commit(p->draw);
 }
 return s;
}
static enum ssx3_vk_status dispose_terminal(ssx3_vk_present *p,enum ssx3_vk_present_disposal_kind *kind){
 enum ssx3_vk_status s;
 if(p->quarantined&&!p->core->device_lost)return cleanup_blocked(p,SSX3_VK_BUSY,VK_SUCCESS,0,SSX3_VK_PRESENT_RELEASE,"quarantined native state");
 if(p->acquire_in_use){s=cleanup_wait(p,p->acquire,SSX3_VK_PRESENT_ACQUIRE,"vkWaitForFences acquire cleanup");if(s)return s;p->acquire_in_use=0;}
 s=cleanup_command(p);if(s)return s;
 if(p->present_in_use){s=cleanup_wait(p,p->retired[p->index],SSX3_VK_PRESENT_RETIRE,"vkWaitForFences present cleanup");if(s)return s;p->present_in_use=0;}
 if(p->core->device_lost&&p->terminal.kind!=SSX3_VK_PRESENT_TERMINAL_DEVICE_LOST)
  return policy(p,SSX3_VK_BUSY,SSX3_VK_PRESENT_RELEASE,"terminal provenance","Cached loss without an actual establishing cause cannot authorize disposal");
 *kind=p->terminal.kind==SSX3_VK_PRESENT_TERMINAL_DEVICE_LOST?
  SSX3_VK_PRESENT_DISPOSAL_DEVICE_LOST:SSX3_VK_PRESENT_DISPOSAL_SURFACE_LOST;
 /* All uses retired. No successful release, normal effect, attempt reset,
  * image-index guess, semaphore recycle or later normal operation is implied. */
 return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_present_settle(ssx3_vk_present *p){
 enum ssx3_vk_status s=check(p);if(s)return s;
 p->has_cleanup_error=0;memset(&p->cleanup_error,0,sizeof p->cleanup_error);
 if(p->terminal.kind!=SSX3_VK_PRESENT_TERMINAL_NONE)return terminal_refusal(p);
 if(p->core->device_lost)return policy(p,SSX3_VK_DEVICE_LOST,SSX3_VK_PRESENT_RELEASE,"present settle","Lost context is not normal readiness");
 if(p->quarantined)return cleanup_blocked(p,SSX3_VK_BUSY,VK_SUCCESS,0,SSX3_VK_PRESENT_RELEASE,"quarantined native state");
 s=acquire_complete(p);if(s)return s;
 s=transfer_complete(p);if(s)return s;
 s=retire(p);if(s)return s;
 s=cleanup_command(p);if(s)return s;
 p->capture_pending=0;
 if(p->terminal.kind!=SSX3_VK_PRESENT_TERMINAL_NONE)return terminal_refusal(p);
 if(p->acquired){
  VkReleaseSwapchainImagesInfoEXT info={.sType=VK_STRUCTURE_TYPE_RELEASE_SWAPCHAIN_IMAGES_INFO_EXT,.swapchain=p->swapchain,.imageIndexCount=1,.pImageIndices=&p->index};
  VkResult result=p->release_images(p->core->device,&info);
  s=native(p,result,SSX3_VK_PRESENT_RELEASE,"vkReleaseSwapchainImagesEXT");
  if(s){
   /* No failure here guarantees unchanged acquisition. Surface loss is a
    * typed terminal-disposal case; other nonloss uncertainty quarantines. */
   if(result!=VK_ERROR_DEVICE_LOST&&result!=VK_ERROR_SURFACE_LOST_KHR)p->quarantined=1;
   return s;
  }
  p->acquired=0;
  if(p->submitted){vkDestroySemaphore(p->core->device,p->ready[p->index],NULL);p->ready[p->index]=VK_NULL_HANDLE;}
 }
 reset_attempt(p);return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_present_dispose(ssx3_vk_present *p,enum ssx3_vk_present_disposal_kind *kind){
 enum ssx3_vk_status s=check(p);if(s)return s;
 if(!kind||(uintptr_t)kind>UINTPTR_MAX-sizeof *kind||
  ((uintptr_t)kind<(uintptr_t)p+sizeof *p&&(uintptr_t)p<(uintptr_t)kind+sizeof *kind))return SSX3_VK_ARGUMENT;
 *kind=SSX3_VK_PRESENT_DISPOSAL_NONE;
 p->has_cleanup_error=0;memset(&p->cleanup_error,0,sizeof p->cleanup_error);
 if(p->terminal.kind!=SSX3_VK_PRESENT_TERMINAL_NONE)return dispose_terminal(p,kind);
 s=ssx3_vk_present_settle(p);
 if(s){
  if(p->terminal.kind==SSX3_VK_PRESENT_TERMINAL_DEVICE_LOST)return dispose_terminal(p,kind);
  /* Initial Release SURFACE_LOST remains the genuine refusal. A subsequent
   * explicit dispose can continue without retrying that uncertain release. */
  return s;
 }
 *kind=SSX3_VK_PRESENT_DISPOSAL_NORMAL;return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_present_close(ssx3_vk_present **out){
 if(!out||!*out||(*out)->owner!=out)return SSX3_VK_ARGUMENT;
 ssx3_vk_present *p=*out;enum ssx3_vk_status s=check(p);if(s)return s;p->closing=1;
 enum ssx3_vk_present_disposal_kind disposition=SSX3_VK_PRESENT_DISPOSAL_NONE;
 s=ssx3_vk_present_dispose(p,&disposition);if(s)return s;
 if(disposition==SSX3_VK_PRESENT_DISPOSAL_NONE)return SSX3_VK_BUSY;
 s=cleanup_command(p);if(s)return s;
 if(p->timing.pending)return SSX3_VK_BUSY;
 /* No raw child destruction before ALL acquire/core/present disposal proofs.
  * A terminal LOSS result grants disposal only, never native completion. */
 if(p->core->device){
  /* Shared helper teardown must never retire a renderer-owned command. */
  if(p->core->submission_in_use||(p->core->command_state!=SSX3_VK_IDLE&&!p->core->device_lost))
   return policy(p,SSX3_VK_BUSY,SSX3_VK_PRESENT_RELEASE,"present close","renderer command remains owned");
  if(p->draw){s=lower(p,ssx3_vk_present_draw_close(&p->draw),SSX3_VK_PRESENT_RELEASE,"present draw close");if(s)return s;}
  if(p->current_draw){s=lower(p,ssx3_vk_present_draw_close(&p->current_draw),SSX3_VK_PRESENT_RELEASE,"present current draw close");if(s)return s;}
  if(p->command_fence){vkDestroyFence(p->core->device,p->command_fence,NULL);p->command_fence=VK_NULL_HANDLE;}
  if(p->command_pool){vkDestroyCommandPool(p->core->device,p->command_pool,NULL);p->command_pool=VK_NULL_HANDLE;p->command=VK_NULL_HANDLE;}
  s=ssx3_vk_timing_close(p->core,&p->timing);if(s)return s;
  s=lower(p,ssx3_vk_buffer_close(p->core,&p->readback),SSX3_VK_PRESENT_RELEASE,"ssx3_vk_buffer_close");if(s)return s;
  s=lower(p,ssx3_vk_buffer_close(p->core,&p->upload),SSX3_VK_PRESENT_RELEASE,"ssx3_vk_buffer_close");if(s)return s;
  for(unsigned i=0;i<IMAGE_LIMIT;i++){
   if(p->ready[i])vkDestroySemaphore(p->core->device,p->ready[i],NULL);
   if(p->retired[i])vkDestroyFence(p->core->device,p->retired[i],NULL);
   p->ready[i]=VK_NULL_HANDLE;p->retired[i]=VK_NULL_HANDLE;}
  if(p->acquire)vkDestroyFence(p->core->device,p->acquire,NULL);
  p->acquire=VK_NULL_HANDLE;
  if(p->swapchain)vkDestroySwapchainKHR(p->core->device,p->swapchain,NULL);
  p->swapchain=VK_NULL_HANDLE;
  if(p->registered){s=lower(p,ssx3_vk_child_close(p->core),SSX3_VK_PRESENT_RELEASE,"ssx3_vk_child_close");if(s)return s;p->registered=0;}
 }
 if(p->surface){vkDestroySurfaceKHR(p->core->instance,p->surface,NULL);p->surface=VK_NULL_HANDLE;}
 free(p->conversion);free(p);*out=NULL;return SSX3_VK_OK;
}
const struct ssx3_vk_error *ssx3_vk_present_error(const ssx3_vk_present *p){return p?&p->error:NULL;}

const struct ssx3_vk_error *ssx3_vk_present_cleanup_error(const ssx3_vk_present *p){return p&&p->has_cleanup_error?&p->cleanup_error:NULL;}

const struct ssx3_vk_present_terminal *ssx3_vk_present_terminal(const ssx3_vk_present *p){return p?&p->terminal:NULL;}
