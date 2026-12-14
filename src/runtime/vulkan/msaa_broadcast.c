#include "runtime/vulkan/msaa_broadcast.h"
#include "gpu_vulkan_shaders.h"
#include <stdlib.h>
struct ssx3_vk_msaa_broadcast {
 struct ssx3_vk_msaa_broadcast **slot;
 struct ssx3_vk_context *core;
 struct ssx3_vk_image *target;
 VkRenderPass pass;VkFramebuffer framebuffer;
 VkDescriptorSetLayout descriptors;VkDescriptorPool pool;VkDescriptorSet set;
 VkSampler sampler;VkPipelineLayout layout;VkShaderModule vertex,fragment;VkPipeline pipeline;
 unsigned child,recorded;
};
static int owner(struct ssx3_vk_msaa_broadcast *w)
{return w&&w->slot&&*w->slot==w&&w->core&&w->core->original_self==w->core&&pthread_equal(w->core->creator,pthread_self());}
#define MS_DO(call,label) do{VkResult r=(call);if(r!=VK_SUCCESS)return ssx3_vk_native_error(c,r,label,NULL);}while(0)
enum ssx3_vk_status ssx3_vk_msaa_broadcast_prepare(struct ssx3_vk_context *c,struct ssx3_vk_msaa_broadcast **slot,struct ssx3_vk_image *target)
{
 if(!c||c->original_self!=c||!slot||*slot||!target||target->owner!=c||!target->resolve||!target->resolve->view||!target->view||target->format!=VK_FORMAT_R8G8B8A8_UNORM||(target->samples!=VK_SAMPLE_COUNT_2_BIT&&target->samples!=VK_SAMPLE_COUNT_4_BIT))return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 if(c->command_state!=SSX3_VK_IDLE||c->submission_in_use||c->closing)return SSX3_VK_BUSY;
 const VkPhysicalDeviceLimits *limits=&c->properties.limits;
 if(!target->width||!target->height||target->width>limits->maxFramebufferWidth||target->height>limits->maxFramebufferHeight||target->width>limits->maxViewportDimensions[0]||target->height>limits->maxViewportDimensions[1]||limits->viewportBoundsRange[0]>0.0f||(double)target->width>limits->viewportBoundsRange[1]||(double)target->height>limits->viewportBoundsRange[1]||target->resolve->samples!=VK_SAMPLE_COUNT_1_BIT||target->resolve->width!=target->width||target->resolve->height!=target->height||!(target->resolve->usage&VK_IMAGE_USAGE_SAMPLED_BIT)||!(target->usage&VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT))return SSX3_VK_LIMIT;
 if(c->device_lost)return SSX3_VK_DEVICE_LOST;
 enum ssx3_vk_status s=ssx3_vk_child_open(c);if(s)return s;
 struct ssx3_vk_msaa_broadcast *w=calloc(1,sizeof *w);if(!w){ssx3_vk_child_close(c);return SSX3_VK_NOMEM;}
 w->slot=slot;w->core=c;w->target=target;w->child=1;*slot=w;
 VkAttachmentDescription attachment={.format=target->format,.samples=target->samples,.loadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.storeOp=VK_ATTACHMENT_STORE_OP_STORE,.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE,.initialLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,.finalLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
 VkAttachmentReference color={0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};VkSubpassDescription sub={.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS,.colorAttachmentCount=1,.pColorAttachments=&color};
 VkRenderPassCreateInfo rp={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,.attachmentCount=1,.pAttachments=&attachment,.subpassCount=1,.pSubpasses=&sub};MS_DO(vkCreateRenderPass(c->device,&rp,NULL,&w->pass),"msaa broadcast pass");
 VkFramebufferCreateInfo f={.sType=VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,.renderPass=w->pass,.attachmentCount=1,.pAttachments=&target->view,.width=target->width,.height=target->height,.layers=1};MS_DO(vkCreateFramebuffer(c->device,&f,NULL,&w->framebuffer),"msaa broadcast framebuffer");
 VkDescriptorSetLayoutBinding b={.binding=0,.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_FRAGMENT_BIT};VkDescriptorSetLayoutCreateInfo d={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=1,.pBindings=&b};MS_DO(vkCreateDescriptorSetLayout(c->device,&d,NULL,&w->descriptors),"msaa broadcast descriptor layout");
 VkDescriptorPoolSize size={VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1};VkDescriptorPoolCreateInfo pool={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=1,.poolSizeCount=1,.pPoolSizes=&size};MS_DO(vkCreateDescriptorPool(c->device,&pool,NULL,&w->pool),"msaa broadcast descriptor pool");
 VkDescriptorSetAllocateInfo a={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=w->pool,.descriptorSetCount=1,.pSetLayouts=&w->descriptors};MS_DO(vkAllocateDescriptorSets(c->device,&a,&w->set),"msaa broadcast descriptor");
 VkSamplerCreateInfo sampler={.sType=VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,.magFilter=VK_FILTER_NEAREST,.minFilter=VK_FILTER_NEAREST,.mipmapMode=VK_SAMPLER_MIPMAP_MODE_NEAREST,.addressModeU=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.addressModeV=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE};MS_DO(vkCreateSampler(c->device,&sampler,NULL,&w->sampler),"msaa broadcast sampler");
 VkDescriptorImageInfo image={w->sampler,target->resolve->view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};VkWriteDescriptorSet write={.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=w->set,.dstBinding=0,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.pImageInfo=&image};vkUpdateDescriptorSets(c->device,1,&write,0,NULL);
 VkPipelineLayoutCreateInfo pl={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&w->descriptors};MS_DO(vkCreatePipelineLayout(c->device,&pl,NULL,&w->layout),"msaa broadcast layout");
 VkShaderModuleCreateInfo sm={.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,.codeSize=sizeof ssx3_vk_native_present_vert_spv,.pCode=ssx3_vk_native_present_vert_spv};MS_DO(vkCreateShaderModule(c->device,&sm,NULL,&w->vertex),"msaa broadcast vertex");sm.codeSize=sizeof ssx3_vk_msaa_broadcast_frag_spv;sm.pCode=ssx3_vk_msaa_broadcast_frag_spv;MS_DO(vkCreateShaderModule(c->device,&sm,NULL,&w->fragment),"msaa broadcast fragment");
 VkPipelineShaderStageCreateInfo stages[2]={{.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_VERTEX_BIT,.module=w->vertex,.pName="main"},{.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_FRAGMENT_BIT,.module=w->fragment,.pName="main"}};
 VkPipelineVertexInputStateCreateInfo vi={.sType=VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};VkPipelineInputAssemblyStateCreateInfo ia={.sType=VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
 VkViewport viewport={0,0,(float)target->width,(float)target->height,0,1};VkRect2D scissor={{0,0},{target->width,target->height}};VkPipelineViewportStateCreateInfo vs={.sType=VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,.viewportCount=1,.pViewports=&viewport,.scissorCount=1,.pScissors=&scissor};
 VkPipelineRasterizationStateCreateInfo rs={.sType=VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,.polygonMode=VK_POLYGON_MODE_FILL,.cullMode=VK_CULL_MODE_NONE,.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE,.lineWidth=1};VkPipelineMultisampleStateCreateInfo ms={.sType=VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,.rasterizationSamples=target->samples};VkPipelineColorBlendAttachmentState blend={.colorWriteMask=15};VkPipelineColorBlendStateCreateInfo bs={.sType=VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,.attachmentCount=1,.pAttachments=&blend};
 VkGraphicsPipelineCreateInfo pi={.sType=VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,.stageCount=2,.pStages=stages,.pVertexInputState=&vi,.pInputAssemblyState=&ia,.pViewportState=&vs,.pRasterizationState=&rs,.pMultisampleState=&ms,.pColorBlendState=&bs,.layout=w->layout,.renderPass=w->pass};MS_DO(vkCreateGraphicsPipelines(c->device,VK_NULL_HANDLE,1,&pi,NULL,&w->pipeline),"msaa broadcast pipeline");return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_msaa_broadcast_record(struct ssx3_vk_msaa_broadcast *w,VkImageLayout input)
{
 if(!owner(w)||!w->pipeline||w->core->command_state!=SSX3_VK_RECORDING||w->recorded)return SSX3_VK_ARGUMENT;
 struct ssx3_vk_context *c=w->core;struct ssx3_vk_image *t=w->target,*r=t->resolve;
 enum ssx3_vk_status s=ssx3_vk_image_barrier(c,r,input,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,VK_ACCESS_MEMORY_WRITE_BIT|VK_ACCESS_MEMORY_READ_BIT,VK_ACCESS_SHADER_READ_BIT);if(s)return s;
 VkImageLayout old=t->layout_known?t->layout:VK_IMAGE_LAYOUT_UNDEFINED;
 s=ssx3_vk_image_barrier(c,t,old,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,old==VK_IMAGE_LAYOUT_UNDEFINED?VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT:VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,old==VK_IMAGE_LAYOUT_UNDEFINED?0:VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);if(s)return s;
 VkRenderPassBeginInfo begin={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,.renderPass=w->pass,.framebuffer=w->framebuffer,.renderArea={{0,0},{t->width,t->height}}};vkCmdBeginRenderPass(c->command,&begin,VK_SUBPASS_CONTENTS_INLINE);vkCmdBindPipeline(c->command,VK_PIPELINE_BIND_POINT_GRAPHICS,w->pipeline);vkCmdBindDescriptorSets(c->command,VK_PIPELINE_BIND_POINT_GRAPHICS,w->layout,0,1,&w->set,0,NULL);vkCmdDraw(c->command,3,1,0,0);vkCmdEndRenderPass(c->command);
 s=ssx3_vk_image_barrier(c,t,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT);if(!s)w->recorded=1;return s;
}
void ssx3_vk_msaa_broadcast_pending(struct ssx3_vk_msaa_broadcast *w)
{if(owner(w)&&w->recorded){w->target->layout_known=0;w->target->resolve->layout_known=0;}}
void ssx3_vk_msaa_broadcast_complete(struct ssx3_vk_msaa_broadcast *w)
{if(owner(w)&&w->recorded){w->target->layout=w->target->resolve->layout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;w->target->layout_known=w->target->resolve->layout_known=1;}}
enum ssx3_vk_status ssx3_vk_msaa_broadcast_close(struct ssx3_vk_msaa_broadcast **slot)
{
 if(!slot||!*slot)return SSX3_VK_ARGUMENT;struct ssx3_vk_msaa_broadcast *w=*slot;if(!owner(w))return SSX3_VK_ARGUMENT;struct ssx3_vk_context *c=w->core;
 if(c->submission_in_use||(!c->device_lost&&c->command_state!=SSX3_VK_IDLE))return SSX3_VK_BUSY;
 if(w->pipeline)vkDestroyPipeline(c->device,w->pipeline,NULL);if(w->fragment)vkDestroyShaderModule(c->device,w->fragment,NULL);if(w->vertex)vkDestroyShaderModule(c->device,w->vertex,NULL);if(w->layout)vkDestroyPipelineLayout(c->device,w->layout,NULL);if(w->pool)vkDestroyDescriptorPool(c->device,w->pool,NULL);if(w->sampler)vkDestroySampler(c->device,w->sampler,NULL);if(w->descriptors)vkDestroyDescriptorSetLayout(c->device,w->descriptors,NULL);if(w->framebuffer)vkDestroyFramebuffer(c->device,w->framebuffer,NULL);if(w->pass)vkDestroyRenderPass(c->device,w->pass,NULL);
 w->pipeline=VK_NULL_HANDLE;w->fragment=w->vertex=VK_NULL_HANDLE;w->layout=VK_NULL_HANDLE;w->pool=VK_NULL_HANDLE;w->sampler=VK_NULL_HANDLE;w->descriptors=VK_NULL_HANDLE;w->framebuffer=VK_NULL_HANDLE;w->pass=VK_NULL_HANDLE;
 if(w->child){enum ssx3_vk_status s=ssx3_vk_child_close(c);if(s)return s;w->child=0;}free(w);*slot=NULL;return SSX3_VK_OK;
}
