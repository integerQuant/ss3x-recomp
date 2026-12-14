#include "runtime/vulkan/loading_ui.h"
#include "rendering/display/widescreen.h"
#include "platform/common/render_limits.h"
#include "runtime/render/image_version.h"
#include "runtime/render/frame_version.h"
#include "gpu_vulkan_shaders.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <fenv.h>
struct ssx3_vk_loading_ui {
 struct ssx3_vk_loading_ui **slot;struct ssx3_vk_context *context;uintptr_t cookie;
 unsigned registered,phase,command_active,command_submitted;
 uint64_t attempt,submission;
 struct ssx3_loading_material_view materials[2];
 struct ssx3_loading_ui_draw input;struct ssx3_vk_loading_target target;
 struct ssx3_loading_native_receipt effect;
 struct ssx3_vk_image texture;struct ssx3_vk_transfer transfer;
 struct ssx3_vk_buffer vertices,uniforms;
 VkShaderModule vertex_module,fragment_module;VkPipeline pipeline;
 VkRenderPass renderpass;VkFramebuffer framebuffer;VkSampler sampler;
 VkDescriptorSetLayout descriptor_layout;VkPipelineLayout pipeline_layout;
 VkDescriptorPool descriptor_pool;VkDescriptorSet descriptor;
};
static enum ssx3_vk_status native(struct ssx3_vk_context*c,VkResult r,const char*op){return ssx3_vk_native_error(c,r,op,NULL);}
static enum ssx3_vk_status refuse(struct ssx3_vk_context*c,enum ssx3_vk_status s,const char*op,const char*why){
 memset(&c->error,0,sizeof c->error);c->error.status=s;snprintf(c->error.operation,sizeof c->error.operation,"%s",op);snprintf(c->error.detail,sizeof c->error.detail,"%s",why);return s;
}
static enum ssx3_vk_status check(struct ssx3_vk_context*c,unsigned effect){
 if(!c||c->original_self!=c||!c->owner_cookie||!c->device)return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 if(effect&&(c->device_lost||c->closing||c->command_state==SSX3_VK_POISONED))return c->device_lost?SSX3_VK_DEVICE_LOST:SSX3_VK_NATIVE;
 return SSX3_VK_OK;
}
static int owned(struct ssx3_vk_context*c,struct ssx3_vk_loading_ui*d){return d&&d->slot&&*d->slot==d&&d->context==c&&d->cookie==c->owner_cookie;}
static int image_valid(struct ssx3_vk_context*c,struct ssx3_vk_image*i,VkFormat format,VkImageUsageFlags usage){
 return i&&i->original_self==i&&i->owner==c&&i->owner_cookie==c->owner_cookie&&i->registered&&i->image&&i->view&&i->memory&&i->format==format&&i->levels==1&&(i->usage&usage)==usage&&i->layout_known&&i->layout!=VK_IMAGE_LAYOUT_UNDEFINED;
}
/* Every failed output remains unauthoritative except the Vulkan pipeline
 * partial-output exception, whose zero-initialized handle is cleanup-valid. */
#define MAKE(type,dest,expression,label) do {type made=VK_NULL_HANDLE;VkResult r=(expression);if(r==VK_SUCCESS)(dest)=made;enum ssx3_vk_status ms=native(c,r,label);if(ms)return ms;}while(0)
static enum ssx3_vk_status renderpass_open(struct ssx3_vk_context*c,struct ssx3_vk_loading_ui*d){
 VkSampleCountFlagBits samples=d->target.color->samples;
 if(samples==VK_SAMPLE_COUNT_1_BIT){
 VkAttachmentDescription a[2]={
 {.format=VK_FORMAT_R8G8B8A8_UNORM,.samples=VK_SAMPLE_COUNT_1_BIT,.loadOp=VK_ATTACHMENT_LOAD_OP_LOAD,.storeOp=VK_ATTACHMENT_STORE_OP_STORE,.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE,.initialLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,.finalLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},
 {.format=VK_FORMAT_D32_SFLOAT_S8_UINT,.samples=VK_SAMPLE_COUNT_1_BIT,.loadOp=VK_ATTACHMENT_LOAD_OP_LOAD,.storeOp=VK_ATTACHMENT_STORE_OP_STORE,.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_LOAD,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_STORE,.initialLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,.finalLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL}};
 VkAttachmentReference color={0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},depth={1,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
 VkSubpassDescription sub={.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS,.colorAttachmentCount=1,.pColorAttachments=&color,.pDepthStencilAttachment=&depth};
 VkPipelineStageFlags stage=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
 VkAccessFlags access=VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
 VkSubpassDependency dep={.srcSubpass=VK_SUBPASS_EXTERNAL,.dstSubpass=0,.srcStageMask=stage,.dstStageMask=stage,.srcAccessMask=access,.dstAccessMask=access};
 VkRenderPassCreateInfo rp={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,.attachmentCount=2,.pAttachments=a,.subpassCount=1,.pSubpasses=&sub,.dependencyCount=1,.pDependencies=&dep};
 MAKE(VkRenderPass,d->renderpass,vkCreateRenderPass(c->device,&rp,NULL,&made),"vkCreateRenderPass(loading LOAD)");
 }else{
 VkAttachmentDescription2 a[4]={
 {.sType=VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2,.format=VK_FORMAT_R8G8B8A8_UNORM,.samples=samples,.loadOp=VK_ATTACHMENT_LOAD_OP_LOAD,.storeOp=VK_ATTACHMENT_STORE_OP_STORE,.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE,.initialLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,.finalLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},
 {.sType=VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2,.format=VK_FORMAT_D32_SFLOAT_S8_UINT,.samples=samples,.loadOp=VK_ATTACHMENT_LOAD_OP_LOAD,.storeOp=VK_ATTACHMENT_STORE_OP_STORE,.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_LOAD,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_STORE,.initialLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,.finalLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL},
 {.sType=VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2,.format=VK_FORMAT_R8G8B8A8_UNORM,.samples=VK_SAMPLE_COUNT_1_BIT,.loadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.storeOp=VK_ATTACHMENT_STORE_OP_STORE,.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE,.initialLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,.finalLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},
 {.sType=VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2,.format=VK_FORMAT_D32_SFLOAT_S8_UINT,.samples=VK_SAMPLE_COUNT_1_BIT,.loadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.storeOp=VK_ATTACHMENT_STORE_OP_STORE,.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_STORE,.initialLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,.finalLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL}};
 VkAttachmentReference2 color={.sType=VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2,.attachment=0,.layout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT};
 VkAttachmentReference2 depth={.sType=VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2,.attachment=1,.layout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,.aspectMask=VK_IMAGE_ASPECT_DEPTH_BIT|VK_IMAGE_ASPECT_STENCIL_BIT};
 VkAttachmentReference2 cr={.sType=VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2,.attachment=2,.layout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT};
 VkAttachmentReference2 dr={.sType=VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2,.attachment=3,.layout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,.aspectMask=VK_IMAGE_ASPECT_DEPTH_BIT|VK_IMAGE_ASPECT_STENCIL_BIT};
 VkSubpassDescriptionDepthStencilResolve ds={.sType=VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_DEPTH_STENCIL_RESOLVE,.depthResolveMode=VK_RESOLVE_MODE_SAMPLE_ZERO_BIT,.stencilResolveMode=VK_RESOLVE_MODE_SAMPLE_ZERO_BIT,.pDepthStencilResolveAttachment=&dr};
 VkSubpassDescription2 sub={.sType=VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_2,.pNext=&ds,.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS,.colorAttachmentCount=1,.pColorAttachments=&color,.pResolveAttachments=&cr,.pDepthStencilAttachment=&depth};
 VkPipelineStageFlags stage=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
 VkAccessFlags access=VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
 VkSubpassDependency2 dep={.sType=VK_STRUCTURE_TYPE_SUBPASS_DEPENDENCY_2,.srcSubpass=VK_SUBPASS_EXTERNAL,.dstSubpass=0,.srcStageMask=stage,.dstStageMask=stage,.srcAccessMask=access,.dstAccessMask=access};
 VkRenderPassCreateInfo2 rp={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO_2,.attachmentCount=4,.pAttachments=a,.subpassCount=1,.pSubpasses=&sub,.dependencyCount=1,.pDependencies=&dep};
 MAKE(VkRenderPass,d->renderpass,c->create_render_pass2(c->device,&rp,NULL,&made),"vkCreateRenderPass2(loading LOAD)");
 }
 VkImageView views[4]={d->target.color->view,d->target.depth->view,VK_NULL_HANDLE,VK_NULL_HANDLE};
 if(samples!=VK_SAMPLE_COUNT_1_BIT){views[2]=d->target.color->resolve->view;views[3]=d->target.depth->resolve->view;}
 VkFramebufferCreateInfo fb={.sType=VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,.renderPass=d->renderpass,.attachmentCount=samples==VK_SAMPLE_COUNT_1_BIT?2u:4u,.pAttachments=views,.width=d->target.width,.height=d->target.height,.layers=1};
 MAKE(VkFramebuffer,d->framebuffer,vkCreateFramebuffer(c->device,&fb,NULL,&made),"vkCreateFramebuffer(loading borrowed)");return SSX3_VK_OK;
}
static enum ssx3_vk_status layouts_open(struct ssx3_vk_context*c,struct ssx3_vk_loading_ui*d){
 VkDescriptorSetLayoutBinding b[2]={{.binding=0,.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_VERTEX_BIT},{.binding=1,.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_FRAGMENT_BIT}};
 VkDescriptorSetLayoutCreateInfo ci={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=2,.pBindings=b};
 MAKE(VkDescriptorSetLayout,d->descriptor_layout,vkCreateDescriptorSetLayout(c->device,&ci,NULL,&made),"vkCreateDescriptorSetLayout(loading)");
 VkPipelineLayoutCreateInfo pl={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&d->descriptor_layout};
 MAKE(VkPipelineLayout,d->pipeline_layout,vkCreatePipelineLayout(c->device,&pl,NULL,&made),"vkCreatePipelineLayout(loading)");
 VkDescriptorPoolSize sizes[2]={{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1},{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1}};
 VkDescriptorPoolCreateInfo pool={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=1,.poolSizeCount=2,.pPoolSizes=sizes};
 MAKE(VkDescriptorPool,d->descriptor_pool,vkCreateDescriptorPool(c->device,&pool,NULL,&made),"vkCreateDescriptorPool(loading)");return SSX3_VK_OK;
}
static enum ssx3_vk_status pipeline_open(struct ssx3_vk_context *c,struct ssx3_vk_loading_ui *d) {
 VkShaderModuleCreateInfo sm={.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,.codeSize=ssx3_vk_loading_ui_vert_spv_bytes,.pCode=ssx3_vk_loading_ui_vert_spv};
 VkShaderModule module=VK_NULL_HANDLE;
 VkResult result=vkCreateShaderModule(c->device,&sm,NULL,&module);
 if(result==VK_SUCCESS)d->vertex_module=module;
 enum ssx3_vk_status s=native(c,result,"vkCreateShaderModule(draw vertex)");if(s)return s;
 sm.codeSize=ssx3_vk_loading_ui_frag_spv_bytes;
 sm.pCode=ssx3_vk_loading_ui_frag_spv;
 module=VK_NULL_HANDLE;result=vkCreateShaderModule(c->device,&sm,NULL,&module);
 if(result==VK_SUCCESS)d->fragment_module=module;
 s=native(c,result,"vkCreateShaderModule(draw fragment)");if(s)return s;
 VkPipelineShaderStageCreateInfo stages[2]={
  {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_VERTEX_BIT,.module=d->vertex_module,.pName="main"},
  {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_FRAGMENT_BIT,.module=d->fragment_module,.pName="main"}};
 VkVertexInputBindingDescription binding={0,48,VK_VERTEX_INPUT_RATE_VERTEX};
 VkVertexInputAttributeDescription attrs[4]={{0,0,VK_FORMAT_R32G32B32_SFLOAT,0},{1,0,VK_FORMAT_R8G8B8A8_UNORM,12},{2,0,VK_FORMAT_R32G32_SFLOAT,16},{3,0,VK_FORMAT_R32G32_SFLOAT,24}};
 VkPipelineVertexInputStateCreateInfo vi={.sType=VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,.vertexBindingDescriptionCount=1,.pVertexBindingDescriptions=&binding,.vertexAttributeDescriptionCount=4,.pVertexAttributeDescriptions=attrs};
 VkPipelineInputAssemblyStateCreateInfo ia={.sType=VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP};
 VkPipelineViewportStateCreateInfo vp={.sType=VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,.viewportCount=1,.scissorCount=1};
 VkPipelineRasterizationStateCreateInfo rs={.sType=VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,.polygonMode=VK_POLYGON_MODE_FILL,.cullMode=VK_CULL_MODE_NONE,.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE,.lineWidth=1};
 VkPipelineMultisampleStateCreateInfo ms={.sType=VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,.rasterizationSamples=d->target.color->samples};
 VkPipelineDepthStencilStateCreateInfo ds={.sType=VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,.depthTestEnable=VK_TRUE,
  .depthWriteEnable=VK_TRUE,.depthCompareOp=VK_COMPARE_OP_ALWAYS,.minDepthBounds=0,.maxDepthBounds=1};
 VkPipelineColorBlendAttachmentState blend={.blendEnable=VK_TRUE,
  .srcColorBlendFactor=VK_BLEND_FACTOR_SRC_ALPHA,.dstColorBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,.colorBlendOp=VK_BLEND_OP_ADD,
  .srcAlphaBlendFactor=VK_BLEND_FACTOR_SRC_ALPHA,.dstAlphaBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,.alphaBlendOp=VK_BLEND_OP_ADD,
  .colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT};
 VkPipelineColorBlendStateCreateInfo cb={.sType=VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,.attachmentCount=1,.pAttachments=&blend};
 VkDynamicState states[]={VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR};
 VkPipelineDynamicStateCreateInfo dyn={.sType=VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,.dynamicStateCount=2,.pDynamicStates=states};
 VkGraphicsPipelineCreateInfo pi={.sType=VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,.stageCount=2,.pStages=stages,.pVertexInputState=&vi,.pInputAssemblyState=&ia,
  .pViewportState=&vp,.pRasterizationState=&rs,.pMultisampleState=&ms,.pDepthStencilState=&ds,.pColorBlendState=&cb,.pDynamicState=&dyn,
  .layout=d->pipeline_layout,.renderPass=d->renderpass,.subpass=0,.basePipelineIndex=-1};
 /* Pipeline creation is the explicit Vulkan exception: every returned
  * pipeline/null is cleanup-valid even when this call reports failure. */
 s=native(c,vkCreateGraphicsPipelines(c->device,VK_NULL_HANDLE,1,&pi,NULL,&d->pipeline),"vkCreateGraphicsPipelines(draw)");return s;
}

static enum ssx3_vk_status finish_resources(struct ssx3_vk_context*c,struct ssx3_vk_loading_ui*d){
 enum ssx3_vk_status s=ssx3_vk_transfer_close(c,&d->transfer);if(s)return s;
 unsigned n=d->input.material_index;
 VkSamplerCreateInfo ci={.sType=VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,.magFilter=VK_FILTER_LINEAR,.minFilter=VK_FILTER_LINEAR,.mipmapMode=VK_SAMPLER_MIPMAP_MODE_NEAREST,
 .addressModeU=n?VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE:VK_SAMPLER_ADDRESS_MODE_REPEAT,.addressModeV=n?VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE:VK_SAMPLER_ADDRESS_MODE_REPEAT,.addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.maxAnisotropy=1,.minLod=0,.maxLod=0};
 MAKE(VkSampler,d->sampler,vkCreateSampler(c->device,&ci,NULL,&made),"vkCreateSampler(loading linear)");
 VkDescriptorSetAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=d->descriptor_pool,.descriptorSetCount=1,.pSetLayouts=&d->descriptor_layout};
 MAKE(VkDescriptorSet,d->descriptor,vkAllocateDescriptorSets(c->device,&ai,&made),"vkAllocateDescriptorSets(loading)");
 VkDescriptorBufferInfo buffer={d->uniforms.buffer,0,176};VkDescriptorImageInfo image={d->sampler,d->texture.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
 VkWriteDescriptorSet writes[2]={
 {.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=d->descriptor,.dstBinding=0,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,.pBufferInfo=&buffer},
 {.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=d->descriptor,.dstBinding=1,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.pImageInfo=&image}};
 vkUpdateDescriptorSets(c->device,2,writes,0,NULL);return SSX3_VK_OK;
}
static enum ssx3_vk_status draw_wait(struct ssx3_vk_context*c,struct ssx3_vk_loading_ui*d,struct ssx3_loading_native_receipt*out){
 if(c->device_lost)return SSX3_VK_DEVICE_LOST;
 if(!d->command_submitted||d->attempt!=c->attempted||d->submission!=c->submitted)return SSX3_VK_NATIVE;
 enum ssx3_vk_status status=ssx3_vk_command_wait(c,SSX3_VK_WAIT_NS);
 d->effect.has_native_result=c->has_retirement_result;d->effect.native_result=(int32_t)c->retirement_result;
 if(status){*out=d->effect;return status;}
 d->target.color->layout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;d->target.color->layout_known=1;
 d->target.depth->layout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;d->target.depth->layout_known=1;
 if(d->target.color->resolve){d->target.color->resolve->layout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;d->target.color->resolve->layout_known=1;}
 if(d->target.depth->resolve){d->target.depth->resolve->layout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;d->target.depth->resolve->layout_known=1;}
 d->command_active=0;d->phase=3;d->effect.effects|=SSX3_LOADING_FENCE_COMPLETED;*out=d->effect;return SSX3_VK_OK;
}
static enum ssx3_vk_status draw_record(struct ssx3_vk_context*c,struct ssx3_vk_loading_ui*d,struct ssx3_loading_native_receipt*out){
 const struct ssx3_vk_loading_target*t=&d->target;
 d->command_active=1;enum ssx3_vk_status s=ssx3_vk_command_begin(c);if(s)return s;
 s=ssx3_vk_image_barrier(c,t->color,t->color->layout,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT,VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);if(s)return s;
 s=ssx3_vk_image_barrier(c,t->depth,t->depth->layout,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT,VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);if(s)return s;
 if(t->color->resolve){struct ssx3_vk_image*r=t->color->resolve;s=ssx3_vk_image_barrier(c,r,r->layout,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);if(s)return s;}
 if(t->depth->resolve){struct ssx3_vk_image*r=t->depth->resolve;s=ssx3_vk_image_barrier(c,r,r->layout,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT,VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);if(s)return s;}
 VkBufferMemoryBarrier b[2]={
 {.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_HOST_WRITE_BIT,.dstAccessMask=VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.buffer=d->vertices.buffer,.size=VK_WHOLE_SIZE},
 {.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_HOST_WRITE_BIT,.dstAccessMask=VK_ACCESS_UNIFORM_READ_BIT,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.buffer=d->uniforms.buffer,.size=VK_WHOLE_SIZE}};
 vkCmdPipelineBarrier(c->command,VK_PIPELINE_STAGE_HOST_BIT,VK_PIPELINE_STAGE_VERTEX_INPUT_BIT|VK_PIPELINE_STAGE_VERTEX_SHADER_BIT,0,0,NULL,2,b,0,NULL);
 VkRenderPassBeginInfo rp={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,.renderPass=d->renderpass,.framebuffer=d->framebuffer,.renderArea={{0,0},{t->width,t->height}}};
 vkCmdBeginRenderPass(c->command,&rp,VK_SUBPASS_CONTENTS_INLINE);vkCmdBindPipeline(c->command,VK_PIPELINE_BIND_POINT_GRAPHICS,d->pipeline);
 VkViewport vp={0,0,(float)t->width,(float)t->height,0,1};VkRect2D sc={{0,0},{t->width,t->height}};vkCmdSetViewport(c->command,0,1,&vp);vkCmdSetScissor(c->command,0,1,&sc);
 VkDeviceSize off=0;vkCmdBindVertexBuffers(c->command,0,1,&d->vertices.buffer,&off);vkCmdBindDescriptorSets(c->command,VK_PIPELINE_BIND_POINT_GRAPHICS,d->pipeline_layout,0,1,&d->descriptor,0,NULL);
 vkCmdDraw(c->command,4,1,0,0);vkCmdEndRenderPass(c->command);d->effect.effects|=SSX3_LOADING_RECORDED;
 uint64_t before=c->attempted;s=ssx3_vk_command_submit(c,0,NULL,NULL,0,NULL);if(c->attempted!=before)d->attempt=c->attempted;d->effect.native_attempt=d->attempt;
 if(s){if(c->submission_in_use){t->color->layout_known=0;t->depth->layout_known=0;if(t->color->resolve)t->color->resolve->layout_known=0;if(t->depth->resolve)t->depth->resolve->layout_known=0;}*out=d->effect;return s;}
 d->command_submitted=1;d->submission=c->submitted;d->phase=2;d->effect.native_submission=d->submission;d->effect.effects|=SSX3_LOADING_SUBMITTED;t->color->layout_known=0;t->depth->layout_known=0;if(t->color->resolve)t->color->resolve->layout_known=0;if(t->depth->resolve)t->depth->resolve->layout_known=0;
 return draw_wait(c,d,out);
}
enum ssx3_vk_status ssx3_vk_loading_ui_open(struct ssx3_vk_context*c,struct ssx3_vk_loading_ui**out,const struct ssx3_loading_material_view m[2]){
 enum ssx3_vk_status s=check(c,1);if(s)return s;if(!out||*out||!m||c->command_state!=SSX3_VK_IDLE)return SSX3_VK_ARGUMENT;
 for(unsigned i=0;i<2;i++){unsigned n=i?128:32;if(m[i].ordinal!=i||!m[i].rgba||m[i].width!=n||m[i].height!=n||m[i].row_stride!=n*4||m[i].rgba_bytes!=(size_t)n*n*4||!m[i].history_generation||!m[i].object_generation||!m[i].resource_generation)return refuse(c,SSX3_VK_PROFILE,"loading material","exact retained32/128 one-level RGBA materials required");}
 VkFormatProperties props;vkGetPhysicalDeviceFormatProperties(c->physical,VK_FORMAT_R8G8B8A8_UNORM,&props);
 if(!(props.optimalTilingFeatures&VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT))return refuse(c,SSX3_VK_PROFILE,"loading material","actualRGBA linear filtering required");
 struct ssx3_vk_loading_ui*d=calloc(1,sizeof*d);if(!d)return refuse(c,SSX3_VK_NOMEM,"loading owner allocation","calloc refused; no native GPU call");
 d->slot=out;d->context=c;d->cookie=c->owner_cookie;memcpy(d->materials,m,sizeof d->materials);*out=d;
 s=ssx3_vk_child_open(c);if(s)return s;d->registered=1;return SSX3_VK_OK;
}

/* Pre-effect domain check only; these CPU values never become vertex/shader
 * output or GPU completion. Actual15 literal operations still run on GPU. */
static float loading_float(const void*p){float f;memcpy(&f,p,4);return f;}
static int loading_dot(const float v[4],const uint32_t*words,float*out){
 volatile float a=v[0]*loading_float(words),b=v[1]*loading_float(words+1),c=v[2]*loading_float(words+2),d=v[3]*loading_float(words+3);
 volatile float x=a+b,y=x+c,z=y+d;if(!isfinite(a)||!isfinite(b)||!isfinite(c)||!isfinite(d)||!isfinite(x)||!isfinite(y)||!isfinite(z))return 0;*out=z;return 1;
}
static int loading_domain(const struct ssx3_loading_ui_draw*q){
 for(unsigned n=0;n<4;n++){
  float v[4]={loading_float(q->vertex[n]),loading_float(q->vertex[n]+4),loading_float(q->vertex[n]+8),1},r[4],h[4];
  for(unsigned i=0;i<4;i++)if(!loading_dot(v,q->uniform_words+i*4,&r[i]))return 0;
  volatile float x=r[0]+loading_float(q->vertex[n]+16),y=r[1]+loading_float(q->vertex[n]+20);if(!isfinite(x)||!isfinite(y))return 0;r[0]=x;r[1]=y;
  for(unsigned i=0;i<4;i++)if(!loading_dot(r,q->uniform_words+16+i*4,&h[i]))return 0;
  if(h[3]!=1.0f)return 0;
  for(unsigned i=0;i<3;i++){volatile float m=h[i]*loading_float(q->uniform_words+32+i),w=m+loading_float(q->uniform_words+36+i);if(!isfinite(m)||!isfinite(w))return 0;
   volatile float clip=i<2?2.0f*w/(i?480.0f:640.0f)-1.0f:w/16777215.0f;if(!isfinite(clip))return 0;}
 }
 return 1;
}
static int inputs(const struct ssx3_loading_ui_draw*q){
 for(unsigned i=0;i<40;i++){float v;memcpy(&v,&q->uniform_words[i],4);if(!isfinite(v))return 0;}
 for(unsigned r=3;r<=7;r+=4){for(unsigned j=0;j<3;j++)if(q->uniform_words[r*4+j]&0x7fffffffu)return 0;if(q->uniform_words[r*4+3]!=0x3f800000u)return 0;}
 for(unsigned i=0;i<4;i++)for(unsigned j=0;j<32;j+=4){if(j==12)continue;float v;memcpy(&v,q->vertex[i]+j,4);if(!isfinite(v))return 0;}
 return loading_domain(q);
}
enum ssx3_vk_status ssx3_vk_loading_ui_draw(struct ssx3_vk_context*c,struct ssx3_vk_loading_ui*d,const struct ssx3_vk_loading_target*t,const struct ssx3_loading_ui_draw*q,struct ssx3_loading_native_receipt*out){
 enum ssx3_vk_status s=check(c,1);if(s)return s;if(!owned(c,d)||d->phase||!t||!q||!out||c->command_state!=SSX3_VK_IDLE)return SSX3_VK_ARGUMENT;
 unsigned i=q->material_index;
 if(i>1||q->source_texture_id!=d->materials[i].source_texture_id||q->source_texture_id>0xffff||q->address_u!=(i?3u:1u)||q->address_v!=(i?3u:1u)||!inputs(q)||fegetround()!=FE_TONEAREST)return refuse(c,SSX3_VK_PROFILE,"loading draw inputs","exactmaterial/sampler/finitehomogeneousW1/RNE profile required");
 if(q->source_state[0]!=(0x02c00000u|(i?3u:0u))||q->source_state[1]!=0x00100a14u||q->source_state[2]!=0x80000000u||q->source_state[3]!=(0xffff0000u|q->source_texture_id)||q->source_state[4]!=UINT32_MAX)return refuse(c,SSX3_VK_PROFILE,"loading draw state","exact selected20B state required");
 if(!t->width||!t->height||t->width>SSX3_HOST_RENDER_MAX_AXIS||t->height>SSX3_HOST_RENDER_MAX_AXIS||(uint64_t)t->width*t->height*4u>SSX3_HOST_RENDER_MAX_BYTES||t->width>c->properties.limits.maxFramebufferWidth||t->height>c->properties.limits.maxFramebufferHeight||t->width>c->properties.limits.maxViewportDimensions[0]||t->height>c->properties.limits.maxViewportDimensions[1]||c->properties.limits.viewportBoundsRange[0]>0.0f||t->width>c->properties.limits.viewportBoundsRange[1]||t->height>c->properties.limits.viewportBoundsRange[1]||!t->resource_generation||!t->color_generation||!t->depth_generation||!image_valid(c,t->color,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT)||!image_valid(c,t->depth,VK_FORMAT_D32_SFLOAT_S8_UINT,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT)||t->color->width!=t->width||t->color->height!=t->height||t->depth->width!=t->width||t->depth->height!=t->height)return refuse(c,SSX3_VK_PROFILE,"loading target","initialized current bounded physical37/130 attachments required");
 if(t->color->samples!=t->depth->samples)return refuse(c,SSX3_VK_PROFILE,"loading target","attachment sample counts differ");
 if(t->color->samples!=VK_SAMPLE_COUNT_1_BIT){
  uint32_t mask=0;s=ssx3_vk_msaa_capabilities(c,&mask);if(s)return s;
  unsigned count=t->color->samples==VK_SAMPLE_COUNT_2_BIT?2u:t->color->samples==VK_SAMPLE_COUNT_4_BIT?4u:0u;
  struct ssx3_vk_image*cr=t->color->resolve,*dr=t->depth->resolve;
  if(!count||!(mask&(1u<<count))||!image_valid(c,cr,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT)||!image_valid(c,dr,VK_FORMAT_D32_SFLOAT_S8_UINT,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT)||cr->samples!=VK_SAMPLE_COUNT_1_BIT||dr->samples!=VK_SAMPLE_COUNT_1_BIT||cr->width!=t->width||cr->height!=t->height||dr->width!=t->width||dr->height!=t->height)return refuse(c,SSX3_VK_PROFILE,"loading target","multisample resolve attachments unavailable");
 }
 s=ssx3_native_render_image_version_invalidate(t->color);if(s)return s;
 s=ssx3_native_render_image_version_invalidate(t->depth);if(s)return s;
 ssx3_native_render_frame_image_detach(t->color);ssx3_native_render_frame_image_detach(t->depth);
 d->target=*t;d->input=*q;d->phase=4;d->effect.primitive=6;d->effect.vertex_count=4;d->effect.source_texture_id=q->source_texture_id;d->effect.actual_color_format=37;d->effect.actual_depth_format=130;d->effect.logical_depth_bits=24;d->effect.sub_pixel_precision_bits=c->properties.limits.subPixelPrecisionBits;d->effect.sub_texel_precision_bits=c->properties.limits.subTexelPrecisionBits;
 s=ssx3_vk_buffer_open(c,&d->vertices,192,VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);if(s)return s;
 s=ssx3_vk_buffer_open(c,&d->uniforms,176,VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);if(s)return s;
 unsigned char vertices[192]={0};for(unsigned v=0;v<4;v++)memcpy(vertices+v*48,q->vertex[v],32);
 uint32_t u[44];memcpy(u,q->uniform_words,160);float native_extent[4]={640,480,16777215.0f,ssx3_widescreen_scale(t->width,t->height)};memcpy(u+40,native_extent,16);
 s=ssx3_vk_buffer_write(c,&d->vertices,0,vertices,192);if(s)return s;s=ssx3_vk_buffer_write(c,&d->uniforms,0,u,176);if(s)return s;
 s=renderpass_open(c,d);if(s)return s;s=layouts_open(c,d);if(s)return s;s=pipeline_open(c,d);if(s)return s;
 const struct ssx3_loading_material_view*m=&d->materials[i];s=ssx3_vk_image_open(c,&d->texture,m->width,m->height,1,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT,SSX3_VK_DEPTH_NONE);if(s)return s;
 struct ssx3_vk_image_level level={m->rgba,m->width,m->height,m->rgba_bytes,m->row_stride};
 s=ssx3_vk_image_upload_rgba(c,&d->transfer,&d->texture,1,&level);
 if(s){if(s==SSX3_VK_TIMEOUT&&d->transfer.submitted)d->phase=1;*out=d->effect;return s;}
 s=finish_resources(c,d);if(s)return s;return draw_record(c,d,out);
}
enum ssx3_vk_status ssx3_vk_loading_ui_resume(struct ssx3_vk_context*c,struct ssx3_vk_loading_ui*d,struct ssx3_loading_native_receipt*out){
 enum ssx3_vk_status s=check(c,1);if(s)return s;if(!owned(c,d)||!out)return SSX3_VK_ARGUMENT;
 if(d->phase==1){
  if(!d->transfer.submitted||d->transfer.attempt!=c->attempted)return SSX3_VK_NATIVE;
  s=ssx3_vk_command_wait(c,SSX3_VK_WAIT_NS);if(s)return s;
  d->texture.layout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;d->texture.layout_known=1;d->transfer.active=0;memset(&c->error,0,sizeof c->error);d->phase=4;
  s=finish_resources(c,d);if(s)return s;return draw_record(c,d,out);
 }
 if(d->phase==2)return draw_wait(c,d,out);
 return SSX3_VK_NOT_READY;
}
enum ssx3_vk_status ssx3_vk_loading_ui_close(struct ssx3_vk_context*c,struct ssx3_vk_loading_ui**slot){
 enum ssx3_vk_status s=check(c,0);if(s)return s;if(!slot)return SSX3_VK_ARGUMENT;if(!*slot)return SSX3_VK_OK;
 struct ssx3_vk_loading_ui*d=*slot;if(!owned(c,d)||d->slot!=slot)return SSX3_VK_ARGUMENT;struct ssx3_vk_error first=c->error;
 if(c->submission_in_use&&!((d->command_active&&d->attempt&&d->attempt==c->attempted)||(d->transfer.active&&d->transfer.attempt&&d->transfer.attempt==c->attempted)))return SSX3_VK_BUSY;
 s=ssx3_vk_retire_for_cleanup(c);if(s)return s;
 if(d->command_active&&!c->device_lost){s=ssx3_vk_command_discard(c);if(s)return s;}d->command_active=0;
 s=ssx3_vk_transfer_close(c,&d->transfer);if(s)return s;
 if(d->framebuffer){vkDestroyFramebuffer(c->device,d->framebuffer,NULL);d->framebuffer=0;}
 if(d->descriptor_pool){vkDestroyDescriptorPool(c->device,d->descriptor_pool,NULL);d->descriptor_pool=0;}
 if(d->pipeline){vkDestroyPipeline(c->device,d->pipeline,NULL);d->pipeline=0;}
 if(d->fragment_module){vkDestroyShaderModule(c->device,d->fragment_module,NULL);d->fragment_module=0;}
 if(d->vertex_module){vkDestroyShaderModule(c->device,d->vertex_module,NULL);d->vertex_module=0;}
 if(d->sampler){vkDestroySampler(c->device,d->sampler,NULL);d->sampler=0;}
 s=ssx3_vk_image_close(c,&d->texture);if(s)return s;s=ssx3_vk_buffer_close(c,&d->uniforms);if(s)return s;s=ssx3_vk_buffer_close(c,&d->vertices);if(s)return s;
 if(d->pipeline_layout){vkDestroyPipelineLayout(c->device,d->pipeline_layout,NULL);d->pipeline_layout=0;}
 if(d->descriptor_layout){vkDestroyDescriptorSetLayout(c->device,d->descriptor_layout,NULL);d->descriptor_layout=0;}
 if(d->renderpass){vkDestroyRenderPass(c->device,d->renderpass,NULL);d->renderpass=0;}
 if(d->registered){s=ssx3_vk_child_close(c);if(s)return s;d->registered=0;}
 free(d);*slot=NULL;if(first.status)c->error=first;return SSX3_VK_OK;
}

void ssx3_vk_loading_ui_usage(const struct ssx3_vk_loading_ui*d,size_t*allocated,size_t*staging,unsigned*framebuffers){
 if(allocated)*allocated=d?(size_t)(d->texture.allocation_size+d->vertices.allocation_size+d->uniforms.allocation_size):0;
 if(staging)*staging=d?(size_t)d->transfer.staging.allocation_size:0;
 if(framebuffers)*framebuffers=d&&d->framebuffer?1u:0u;
}
