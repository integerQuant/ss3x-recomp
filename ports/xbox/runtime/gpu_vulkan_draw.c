#include "gpu_vulkan_draw.h"
#include "gpu_vulkan_images.h"
#include "gpu_vulkan_shaders.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(sizeof(float)==4,"Vulkan packed FLOAT32 ABI required");

/* Authored host Vulkan rasterization, not translation of a title pixel shader
 * or a claim of NV2A raster fidelity. Q1 owns all original producer leases.
 * Every candidate has a stable original slot and preserves its entire native
 * prefix until actual fence completion permits teardown. */
struct draw_item {
 struct ssx3_vk_image texture;
 struct ssx3_vk_buffer vertices;
 VkSampler sampler;
 VkShaderModule vertex_module,fragment_module;
 VkPipeline pipeline;
 VkDescriptorSet descriptor;
};
struct ssx3_vk_draw {
 struct ssx3_vk_draw **slot;
 struct ssx3_vk_context *context;
 uintptr_t cookie;
 unsigned registered,command_active,command_submitted,ready;
 uint64_t submission,attempt;
 struct ssx3_vk_draw_output output;
 struct ssx3_vk_image color,depth;
 struct ssx3_vk_transfer transfer;
 VkRenderPass renderpass;
 VkFramebuffer framebuffer;
 VkDescriptorSetLayout descriptor_layout;
 VkPipelineLayout pipeline_layout;
 VkDescriptorPool descriptor_pool;
 struct draw_item items[SSX3_VK_DRAW_MAX];
};

static enum ssx3_vk_status context_check(struct ssx3_vk_context *c,unsigned effect) {
 if(!c||c->original_self!=c||!c->owner_cookie||!c->device)return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 if(effect&&(c->device_lost||c->command_state==SSX3_VK_POISONED))return c->device_lost?SSX3_VK_DEVICE_LOST:SSX3_VK_NATIVE;
 if(effect&&(c->closing||c->command_state!=SSX3_VK_IDLE))return SSX3_VK_BUSY;
 return SSX3_VK_OK;
}
static enum ssx3_vk_status refuse(struct ssx3_vk_context *c,enum ssx3_vk_status s,
 const char *op,const char *detail) {
 c->error.status=s;c->error.result=VK_SUCCESS;c->error.has_result=0;
 snprintf(c->error.operation,sizeof c->error.operation,"%s",op);
 snprintf(c->error.detail,sizeof c->error.detail,"%s",detail?detail:"");return s;
}
static enum ssx3_vk_status native(struct ssx3_vk_context *c,VkResult v,const char *op) {
 return ssx3_vk_native_error(c,v,op,NULL);
}
static int valid_owner(struct ssx3_vk_context *c,struct ssx3_vk_draw *d) {
 return d&&d->context==c&&d->cookie==c->owner_cookie&&d->slot&&*d->slot==d;
}
static enum ssx3_vk_status inputs_valid(struct ssx3_vk_context *c,
 const struct ssx3_vk_draw_target *t,uint32_t count,const struct ssx3_vk_draw_input *in,
 struct ssx3_vk_draw_diagnostic *diag) {
 char detail[192];size_t total_vertices=0,total_textures=0;
 if(!t||!in||!count||count>SSX3_VK_DRAW_MAX)
  return refuse(c,SSX3_VK_ARGUMENT,"draw inputs","target/inputs required; draw count must be 1..8");
 if(!t->width||!t->height||t->width>2048||t->height>2048) {
  snprintf(detail,sizeof detail,"target=%ux%u required axes1..2048",t->width,t->height);
  return refuse(c,SSX3_VK_LIMIT,"draw target",detail);
 }
 if(!isfinite(t->clear_depth)||t->clear_depth<0||t->clear_depth>1)
  return refuse(c,SSX3_VK_PROFILE,"draw clear depth","required finite depth in[0,1]");
 for(uint32_t i=0;i<count;i++) {
  const struct ssx3_vk_draw_input *p=&in[i];if(diag)diag->draw=i;
  if(!p->vertices||p->vertex_count<3||p->vertex_count>4096||p->vertex_count%3) {
   snprintf(detail,sizeof detail,"draw%u vertices=%u required triangle-list3..4096 multiple3",i,p->vertex_count);
   return refuse(c,SSX3_VK_PROFILE,"draw vertices",detail);
  }
  if(p->flags&~3u||p->texture_mode>1||!isfinite(p->texture_lod)||p->texture_lod<0||
   (!p->texture_mode&&(p->level_count!=1||p->texture_lod!=0)))
   return refuse(c,SSX3_VK_PROFILE,"draw state","flags require blend1/depthwrite2 only; selected texture count1/lod0 or supplied mode1");
  if(!p->viewport_width||!p->viewport_height||p->viewport_x>=t->width||p->viewport_y>=t->height||
    p->viewport_width>t->width-p->viewport_x||p->viewport_height>t->height-p->viewport_y) {
   snprintf(detail,sizeof detail,"draw%u viewport=%u,%u %ux%u target=%ux%u",i,p->viewport_x,p->viewport_y,p->viewport_width,p->viewport_height,t->width,t->height);
   return refuse(c,SSX3_VK_PROFILE,"draw viewport",detail);
  }
  for(uint32_t v=0;v<p->vertex_count;v++) {
   for(unsigned j=0;j<12;j++)if(!isfinite(p->vertices[(size_t)v*12+j])||fabsf(p->vertices[(size_t)v*12+j])>65536) {
    if(diag)diag->element=v;
    snprintf(detail,sizeof detail,"draw%u vertex%u component%u required finite abs<=65536",i,v,j);
    return refuse(c,SSX3_VK_PROFILE,"draw numeric",detail);
   }
   if(p->vertices[(size_t)v*12+3]<1.0f/65536) {
    if(diag)diag->element=v;
    snprintf(detail,sizeof detail,"draw%u vertex%u positionW required >=1/65536",i,v);
    return refuse(c,SSX3_VK_PROFILE,"draw position W",detail);
   }
  }
  if(!p->levels||!p->level_count||p->level_count>16||p->texture_lod>(float)(p->level_count-1))
   return refuse(c,SSX3_VK_PROFILE,"draw texture levels","actual level prefix1..16 and explicit LOD<=count-1 required");
  uint32_t w=p->levels[0].width,h=p->levels[0].height;
  if(!w||!h||w>8192||h>8192)
   return refuse(c,SSX3_VK_LIMIT,"draw texture extent","actual texture axes1..8192 required");
  size_t bytes=0;
  for(uint32_t j=0;j<p->level_count;j++) {
   const struct ssx3_gpu_texture_image_level *l=&p->levels[j];size_t n=(size_t)w*h*4;
   if(l->width!=w||l->height!=h||l->bytes!=n||l->row_stride!=(size_t)w*4||!l->rgba||n>64u*1024u*1024u-bytes) {
    if(diag)diag->element=j;
    snprintf(detail,sizeof detail,"draw%u mip%u actual=%ux%u bytes%zu stride%zu required=%ux%u bytes%zu stride%zu total<=64MiB",i,j,l->width,l->height,l->bytes,l->row_stride,w,h,n,(size_t)w*4);
    return refuse(c,SSX3_VK_PROFILE,"draw texture layout",detail);
   }
   bytes+=n;
   if(j+1<p->level_count&&w==1&&h==1)
    return refuse(c,SSX3_VK_PROFILE,"draw texture prefix","no levels beyond actual1x1");
   w=w>1?w/2:1;h=h>1?h/2:1;
  }
  size_t vertex_bytes=(size_t)p->vertex_count*48;
  if(vertex_bytes>1024u*1024u||vertex_bytes>8u*1024u*1024u-total_vertices||bytes>64u*1024u*1024u-total_textures)
   return refuse(c,SSX3_VK_LIMIT,"draw aggregate budget","required pervertex<=1MiB aggregatevertices<=8MiB actualtextures<=64MiB");
  total_vertices+=vertex_bytes;total_textures+=bytes;
 }
 if(diag)diag->draw=diag->element=UINT32_MAX;
 return SSX3_VK_OK;
}

static enum ssx3_vk_status target_open(struct ssx3_vk_context *c,struct ssx3_vk_draw *d,
 const struct ssx3_vk_draw_target *t) {
 enum ssx3_vk_status s=ssx3_vk_image_open(c,&d->color,t->width,t->height,1,VK_FORMAT_R8G8B8A8_UNORM,
  VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT,VK_IMAGE_ASPECT_COLOR_BIT,SSX3_VK_DEPTH_NONE);if(s)return s;
 s=ssx3_vk_image_open(c,&d->depth,t->width,t->height,1,VK_FORMAT_D32_SFLOAT,
  VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT,VK_IMAGE_ASPECT_DEPTH_BIT,SSX3_VK_DEPTH_FLOAT32);if(s)return s;
 VkAttachmentDescription attachments[2]={
  {.format=VK_FORMAT_R8G8B8A8_UNORM,.samples=VK_SAMPLE_COUNT_1_BIT,.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR,.storeOp=VK_ATTACHMENT_STORE_OP_STORE,
   .stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE,.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED,.finalLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},
  {.format=VK_FORMAT_D32_SFLOAT,.samples=VK_SAMPLE_COUNT_1_BIT,.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR,.storeOp=VK_ATTACHMENT_STORE_OP_STORE,
   .stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE,.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED,.finalLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL}};
 VkAttachmentReference color={0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},depth={1,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
 VkSubpassDescription sub={.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS,.colorAttachmentCount=1,.pColorAttachments=&color,.pDepthStencilAttachment=&depth};
 VkPipelineStageFlags stages=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
 VkAccessFlags access=VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
 VkSubpassDependency dependencies[2]={
  {.srcSubpass=VK_SUBPASS_EXTERNAL,.dstSubpass=0,.srcStageMask=VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,.dstStageMask=stages,.dstAccessMask=access},
  {.srcSubpass=0,.dstSubpass=VK_SUBPASS_EXTERNAL,.srcStageMask=stages,.dstStageMask=VK_PIPELINE_STAGE_TRANSFER_BIT,
   .srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT}};
 VkRenderPassCreateInfo rp={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,.attachmentCount=2,.pAttachments=attachments,.subpassCount=1,.pSubpasses=&sub,.dependencyCount=2,.pDependencies=dependencies};
 VkRenderPass renderpass=VK_NULL_HANDLE;
 VkResult result=vkCreateRenderPass(c->device,&rp,NULL,&renderpass);
 if(result==VK_SUCCESS)d->renderpass=renderpass;
 s=native(c,result,"vkCreateRenderPass(draw)");if(s)return s;
 VkImageView views[]={d->color.view,d->depth.view};
 VkFramebufferCreateInfo fb={.sType=VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,.renderPass=d->renderpass,.attachmentCount=2,.pAttachments=views,.width=t->width,.height=t->height,.layers=1};
 VkFramebuffer framebuffer=VK_NULL_HANDLE;
 result=vkCreateFramebuffer(c->device,&fb,NULL,&framebuffer);
 if(result==VK_SUCCESS)d->framebuffer=framebuffer;
 return native(c,result,"vkCreateFramebuffer(draw)");
}
static enum ssx3_vk_status layouts_open(struct ssx3_vk_context *c,struct ssx3_vk_draw *d,uint32_t count) {
 VkDescriptorSetLayoutBinding binding={.binding=0,.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_FRAGMENT_BIT};
 VkDescriptorSetLayoutCreateInfo dl={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=1,.pBindings=&binding};
 VkDescriptorSetLayout descriptor_layout=VK_NULL_HANDLE;
 VkResult result=vkCreateDescriptorSetLayout(c->device,&dl,NULL,&descriptor_layout);
 if(result==VK_SUCCESS)d->descriptor_layout=descriptor_layout;
 enum ssx3_vk_status s=native(c,result,"vkCreateDescriptorSetLayout(draw)");if(s)return s;
 VkPushConstantRange push={.stageFlags=VK_SHADER_STAGE_FRAGMENT_BIT,.offset=0,.size=sizeof(float)};
 VkPipelineLayoutCreateInfo pl={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&d->descriptor_layout,.pushConstantRangeCount=1,.pPushConstantRanges=&push};
 VkPipelineLayout pipeline_layout=VK_NULL_HANDLE;
 result=vkCreatePipelineLayout(c->device,&pl,NULL,&pipeline_layout);
 if(result==VK_SUCCESS)d->pipeline_layout=pipeline_layout;
 s=native(c,result,"vkCreatePipelineLayout(draw)");if(s)return s;
 VkDescriptorPoolSize size={VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,count};
 VkDescriptorPoolCreateInfo pool={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=count,.poolSizeCount=1,.pPoolSizes=&size};
 VkDescriptorPool descriptor_pool=VK_NULL_HANDLE;
 result=vkCreateDescriptorPool(c->device,&pool,NULL,&descriptor_pool);
 if(result==VK_SUCCESS)d->descriptor_pool=descriptor_pool;
 return native(c,result,"vkCreateDescriptorPool(draw)");
}
static enum ssx3_vk_status pipeline_open(struct ssx3_vk_context *c,struct ssx3_vk_draw *d,
 struct draw_item *item,const struct ssx3_vk_draw_input *in,struct ssx3_vk_draw_facts *facts) {
 VkShaderModuleCreateInfo sm={.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,.codeSize=ssx3_vk_authored_draw_vert_spv_bytes,.pCode=ssx3_vk_authored_draw_vert_spv};
 VkShaderModule module=VK_NULL_HANDLE;
 VkResult result=vkCreateShaderModule(c->device,&sm,NULL,&module);
 if(result==VK_SUCCESS)item->vertex_module=module;
 enum ssx3_vk_status s=native(c,result,"vkCreateShaderModule(draw vertex)");if(s)return s;facts->vertex_module_created=1;
 sm.codeSize=in->texture_mode?ssx3_vk_authored_draw_lod_frag_spv_bytes:ssx3_vk_authored_draw_frag_spv_bytes;
 sm.pCode=in->texture_mode?ssx3_vk_authored_draw_lod_frag_spv:ssx3_vk_authored_draw_frag_spv;
 module=VK_NULL_HANDLE;result=vkCreateShaderModule(c->device,&sm,NULL,&module);
 if(result==VK_SUCCESS)item->fragment_module=module;
 s=native(c,result,"vkCreateShaderModule(draw fragment)");if(s)return s;facts->fragment_module_created=1;
 VkPipelineShaderStageCreateInfo stages[2]={
  {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_VERTEX_BIT,.module=item->vertex_module,.pName="main"},
  {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_FRAGMENT_BIT,.module=item->fragment_module,.pName="main"}};
 VkVertexInputBindingDescription binding={0,48,VK_VERTEX_INPUT_RATE_VERTEX};
 VkVertexInputAttributeDescription attrs[3]={{0,0,VK_FORMAT_R32G32B32A32_SFLOAT,0},{1,0,VK_FORMAT_R32G32B32A32_SFLOAT,16},{2,0,VK_FORMAT_R32G32B32A32_SFLOAT,32}};
 VkPipelineVertexInputStateCreateInfo vi={.sType=VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,.vertexBindingDescriptionCount=1,.pVertexBindingDescriptions=&binding,.vertexAttributeDescriptionCount=3,.pVertexAttributeDescriptions=attrs};
 VkPipelineInputAssemblyStateCreateInfo ia={.sType=VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
 VkPipelineViewportStateCreateInfo vp={.sType=VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,.viewportCount=1,.scissorCount=1};
 VkPipelineRasterizationStateCreateInfo rs={.sType=VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,.polygonMode=VK_POLYGON_MODE_FILL,.cullMode=VK_CULL_MODE_NONE,.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE,.lineWidth=1};
 VkPipelineMultisampleStateCreateInfo ms={.sType=VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT};
 VkPipelineDepthStencilStateCreateInfo ds={.sType=VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,.depthTestEnable=VK_TRUE,
  .depthWriteEnable=(in->flags&SSX3_VK_DRAW_NO_DEPTH_WRITE)?VK_FALSE:VK_TRUE,.depthCompareOp=VK_COMPARE_OP_LESS,.minDepthBounds=0,.maxDepthBounds=1};
 VkPipelineColorBlendAttachmentState blend={.blendEnable=(in->flags&SSX3_VK_DRAW_SOURCE_ALPHA)?VK_TRUE:VK_FALSE,
  .srcColorBlendFactor=VK_BLEND_FACTOR_SRC_ALPHA,.dstColorBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,.colorBlendOp=VK_BLEND_OP_ADD,
  .srcAlphaBlendFactor=VK_BLEND_FACTOR_ONE,.dstAlphaBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,.alphaBlendOp=VK_BLEND_OP_ADD,
  .colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT|VK_COLOR_COMPONENT_A_BIT};
 VkPipelineColorBlendStateCreateInfo cb={.sType=VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,.attachmentCount=1,.pAttachments=&blend};
 VkDynamicState states[]={VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR};
 VkPipelineDynamicStateCreateInfo dyn={.sType=VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,.dynamicStateCount=2,.pDynamicStates=states};
 VkGraphicsPipelineCreateInfo pi={.sType=VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,.stageCount=2,.pStages=stages,.pVertexInputState=&vi,.pInputAssemblyState=&ia,
  .pViewportState=&vp,.pRasterizationState=&rs,.pMultisampleState=&ms,.pDepthStencilState=&ds,.pColorBlendState=&cb,.pDynamicState=&dyn,
  .layout=d->pipeline_layout,.renderPass=d->renderpass,.subpass=0,.basePipelineIndex=-1};
 /* Pipeline creation is the explicit Vulkan exception: every returned
  * pipeline/null is cleanup-valid even when this call reports failure. */
 s=native(c,vkCreateGraphicsPipelines(c->device,VK_NULL_HANDLE,1,&pi,NULL,&item->pipeline),"vkCreateGraphicsPipelines(draw)");if(!s)facts->pipeline_created=1;return s;
}
static enum ssx3_vk_status item_open(struct ssx3_vk_context *c,struct ssx3_vk_draw *d,
 uint32_t index,const struct ssx3_vk_draw_input *in) {
 struct draw_item *item=&d->items[index];
 enum ssx3_vk_status s=ssx3_vk_buffer_open(c,&item->vertices,(VkDeviceSize)in->vertex_count*48,
  VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);if(s)return s;
 s=ssx3_vk_buffer_write(c,&item->vertices,0,in->vertices,(VkDeviceSize)in->vertex_count*48);if(s)return s;
 s=ssx3_vk_image_open(c,&item->texture,in->levels[0].width,in->levels[0].height,in->level_count,VK_FORMAT_R8G8B8A8_UNORM,
  VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT,SSX3_VK_DEPTH_NONE);if(s)return s;
 struct ssx3_vk_image_level levels[16];
 for(uint32_t i=0;i<in->level_count;i++)levels[i]=(struct ssx3_vk_image_level){in->levels[i].rgba,in->levels[i].width,in->levels[i].height,in->levels[i].bytes,in->levels[i].row_stride};
 s=ssx3_vk_image_upload_rgba(c,&d->transfer,&item->texture,in->level_count,levels);if(s)return s;
 s=ssx3_vk_transfer_close(c,&d->transfer);if(s)return s;
 VkSamplerCreateInfo sampler={.sType=VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,.magFilter=VK_FILTER_NEAREST,.minFilter=VK_FILTER_NEAREST,
  .mipmapMode=VK_SAMPLER_MIPMAP_MODE_NEAREST,.addressModeU=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.addressModeV=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
  .addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.minLod=0,.maxLod=(float)(in->level_count-1),.maxAnisotropy=1};
 VkSampler sampler_handle=VK_NULL_HANDLE;
 VkResult result=vkCreateSampler(c->device,&sampler,NULL,&sampler_handle);
 if(result==VK_SUCCESS)item->sampler=sampler_handle;
 s=native(c,result,"vkCreateSampler(draw)");if(s)return s;
 VkDescriptorSetAllocateInfo alloc={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=d->descriptor_pool,.descriptorSetCount=1,.pSetLayouts=&d->descriptor_layout};
 VkDescriptorSet descriptor=VK_NULL_HANDLE;
 result=vkAllocateDescriptorSets(c->device,&alloc,&descriptor);
 if(result==VK_SUCCESS)item->descriptor=descriptor;
 s=native(c,result,"vkAllocateDescriptorSets(draw)");if(s)return s;
 VkDescriptorImageInfo image={item->sampler,item->texture.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
 VkWriteDescriptorSet write={.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=item->descriptor,.dstBinding=0,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.pImageInfo=&image};
 vkUpdateDescriptorSets(c->device,1,&write,0,NULL);
 return pipeline_open(c,d,item,in,&d->output.facts[index]);
}
static enum ssx3_vk_status draw_execute(struct ssx3_vk_context *c,struct ssx3_vk_draw *d,
 const struct ssx3_vk_draw_target *t,uint32_t count,const struct ssx3_vk_draw_input *in) {
 /* Even an unsubmitted begin/reset failure belongs to this candidate and
  * must be explicitly discarded (or quarantined) before child teardown. */
 d->command_active=1;
 enum ssx3_vk_status s=ssx3_vk_command_begin(c);if(s)return s;
 VkBufferMemoryBarrier barriers[SSX3_VK_DRAW_MAX];
 for(uint32_t i=0;i<count;i++)barriers[i]=(VkBufferMemoryBarrier){.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,
  .srcAccessMask=VK_ACCESS_HOST_WRITE_BIT,.dstAccessMask=VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,
  .buffer=d->items[i].vertices.buffer,.offset=0,.size=VK_WHOLE_SIZE};
 vkCmdPipelineBarrier(c->command,VK_PIPELINE_STAGE_HOST_BIT,VK_PIPELINE_STAGE_VERTEX_INPUT_BIT,0,0,NULL,count,barriers,0,NULL);
 VkClearValue clear[2]={ {.color={{t->clear_rgba[0]/255.0f,t->clear_rgba[1]/255.0f,t->clear_rgba[2]/255.0f,t->clear_rgba[3]/255.0f}}}, {.depthStencil={(float)t->clear_depth,0}} };
 VkRenderPassBeginInfo rp={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,.renderPass=d->renderpass,.framebuffer=d->framebuffer,
  .renderArea={{0,0},{t->width,t->height}},.clearValueCount=2,.pClearValues=clear};
 vkCmdBeginRenderPass(c->command,&rp,VK_SUBPASS_CONTENTS_INLINE);
 for(uint32_t i=0;i<count;i++) {
  struct draw_item *item=&d->items[i];const struct ssx3_vk_draw_input *p=&in[i];
  VkViewport viewport={(float)p->viewport_x,(float)p->viewport_y,(float)p->viewport_width,(float)p->viewport_height,0,1};
  VkRect2D scissor={{0,0},{t->width,t->height}};VkDeviceSize offset=0;
  vkCmdBindPipeline(c->command,VK_PIPELINE_BIND_POINT_GRAPHICS,item->pipeline);
  vkCmdSetViewport(c->command,0,1,&viewport);vkCmdSetScissor(c->command,0,1,&scissor);
  vkCmdBindDescriptorSets(c->command,VK_PIPELINE_BIND_POINT_GRAPHICS,d->pipeline_layout,0,1,&item->descriptor,0,NULL);
  vkCmdBindVertexBuffers(c->command,0,1,&item->vertices.buffer,&offset);
  if(p->texture_mode)vkCmdPushConstants(c->command,d->pipeline_layout,VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(float),&p->texture_lod);
  vkCmdDraw(c->command,p->vertex_count,1,0,0);d->output.facts[i].recorded=1;
 }
 vkCmdEndRenderPass(c->command);
 uint64_t previous_attempt=c->attempted;
 s=ssx3_vk_command_submit(c,0,NULL,NULL,0,NULL);
 /* A returned submit loss may still own a real in-use command even when
  * the accepted submitted counter did not advance. Preserve that authority. */
 if(c->attempted!=previous_attempt)d->attempt=c->attempted;
 if(s) {
  if(c->command_state==SSX3_VK_POISONED) d->color.layout_known=d->depth.layout_known=0;
  return s;
 }
 d->command_submitted=1;d->submission=c->submitted;d->color.layout_known=d->depth.layout_known=0;
 for(uint32_t i=0;i<count;i++)d->output.facts[i].submitted=1;
 s=ssx3_vk_command_wait(c,SSX3_VK_WAIT_NS);if(s)return s;
 d->command_active=0;
 d->color.layout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;d->depth.layout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
 d->color.layout_known=d->depth.layout_known=1;
 for(uint32_t i=0;i<count;i++)d->output.facts[i].completed=1;
 s=ssx3_vk_images_readback(c,&d->transfer,&d->color,&d->depth,
  (void *)d->output.rgba,d->output.rgba_bytes,(void *)d->output.depth,d->output.depth_bytes);if(s)return s;
 s=ssx3_vk_transfer_close(c,&d->transfer);if(s)return s;
 for(size_t i=0;i<d->output.depth_bytes/sizeof(float);i++)if(!isfinite(d->output.depth[i])||d->output.depth[i]<0||d->output.depth[i]>1)
  return refuse(c,SSX3_VK_PIXELS,"draw depth readback","actual D32 readback must be finite in[0,1]");
 d->ready=1;return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_draw_render(struct ssx3_vk_context *c,struct ssx3_vk_draw **owner,
 const struct ssx3_vk_draw_target *t,uint32_t count,const struct ssx3_vk_draw_input *in,struct ssx3_vk_draw_diagnostic *diag) {
 if(diag)diag->draw=diag->element=UINT32_MAX;
 enum ssx3_vk_status s=context_check(c,1);if(s)return s;
 if(!owner||*owner)return SSX3_VK_ARGUMENT;
 memset(&c->error,0,sizeof c->error);
 s=inputs_valid(c,t,count,in,diag);if(s)return s;
 struct ssx3_vk_draw *d=calloc(1,sizeof *d);if(!d)return refuse(c,SSX3_VK_NOMEM,"draw candidate","candidate allocation failed");
 d->slot=owner;d->context=c;d->cookie=c->owner_cookie;*owner=d;
 d->output.width=t->width;d->output.height=t->height;d->output.draw_count=count;
 d->output.rgba_bytes=(size_t)t->width*t->height*4;d->output.depth_bytes=(size_t)t->width*t->height*sizeof(float);d->output.row_stride=(size_t)t->width*4;
 d->output.rgba=malloc(d->output.rgba_bytes);d->output.depth=malloc(d->output.depth_bytes);
 if(!d->output.rgba||!d->output.depth)return refuse(c,SSX3_VK_NOMEM,"draw readback storage","immutable RGBA/D32 copy allocation failed");
 s=ssx3_vk_child_open(c);if(s)return s;d->registered=1;
 s=target_open(c,d,t);if(s)return s;
 s=layouts_open(c,d,count);if(s)return s;
 for(uint32_t i=0;i<count;i++) {if(diag)diag->draw=i;s=item_open(c,d,i,&in[i]);if(s)return s;}
 if(diag)diag->draw=UINT32_MAX;
 return draw_execute(c,d,t,count,in);
}
enum ssx3_vk_status ssx3_vk_draw_output(struct ssx3_vk_context *c,struct ssx3_vk_draw *d,struct ssx3_vk_draw_output *out) {
 enum ssx3_vk_status s=context_check(c,0);if(s)return s;
 if(!valid_owner(c,d)||!out)return SSX3_VK_ARGUMENT;
 if(c->device_lost)return SSX3_VK_DEVICE_LOST;
 if(!d->ready)return SSX3_VK_NOT_READY;
 *out=d->output;return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_draw_close(struct ssx3_vk_context *c,struct ssx3_vk_draw **owner) {
 enum ssx3_vk_status s=context_check(c,0);if(s)return s;
 if(!owner||!valid_owner(c,*owner)||(*owner)->slot!=owner)return SSX3_VK_ARGUMENT;
 struct ssx3_vk_draw *d=*owner;struct ssx3_vk_error first=c->error;
 /* A different parent child must settle its own exact pending operation.
  * In particular, an old immutable draw cannot steal a resource attempt. */
 if(c->submission_in_use&&
    !(d->command_active&&d->attempt&&d->attempt==c->attempted)&&
    !(d->transfer.active&&d->transfer.attempt&&d->transfer.attempt==c->attempted)) {
  s=refuse(c,SSX3_VK_BUSY,"draw close attempt","another exact owner must retire the current core attempt");goto done;
 }
 /* Cached DEVICE_LOST is not completion. This helper performs the actual
  * finite wait for an in-use attempt, including submit-loss/submitted0.
  * SUCCESS/LOSS from that wait qualifies disposal only; no candidate output
  * or core completed counter is promoted by this cleanup continuation. */
 s=ssx3_vk_retire_for_cleanup(c);if(s)goto done;
 if(c->submission_in_use) {s=SSX3_VK_BUSY;goto done;}
 if(d->command_active) {
  if(c->command_state==SSX3_VK_PENDING) {
   if(!d->command_submitted||c->submitted!=d->submission)return SSX3_VK_BUSY;
   s=ssx3_vk_command_wait(c,SSX3_VK_WAIT_NS);if(s&&s!=SSX3_VK_DEVICE_LOST)goto done;
  } else if(c->command_state==SSX3_VK_POISONED&&!c->device_lost) {s=SSX3_VK_NATIVE;goto done;}
  if(!c->device_lost) {s=ssx3_vk_command_discard(c);if(s)goto done;}
  d->command_active=0;
 }
 s=ssx3_vk_transfer_close(c,&d->transfer);if(s)goto done;
 if((c->command_state!=SSX3_VK_IDLE&&!c->device_lost)) {s=SSX3_VK_BUSY;goto done;}
 /* All references are retired before any native child is destroyed. */
 if(d->framebuffer){vkDestroyFramebuffer(c->device,d->framebuffer,NULL);d->framebuffer=VK_NULL_HANDLE;}
 if(d->descriptor_pool){vkDestroyDescriptorPool(c->device,d->descriptor_pool,NULL);d->descriptor_pool=VK_NULL_HANDLE;}
 for(uint32_t i=d->output.draw_count;i>0;i--) {
  struct draw_item *p=&d->items[i-1];
  if(p->pipeline){vkDestroyPipeline(c->device,p->pipeline,NULL);p->pipeline=VK_NULL_HANDLE;}
  if(p->fragment_module){vkDestroyShaderModule(c->device,p->fragment_module,NULL);p->fragment_module=VK_NULL_HANDLE;}
  if(p->vertex_module){vkDestroyShaderModule(c->device,p->vertex_module,NULL);p->vertex_module=VK_NULL_HANDLE;}
  if(p->sampler){vkDestroySampler(c->device,p->sampler,NULL);p->sampler=VK_NULL_HANDLE;}
  s=ssx3_vk_image_close(c,&p->texture);if(s)goto done;
  s=ssx3_vk_buffer_close(c,&p->vertices);if(s)goto done;
 }
 if(d->pipeline_layout){vkDestroyPipelineLayout(c->device,d->pipeline_layout,NULL);d->pipeline_layout=VK_NULL_HANDLE;}
 if(d->descriptor_layout){vkDestroyDescriptorSetLayout(c->device,d->descriptor_layout,NULL);d->descriptor_layout=VK_NULL_HANDLE;}
 if(d->renderpass){vkDestroyRenderPass(c->device,d->renderpass,NULL);d->renderpass=VK_NULL_HANDLE;}
 s=ssx3_vk_image_close(c,&d->depth);if(s)goto done;
 s=ssx3_vk_image_close(c,&d->color);if(s)goto done;
 if(d->registered){s=ssx3_vk_child_close(c);if(s)goto done;d->registered=0;}
 free((void *)d->output.rgba);free((void *)d->output.depth);free(d);*owner=NULL;s=SSX3_VK_OK;
done:
 if(first.status!=SSX3_VK_OK)c->error=first;
 return s;
}
