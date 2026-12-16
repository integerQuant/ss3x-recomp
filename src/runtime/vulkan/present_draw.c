#include "runtime/vulkan/present_draw.h"
#include "gpu_vulkan_shaders.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
struct ssx3_vk_present_draw {
 struct ssx3_vk_context *core;
 struct ssx3_vk_image snapshot,raw;
 struct ssx3_vk_buffer gamma,capture;
 unsigned char gamma_bytes[768];
 unsigned gamma_valid;
 VkRenderPass pass;VkFramebuffer framebuffer;
 VkDescriptorSetLayout descriptors;VkDescriptorPool pool;VkDescriptorSet set;
 VkPipelineLayout layout;VkPipeline pipeline;VkSampler sampler;
 VkShaderModule vertex,fragment;
 uint32_t width,height;unsigned capture_ready,raw_ready;enum ssx3_vk_status capture_error,raw_error;
};
static enum ssx3_vk_status failure(struct ssx3_vk_present_draw *p,VkResult r,const char *op){return ssx3_vk_native_error(p->core,r,op,NULL);}
#define CREATE(call,op) do { VkResult result=(call);if(result!=VK_SUCCESS)return failure(p,result,op); } while(0)
enum ssx3_vk_status ssx3_vk_present_draw_open(struct ssx3_vk_present_draw **out,struct ssx3_vk_context *c,uint32_t w,uint32_t h){
 if(!out||*out||!c||!c->device||!w||!h)return SSX3_VK_ARGUMENT;
 struct ssx3_vk_present_draw *p=calloc(1,sizeof *p);if(!p)return SSX3_VK_NOMEM;*out=p;p->core=c;p->width=w;p->height=h;
 VkFormatProperties properties;vkGetPhysicalDeviceFormatProperties(c->physical,VK_FORMAT_R8G8B8A8_UNORM,&properties);
 if((properties.optimalTilingFeatures&(VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT|VK_FORMAT_FEATURE_BLIT_SRC_BIT))!=(VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT|VK_FORMAT_FEATURE_BLIT_SRC_BIT)){c->error.status=SSX3_VK_PROFILE;snprintf(c->error.operation,sizeof c->error.operation,"present snapshot format");return SSX3_VK_PROFILE;}
 enum ssx3_vk_status s=ssx3_vk_image_open(c,&p->snapshot,w,h,1,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT,VK_IMAGE_ASPECT_COLOR_BIT,SSX3_VK_DEPTH_NONE);if(s)return s;
 s=ssx3_vk_buffer_open(c,&p->gamma,768u*sizeof(uint32_t),VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);if(s)return s;
 VkAttachmentDescription attachment={.format=VK_FORMAT_R8G8B8A8_UNORM,.samples=VK_SAMPLE_COUNT_1_BIT,.loadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.storeOp=VK_ATTACHMENT_STORE_OP_STORE,.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE,.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED,.finalLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL};
 VkAttachmentReference color={0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
 VkSubpassDescription sub={.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS,.colorAttachmentCount=1,.pColorAttachments=&color};
 VkSubpassDependency dep[2]={{.srcSubpass=VK_SUBPASS_EXTERNAL,.dstSubpass=0,.srcStageMask=VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,.dstStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,.dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT},{.srcSubpass=0,.dstSubpass=VK_SUBPASS_EXTERNAL,.srcStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,.dstStageMask=VK_PIPELINE_STAGE_TRANSFER_BIT,.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT}};
 VkRenderPassCreateInfo rp={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,.attachmentCount=1,.pAttachments=&attachment,.subpassCount=1,.pSubpasses=&sub,.dependencyCount=2,.pDependencies=dep};CREATE(vkCreateRenderPass(c->device,&rp,NULL,&p->pass),"vkCreateRenderPass present");
 VkFramebufferCreateInfo fb={.sType=VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,.renderPass=p->pass,.attachmentCount=1,.pAttachments=&p->snapshot.view,.width=w,.height=h,.layers=1};CREATE(vkCreateFramebuffer(c->device,&fb,NULL,&p->framebuffer),"vkCreateFramebuffer present");
 VkDescriptorSetLayoutBinding bindings[2]={{.binding=0,.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_FRAGMENT_BIT},{.binding=1,.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_FRAGMENT_BIT}};
 VkDescriptorSetLayoutCreateInfo dl={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=2,.pBindings=bindings};CREATE(vkCreateDescriptorSetLayout(c->device,&dl,NULL,&p->descriptors),"vkCreateDescriptorSetLayout present");
 VkDescriptorPoolSize sizes[2]={{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1},{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1}};
 VkDescriptorPoolCreateInfo pool={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=1,.poolSizeCount=2,.pPoolSizes=sizes};CREATE(vkCreateDescriptorPool(c->device,&pool,NULL,&p->pool),"vkCreateDescriptorPool present");
 VkDescriptorSetAllocateInfo alloc={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=p->pool,.descriptorSetCount=1,.pSetLayouts=&p->descriptors};CREATE(vkAllocateDescriptorSets(c->device,&alloc,&p->set),"vkAllocateDescriptorSets present");
 VkSamplerCreateInfo sampler={.sType=VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,.magFilter=VK_FILTER_NEAREST,.minFilter=VK_FILTER_NEAREST,.mipmapMode=VK_SAMPLER_MIPMAP_MODE_NEAREST,.addressModeU=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.addressModeV=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.maxLod=0};CREATE(vkCreateSampler(c->device,&sampler,NULL,&p->sampler),"vkCreateSampler present");
 VkPushConstantRange push={.stageFlags=VK_SHADER_STAGE_FRAGMENT_BIT,.size=32};VkPipelineLayoutCreateInfo pl={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&p->descriptors,.pushConstantRangeCount=1,.pPushConstantRanges=&push};CREATE(vkCreatePipelineLayout(c->device,&pl,NULL,&p->layout),"vkCreatePipelineLayout present");
 VkShaderModuleCreateInfo module={.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,.codeSize=sizeof ssx3_vk_native_present_vert_spv,.pCode=ssx3_vk_native_present_vert_spv};CREATE(vkCreateShaderModule(c->device,&module,NULL,&p->vertex),"vkCreateShaderModule present vertex");
 module.codeSize=sizeof ssx3_vk_native_present_frag_spv;module.pCode=ssx3_vk_native_present_frag_spv;CREATE(vkCreateShaderModule(c->device,&module,NULL,&p->fragment),"vkCreateShaderModule present fragment");
 VkPipelineShaderStageCreateInfo stages[2]={{.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_VERTEX_BIT,.module=p->vertex,.pName="main"},{.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_FRAGMENT_BIT,.module=p->fragment,.pName="main"}};
 VkPipelineVertexInputStateCreateInfo vertex={.sType=VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};VkPipelineInputAssemblyStateCreateInfo assembly={.sType=VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
 VkViewport viewport={0,0,(float)w,(float)h,0,1};VkRect2D rect={{0,0},{w,h}};VkPipelineViewportStateCreateInfo vp={.sType=VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,.viewportCount=1,.pViewports=&viewport,.scissorCount=1,.pScissors=&rect};
 VkPipelineRasterizationStateCreateInfo raster={.sType=VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,.polygonMode=VK_POLYGON_MODE_FILL,.cullMode=VK_CULL_MODE_NONE,.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE,.lineWidth=1};VkPipelineMultisampleStateCreateInfo ms={.sType=VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT};
 VkPipelineColorBlendAttachmentState ca={.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT|VK_COLOR_COMPONENT_A_BIT};VkPipelineColorBlendStateCreateInfo blend={.sType=VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,.attachmentCount=1,.pAttachments=&ca};
 VkGraphicsPipelineCreateInfo pi={.sType=VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,.stageCount=2,.pStages=stages,.pVertexInputState=&vertex,.pInputAssemblyState=&assembly,.pViewportState=&vp,.pRasterizationState=&raster,.pMultisampleState=&ms,.pColorBlendState=&blend,.layout=p->layout,.renderPass=p->pass};CREATE(vkCreateGraphicsPipelines(c->device,VK_NULL_HANDLE,1,&pi,NULL,&p->pipeline),"vkCreateGraphicsPipelines present");
 return SSX3_VK_OK;
}
static void barrier(VkCommandBuffer cmd,VkImage image,VkImageLayout old,VkImageLayout next,VkPipelineStageFlags src_stage,VkPipelineStageFlags dst_stage,VkAccessFlags src,VkAccessFlags dst){
 VkImageMemoryBarrier b={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.srcAccessMask=src,.dstAccessMask=dst,.oldLayout=old,.newLayout=next,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.image=image,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
 vkCmdPipelineBarrier(cmd,src_stage,dst_stage,0,0,NULL,0,NULL,1,&b);
}
enum ssx3_vk_status ssx3_vk_present_draw_record(struct ssx3_vk_present_draw *p,VkCommandBuffer cmd,struct ssx3_vk_image *source,VkImage target,VkImageLayout target_layout,const uint32_t viewport[4],unsigned opaque,unsigned gamma_enabled,const unsigned char *gamma,unsigned scale){
 if(!p||!cmd||!source||source->owner!=p->core||!source->image||!source->view||!(source->usage&VK_IMAGE_USAGE_SAMPLED_BIT)||!source->layout_known||!target||!viewport||!viewport[2]||!viewport[3]||viewport[0]>p->width||viewport[1]>p->height||viewport[2]>p->width-viewport[0]||viewport[3]>p->height-viewport[1]||opaque>2||gamma_enabled>1||(scale!=1&&scale!=2)||(scale==2&&((source->width&1u)||(source->height&1u)))||(gamma_enabled&&!gamma))return SSX3_VK_ARGUMENT;
 if(p->raw_error)return p->raw_error;
 if(p->raw_ready&&(p->raw.width!=source->width||p->raw.height!=source->height)){
  enum ssx3_vk_status close=ssx3_vk_image_close(p->core,&p->raw);if(close)return close;p->raw_ready=0;
 }
 if(!p->raw_ready){enum ssx3_vk_status open=ssx3_vk_image_open(p->core,&p->raw,source->width,source->height,1,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT,VK_IMAGE_ASPECT_COLOR_BIT,SSX3_VK_DEPTH_NONE);if(open){p->raw_error=open;return open;}p->raw_ready=1;}
 if(p->raw.width!=source->width||p->raw.height!=source->height||source==&p->raw||!(source->usage&VK_IMAGE_USAGE_TRANSFER_SRC_BIT))return SSX3_VK_ARGUMENT;
 if(gamma_enabled&&(!p->gamma_valid||memcmp(p->gamma_bytes,gamma,sizeof p->gamma_bytes))){
  uint32_t table[768];for(unsigned i=0;i<768;i++)table[i]=gamma[i];
  p->gamma_valid=0;
  enum ssx3_vk_status s=ssx3_vk_buffer_write(p->core,&p->gamma,0,table,sizeof table);if(s)return s;
  memcpy(p->gamma_bytes,gamma,sizeof p->gamma_bytes);p->gamma_valid=1;
 }
 VkDescriptorImageInfo image={.sampler=p->sampler,.imageView=p->raw.view,.imageLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};VkDescriptorBufferInfo buffer={.buffer=p->gamma.buffer,.offset=0,.range=sizeof p->gamma_bytes*sizeof(uint32_t)};
 VkWriteDescriptorSet writes[2]={{.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=p->set,.dstBinding=0,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.pImageInfo=&image},{.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=p->set,.dstBinding=1,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,.pBufferInfo=&buffer}};vkUpdateDescriptorSets(p->core->device,2,writes,0,NULL);
 barrier(cmd,source->image,source->layout,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,source->layout==VK_IMAGE_LAYOUT_UNDEFINED?VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT:VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,source->layout==VK_IMAGE_LAYOUT_UNDEFINED?0:VK_ACCESS_MEMORY_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT);
 barrier(cmd,p->raw.image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,VK_ACCESS_TRANSFER_WRITE_BIT);
 VkImageCopy raw_copy={.srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.extent={source->width,source->height,1}};
 vkCmdCopyImage(cmd,source->image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,p->raw.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&raw_copy);
 barrier(cmd,p->raw.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT);
 if(source->layout!=VK_IMAGE_LAYOUT_UNDEFINED)barrier(cmd,source->image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,source->layout,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_ACCESS_TRANSFER_READ_BIT,VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT);
 VkRenderPassBeginInfo begin={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,.renderPass=p->pass,.framebuffer=p->framebuffer,.renderArea={{0,0},{p->width,p->height}}};vkCmdBeginRenderPass(cmd,&begin,VK_SUBPASS_CONTENTS_INLINE);
 vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,p->pipeline);vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,p->layout,0,1,&p->set,0,NULL);
 struct {int32_t viewport[4],width,height,gamma,opaque;} push={{(int32_t)viewport[0],(int32_t)viewport[1],(int32_t)viewport[2],(int32_t)viewport[3]},(int32_t)source->width,(int32_t)source->height,(int32_t)gamma_enabled,(int32_t)((opaque==2?5u:opaque)|(scale==2?2u:0u))};
 vkCmdPushConstants(cmd,p->layout,VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof push,&push);vkCmdDraw(cmd,3,1,0,0);vkCmdEndRenderPass(cmd);
 barrier(cmd,target,target_layout,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,VK_ACCESS_TRANSFER_WRITE_BIT);
 VkImageBlit blit={.srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.srcOffsets={{0,0,0},{(int32_t)p->width,(int32_t)p->height,1}},.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.dstOffsets={{0,0,0},{(int32_t)p->width,(int32_t)p->height,1}}};
 vkCmdBlitImage(cmd,p->snapshot.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,target,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&blit,VK_FILTER_NEAREST);
 barrier(cmd,target,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,VK_ACCESS_TRANSFER_WRITE_BIT,0);
 return SSX3_VK_OK;
}
struct ssx3_vk_image *ssx3_vk_present_draw_source(struct ssx3_vk_present_draw *p){return p&&p->raw_ready?&p->raw:NULL;}
void ssx3_vk_present_draw_commit(struct ssx3_vk_present_draw *p){if(p&&p->raw_ready){p->raw.layout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;p->raw.layout_known=1;}}
enum ssx3_vk_status ssx3_vk_present_draw_capture_record(struct ssx3_vk_present_draw *p,VkCommandBuffer cmd){
 if(!p||!cmd)return SSX3_VK_ARGUMENT;
 size_t bytes=(size_t)p->width*p->height*4;
 if(p->capture_error)return p->capture_error;
 if(!p->capture_ready){enum ssx3_vk_status s=ssx3_vk_buffer_open(p->core,&p->capture,bytes,VK_BUFFER_USAGE_TRANSFER_DST_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);if(s){p->capture_error=s;return s;}p->capture_ready=1;}
 VkBufferMemoryBarrier before={.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_HOST_READ_BIT,.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.buffer=p->capture.buffer,.offset=0,.size=bytes};
 vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_HOST_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,1,&before,0,NULL);
 VkBufferImageCopy copy={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={p->width,p->height,1}};
 vkCmdCopyImageToBuffer(cmd,p->snapshot.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,p->capture.buffer,1,&copy);
 VkBufferMemoryBarrier b={.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.buffer=p->capture.buffer,.offset=0,.size=bytes};
 vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,0,NULL,1,&b,0,NULL);return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_present_draw_capture_read(struct ssx3_vk_present_draw *p,void *out,size_t bytes){
 if(!p||!out||bytes!=(size_t)p->width*p->height*4)return SSX3_VK_ARGUMENT;
 return ssx3_vk_buffer_read(p->core,&p->capture,0,out,bytes);
}
enum ssx3_vk_status ssx3_vk_present_draw_close(struct ssx3_vk_present_draw **slot){
 if(!slot||!*slot)return SSX3_VK_ARGUMENT;struct ssx3_vk_present_draw *p=*slot;struct ssx3_vk_context *c=p->core;
 if(c->submission_in_use||(c->command_state!=SSX3_VK_IDLE&&!c->device_lost))return SSX3_VK_BUSY;
 if(p->pipeline)vkDestroyPipeline(c->device,p->pipeline,NULL);if(p->vertex)vkDestroyShaderModule(c->device,p->vertex,NULL);if(p->fragment)vkDestroyShaderModule(c->device,p->fragment,NULL);
 if(p->layout)vkDestroyPipelineLayout(c->device,p->layout,NULL);if(p->sampler)vkDestroySampler(c->device,p->sampler,NULL);if(p->pool)vkDestroyDescriptorPool(c->device,p->pool,NULL);if(p->descriptors)vkDestroyDescriptorSetLayout(c->device,p->descriptors,NULL);
 if(p->framebuffer)vkDestroyFramebuffer(c->device,p->framebuffer,NULL);if(p->pass)vkDestroyRenderPass(c->device,p->pass,NULL);
 p->pipeline=VK_NULL_HANDLE;p->vertex=p->fragment=VK_NULL_HANDLE;p->layout=VK_NULL_HANDLE;p->sampler=VK_NULL_HANDLE;p->pool=VK_NULL_HANDLE;p->descriptors=VK_NULL_HANDLE;p->framebuffer=VK_NULL_HANDLE;p->pass=VK_NULL_HANDLE;
 enum ssx3_vk_status s=ssx3_vk_buffer_close(c,&p->capture);if(s)return s;s=ssx3_vk_buffer_close(c,&p->gamma);if(s)return s;s=ssx3_vk_image_close(c,&p->raw);if(s)return s;s=ssx3_vk_image_close(c,&p->snapshot);if(s)return s;
 free(p);*slot=NULL;return SSX3_VK_OK;
}
