#include "runtime/vulkan/antialias.h"
#include "gpu_vulkan_shaders.h"
#include "runtime/third_party/smaa/AreaTex.h"
#include "runtime/third_party/smaa/SearchTex.h"
#include <pthread.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

struct ssx3_vk_antialias {
 struct ssx3_vk_antialias **slot;
 struct ssx3_vk_context *core;
 struct ssx3_vk_image *source;
 struct ssx3_vk_image raw,edge,weight,output,area,search;
 struct ssx3_vk_buffer lut;
 VkRenderPass pass;
 VkFramebuffer framebuffer[3];
 VkDescriptorSetLayout descriptors;
 VkDescriptorPool pool;
 VkDescriptorSet sets[3];
 VkSampler sampler;
 VkPipelineLayout layout;
 VkShaderModule vertex,fragment[3];
 VkPipeline pipeline[3];
 VkImageLayout old_layout;
 uint32_t x,y,width,height;
 unsigned mode,direct,registered,recording,submitted,finished,lut_initialized,lut_recorded;
 uint64_t attempt;
};

static int owner(struct ssx3_vk_antialias *a)
{return a&&a->slot&&*a->slot==a&&a->core&&a->core->original_self==a->core&&pthread_equal(a->core->creator,pthread_self());}
static enum ssx3_vk_status native(struct ssx3_vk_context *c,VkResult r,const char *where)
{return r==VK_SUCCESS?SSX3_VK_OK:ssx3_vk_native_error(c,r,where,NULL);}
#define VK_DO(c,call,name) do{VkResult result=(call);if(result!=VK_SUCCESS)return native((c),result,(name));}while(0)

enum ssx3_vk_status ssx3_vk_antialias_capabilities(struct ssx3_vk_context *c,uint32_t *out)
{
 if(!c||c->original_self!=c||!c->device||!c->physical||!out)return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 if(c->device_lost)return SSX3_VK_DEVICE_LOST;
 if(c->closing)return SSX3_VK_BUSY;
 VkFormatProperties p;vkGetPhysicalDeviceFormatProperties(c->physical,VK_FORMAT_R8G8B8A8_UNORM,&p);
 VkFormatFeatureFlags req=VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT|VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT|VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT|VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT|VK_FORMAT_FEATURE_TRANSFER_SRC_BIT|VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
 uint32_t mask=0;
 if((p.optimalTilingFeatures&req)==req){
  VkImageFormatProperties limits;VkResult v=vkGetPhysicalDeviceImageFormatProperties(c->physical,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_TYPE_2D,VK_IMAGE_TILING_OPTIMAL,VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT,0,&limits);
  if(v==VK_SUCCESS&&(limits.sampleCounts&VK_SAMPLE_COUNT_1_BIT)){mask=1u<<SSX3_VK_AA_FXAA;if(limits.maxExtent.width>=AREATEX_WIDTH&&limits.maxExtent.height>=AREATEX_HEIGHT)mask|=1u<<SSX3_VK_AA_SMAA;}
  else if(v!=VK_SUCCESS&&v!=VK_ERROR_FORMAT_NOT_SUPPORTED)return native(c,v,"aa image capabilities");
 }
 *out=mask;return SSX3_VK_OK;
}
static enum ssx3_vk_status image_open(struct ssx3_vk_antialias *a,struct ssx3_vk_image *i,uint32_t w,uint32_t h)
{return ssx3_vk_image_open(a->core,i,w,h,1,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT,VK_IMAGE_ASPECT_COLOR_BIT,SSX3_VK_DEPTH_NONE);}
static enum ssx3_vk_status make_objects(struct ssx3_vk_antialias *a)
{
 struct ssx3_vk_context *c=a->core;enum ssx3_vk_status s;
 if(!a->direct){s=image_open(a,&a->raw,a->width,a->height);if(s)return s;}
 s=image_open(a,&a->output,a->width,a->height);if(s)return s;
 if(a->mode==SSX3_VK_AA_SMAA){s=image_open(a,&a->edge,a->width,a->height);if(s)return s;s=image_open(a,&a->weight,a->width,a->height);if(s)return s;s=image_open(a,&a->area,AREATEX_WIDTH,AREATEX_HEIGHT);if(s)return s;s=image_open(a,&a->search,SEARCHTEX_WIDTH,SEARCHTEX_HEIGHT);if(s)return s;
  size_t area=(size_t)AREATEX_WIDTH*AREATEX_HEIGHT,search=(size_t)SEARCHTEX_WIDTH*SEARCHTEX_HEIGHT,n=(area+search)*4;
  unsigned char *v=malloc(n);if(!v)return SSX3_VK_NOMEM;
  for(size_t i=0;i<area;i++){v[4*i]=areaTexBytes[2*i];v[4*i+1]=areaTexBytes[2*i+1];v[4*i+2]=0;v[4*i+3]=255;}
  for(size_t i=0;i<search;i++){v[4*(area+i)]=searchTexBytes[i];v[4*(area+i)+1]=0;v[4*(area+i)+2]=0;v[4*(area+i)+3]=255;}
  s=ssx3_vk_buffer_open(c,&a->lut,n,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);if(!s)s=ssx3_vk_buffer_write(c,&a->lut,0,v,n);free(v);if(s)return s;
 }
 VkAttachmentDescription att={.format=VK_FORMAT_R8G8B8A8_UNORM,.samples=VK_SAMPLE_COUNT_1_BIT,.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR,.storeOp=VK_ATTACHMENT_STORE_OP_STORE,.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE,.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED,.finalLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
 VkAttachmentReference color={0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};VkSubpassDescription sub={.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS,.colorAttachmentCount=1,.pColorAttachments=&color};
 VkSubpassDependency deps[2]={{.srcSubpass=VK_SUBPASS_EXTERNAL,.dstSubpass=0,.srcStageMask=VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,.dstStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,.srcAccessMask=VK_ACCESS_SHADER_READ_BIT,.dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT},{.srcSubpass=0,.dstSubpass=VK_SUBPASS_EXTERNAL,.srcStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,.dstStageMask=VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT|VK_PIPELINE_STAGE_TRANSFER_BIT,.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,.dstAccessMask=VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_TRANSFER_READ_BIT}};
 VkRenderPassCreateInfo rp={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,.attachmentCount=1,.pAttachments=&att,.subpassCount=1,.pSubpasses=&sub,.dependencyCount=2,.pDependencies=deps};VK_DO(c,vkCreateRenderPass(c->device,&rp,NULL,&a->pass),"aa renderpass");
 struct ssx3_vk_image *targets[3]={a->mode==SSX3_VK_AA_SMAA?&a->edge:&a->output,&a->weight,&a->output};unsigned passes=a->mode==SSX3_VK_AA_SMAA?3:1;
 for(unsigned i=0;i<passes;i++){VkFramebufferCreateInfo f={.sType=VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,.renderPass=a->pass,.attachmentCount=1,.pAttachments=&targets[i]->view,.width=a->width,.height=a->height,.layers=1};VK_DO(c,vkCreateFramebuffer(c->device,&f,NULL,&a->framebuffer[i]),"aa framebuffer");}
 VkDescriptorSetLayoutBinding binding[3];for(unsigned i=0;i<3;i++)binding[i]=(VkDescriptorSetLayoutBinding){.binding=i,.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_FRAGMENT_BIT};
 VkDescriptorSetLayoutCreateInfo d={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=3,.pBindings=binding};VK_DO(c,vkCreateDescriptorSetLayout(c->device,&d,NULL,&a->descriptors),"aa descriptors");
 VkDescriptorPoolSize size={VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,passes*3};VkDescriptorPoolCreateInfo pool={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=passes,.poolSizeCount=1,.pPoolSizes=&size};VK_DO(c,vkCreateDescriptorPool(c->device,&pool,NULL,&a->pool),"aa descriptor pool");
 VkDescriptorSetLayout layouts[3]={a->descriptors,a->descriptors,a->descriptors};VkDescriptorSetAllocateInfo alloc={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=a->pool,.descriptorSetCount=passes,.pSetLayouts=layouts};VK_DO(c,vkAllocateDescriptorSets(c->device,&alloc,a->sets),"aa descriptor sets");
 VkSamplerCreateInfo sampler={.sType=VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,.magFilter=VK_FILTER_LINEAR,.minFilter=VK_FILTER_LINEAR,.mipmapMode=VK_SAMPLER_MIPMAP_MODE_NEAREST,.addressModeU=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.addressModeV=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.maxLod=0};VK_DO(c,vkCreateSampler(c->device,&sampler,NULL,&a->sampler),"aa sampler");
 VkPushConstantRange push={.stageFlags=VK_SHADER_STAGE_FRAGMENT_BIT,.size=16};VkPipelineLayoutCreateInfo pl={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&a->descriptors,.pushConstantRangeCount=1,.pPushConstantRanges=&push};VK_DO(c,vkCreatePipelineLayout(c->device,&pl,NULL,&a->layout),"aa layout");
 VkShaderModuleCreateInfo sm={.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,.codeSize=sizeof ssx3_vk_native_present_vert_spv,.pCode=ssx3_vk_native_present_vert_spv};VK_DO(c,vkCreateShaderModule(c->device,&sm,NULL,&a->vertex),"aa vertex");
 const uint32_t *codes[3];size_t sizes[3];
 if(a->mode==SSX3_VK_AA_FXAA){codes[0]=ssx3_vk_aa_fxaa_frag_spv;sizes[0]=sizeof ssx3_vk_aa_fxaa_frag_spv;}
 else{codes[0]=ssx3_vk_aa_smaa_edge_frag_spv;sizes[0]=sizeof ssx3_vk_aa_smaa_edge_frag_spv;codes[1]=ssx3_vk_aa_smaa_weights_frag_spv;sizes[1]=sizeof ssx3_vk_aa_smaa_weights_frag_spv;codes[2]=ssx3_vk_aa_smaa_blend_frag_spv;sizes[2]=sizeof ssx3_vk_aa_smaa_blend_frag_spv;}
 for(unsigned i=0;i<passes;i++){
  sm.codeSize=sizes[i];sm.pCode=codes[i];VK_DO(c,vkCreateShaderModule(c->device,&sm,NULL,&a->fragment[i]),"aa fragment");
  VkPipelineShaderStageCreateInfo stages[2]={{.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_VERTEX_BIT,.module=a->vertex,.pName="main"},{.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_FRAGMENT_BIT,.module=a->fragment[i],.pName="main"}};
  VkPipelineVertexInputStateCreateInfo vi={.sType=VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};VkPipelineInputAssemblyStateCreateInfo ia={.sType=VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
  VkViewport vp={0,0,(float)a->width,(float)a->height,0,1};VkRect2D sc={{0,0},{a->width,a->height}};VkPipelineViewportStateCreateInfo vs={.sType=VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,.viewportCount=1,.pViewports=&vp,.scissorCount=1,.pScissors=&sc};
  VkPipelineRasterizationStateCreateInfo rs={.sType=VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,.polygonMode=VK_POLYGON_MODE_FILL,.cullMode=VK_CULL_MODE_NONE,.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE,.lineWidth=1};VkPipelineMultisampleStateCreateInfo ms={.sType=VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT};
  VkPipelineColorBlendAttachmentState ca={.colorWriteMask=15};VkPipelineColorBlendStateCreateInfo cb={.sType=VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,.attachmentCount=1,.pAttachments=&ca};VkGraphicsPipelineCreateInfo pi={.sType=VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,.stageCount=2,.pStages=stages,.pVertexInputState=&vi,.pInputAssemblyState=&ia,.pViewportState=&vs,.pRasterizationState=&rs,.pMultisampleState=&ms,.pColorBlendState=&cb,.layout=a->layout,.renderPass=a->pass};
  VK_DO(c,vkCreateGraphicsPipelines(c->device,VK_NULL_HANDLE,1,&pi,NULL,&a->pipeline[i]),"aa pipeline");
 }
 return SSX3_VK_OK;
}
static void barrier(VkCommandBuffer cmd,VkImage image,VkImageLayout old,VkImageLayout next,VkPipelineStageFlags src,VkPipelineStageFlags dst,VkAccessFlags reads,VkAccessFlags writes)
{
 VkImageMemoryBarrier b={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.srcAccessMask=reads,.dstAccessMask=writes,.oldLayout=old,.newLayout=next,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.image=image,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
 vkCmdPipelineBarrier(cmd,src,dst,0,0,NULL,0,NULL,1,&b);
}
static void lut_copy(struct ssx3_vk_antialias *a,struct ssx3_vk_image *image,VkDeviceSize offset)
{
 VkCommandBuffer cmd=a->core->command;
 barrier(cmd,image->image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,VK_ACCESS_TRANSFER_WRITE_BIT);
 VkBufferImageCopy copy={.bufferOffset=offset,.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={image->width,image->height,1}};
 vkCmdCopyBufferToImage(cmd,a->lut.buffer,image->image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
 barrier(cmd,image->image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT);
}
static void bind_inputs(struct ssx3_vk_antialias *a,struct ssx3_vk_image *input)
{
 struct ssx3_vk_image *inputs[3][3]={{input,input,input},{&a->edge,&a->area,&a->search},{input,&a->weight,input}};
 unsigned passes=a->mode==SSX3_VK_AA_SMAA?3:1;
 VkDescriptorImageInfo infos[9];VkWriteDescriptorSet writes[9];
 for(unsigned i=0;i<passes;i++)for(unsigned j=0;j<3;j++){
  unsigned n=3*i+j;
  infos[n]=(VkDescriptorImageInfo){a->sampler,inputs[i][j]->view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
  writes[n]=(VkWriteDescriptorSet){.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=a->sets[i],.dstBinding=j,
   .descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.pImageInfo=&infos[n]};
 }
 vkUpdateDescriptorSets(a->core->device,3*passes,writes,0,NULL);
}
enum ssx3_vk_status ssx3_vk_antialias_begin(struct ssx3_vk_context *c,struct ssx3_vk_antialias **slot,struct ssx3_vk_image *source,enum ssx3_vk_antialias_mode mode,const uint32_t viewport[4])
{
 if(source&&source->samples!=VK_SAMPLE_COUNT_1_BIT)return SSX3_VK_ARGUMENT;
 if(!c||c->original_self!=c||!c->device||!c->physical||!slot||!source||source->original_self!=source||source->owner!=c||source->owner_cookie!=c->owner_cookie||source->aspect!=VK_IMAGE_ASPECT_COLOR_BIT||!source->registered||!source->image||!source->view||!source->memory||!source->layout_known||source->layout==VK_IMAGE_LAYOUT_UNDEFINED||source->format!=VK_FORMAT_R8G8B8A8_UNORM||source->levels!=1||!(source->usage&VK_IMAGE_USAGE_TRANSFER_SRC_BIT)||!(source->usage&VK_IMAGE_USAGE_TRANSFER_DST_BIT)||!viewport||!viewport[2]||!viewport[3]||viewport[0]>source->width||viewport[1]>source->height||viewport[2]>source->width-viewport[0]||viewport[3]>source->height-viewport[1]||(mode!=SSX3_VK_AA_FXAA&&mode!=SSX3_VK_AA_SMAA))return SSX3_VK_ARGUMENT;
 if(!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 if(c->device_lost)return SSX3_VK_DEVICE_LOST;
 if(c->closing||c->submission_in_use||c->command_state!=SSX3_VK_IDLE)return SSX3_VK_BUSY;
 const VkPhysicalDeviceLimits *limits=&c->properties.limits;
 if(viewport[0]>INT32_MAX||viewport[1]>INT32_MAX||viewport[2]>INT32_MAX||viewport[3]>INT32_MAX||
    viewport[2]>limits->maxImageDimension2D||viewport[3]>limits->maxImageDimension2D||
    viewport[2]>limits->maxFramebufferWidth||viewport[3]>limits->maxFramebufferHeight||
    viewport[2]>limits->maxViewportDimensions[0]||viewport[3]>limits->maxViewportDimensions[1]||
    limits->viewportBoundsRange[0]>0.0f||(double)viewport[2]>(double)limits->viewportBoundsRange[1]||
    (double)viewport[3]>(double)limits->viewportBoundsRange[1])return SSX3_VK_LIMIT;
 unsigned direct=(source->usage&VK_IMAGE_USAGE_SAMPLED_BIT)&&viewport[2]==source->width&&viewport[3]==source->height;
 enum ssx3_vk_status s;struct ssx3_vk_antialias *a=*slot;
 if(a){
  if(!owner(a)||a->core!=c||!a->finished||a->submitted||a->recording||a->attempt)return SSX3_VK_BUSY;
  if(a->direct!=direct||a->mode!=(unsigned)mode||a->width!=viewport[2]||a->height!=viewport[3]){s=ssx3_vk_antialias_close(slot);if(s)return s;a=NULL;}
 }
 if(!a){
  uint32_t mask=0;s=ssx3_vk_antialias_capabilities(c,&mask);if(s)return s;if(!(mask&(1u<<mode)))return SSX3_VK_PROFILE;
  s=ssx3_vk_child_open(c);if(s)return s;
  a=calloc(1,sizeof *a);if(!a){ssx3_vk_child_close(c);return SSX3_VK_NOMEM;}
  a->slot=slot;*slot=a;a->core=c;a->registered=1;a->direct=direct;a->mode=mode;a->width=viewport[2];a->height=viewport[3];
  s=make_objects(a);if(s)return s;
 }
 bind_inputs(a,direct?source:&a->raw);
 a->source=source;a->old_layout=source->layout;a->x=viewport[0];a->y=viewport[1];
 s=ssx3_vk_command_begin(c);if(s){a->source=NULL;return s;}a->finished=0;a->recording=1;
 VkCommandBuffer cmd=c->command;
 VkImageLayout read_layout=direct?VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
 VkPipelineStageFlags read_stage=direct?VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT:VK_PIPELINE_STAGE_TRANSFER_BIT;
 VkAccessFlags read_access=direct?VK_ACCESS_SHADER_READ_BIT:VK_ACCESS_TRANSFER_READ_BIT;
 barrier(cmd,source->image,a->old_layout,read_layout,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,read_stage,VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT,read_access);
 VkImageCopy copy={.srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.srcOffset={(int32_t)a->x,(int32_t)a->y,0},.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.extent={a->width,a->height,1}};
 if(!direct){
  barrier(cmd,a->raw.image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,VK_ACCESS_TRANSFER_WRITE_BIT);
  vkCmdCopyImage(cmd,source->image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,a->raw.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
  barrier(cmd,a->raw.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT);
 }
 a->lut_recorded=mode==SSX3_VK_AA_SMAA&&!a->lut_initialized;
 if(a->lut_recorded){VkBufferMemoryBarrier b={.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_HOST_WRITE_BIT,.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.buffer=a->lut.buffer,.size=VK_WHOLE_SIZE};vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_HOST_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,1,&b,0,NULL);lut_copy(a,&a->area,0);lut_copy(a,&a->search,(VkDeviceSize)AREATEX_WIDTH*AREATEX_HEIGHT*4);}
 unsigned passes=mode==SSX3_VK_AA_SMAA?3:1;float metrics[4]={1.0f/(float)a->width,1.0f/(float)a->height,(float)a->width,(float)a->height};VkClearValue clear={0};
 for(unsigned i=0;i<passes;i++){VkRenderPassBeginInfo begin={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,.renderPass=a->pass,.framebuffer=a->framebuffer[i],.renderArea={{0,0},{a->width,a->height}},.clearValueCount=1,.pClearValues=&clear};vkCmdBeginRenderPass(cmd,&begin,VK_SUBPASS_CONTENTS_INLINE);vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,a->pipeline[i]);vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,a->layout,0,1,&a->sets[i],0,NULL);vkCmdPushConstants(cmd,a->layout,VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof metrics,metrics);vkCmdDraw(cmd,3,1,0,0);vkCmdEndRenderPass(cmd);}
 barrier(cmd,a->output.image,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT);
 barrier(cmd,source->image,read_layout,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,read_stage,VK_PIPELINE_STAGE_TRANSFER_BIT,read_access,VK_ACCESS_TRANSFER_WRITE_BIT);
 copy.srcOffset=(VkOffset3D){0,0,0};copy.dstOffset=(VkOffset3D){(int32_t)a->x,(int32_t)a->y,0};vkCmdCopyImage(cmd,a->output.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,source->image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
 barrier(cmd,source->image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,a->old_layout,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT);
 uint64_t before=c->attempted;s=ssx3_vk_command_submit(c,0,NULL,NULL,0,NULL);if(c->attempted!=before){a->attempt=c->attempted;if(c->submission_in_use)source->layout_known=0;}a->recording=c->command_state==SSX3_VK_RECORDING||c->command_state==SSX3_VK_EXECUTABLE;
 if(s)return s;a->submitted=1;a->recording=0;return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_antialias_finish(struct ssx3_vk_antialias *a,uint64_t timeout)
{
 if(!owner(a))return SSX3_VK_ARGUMENT;
 if(a->finished)return SSX3_VK_OK;
 if(!a->submitted||!a->source||a->attempt!=a->core->attempted)return SSX3_VK_ARGUMENT;
 enum ssx3_vk_status s=ssx3_vk_command_wait(a->core,timeout);if(s)return s;
 a->source->layout=a->old_layout;a->source->layout_known=1;a->source=NULL;
 if(a->lut_recorded){a->lut_initialized=1;a->lut_recorded=0;}
 a->finished=1;a->submitted=0;a->attempt=0;return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_antialias_close(struct ssx3_vk_antialias **slot)
{
 if(!slot||!*slot)return SSX3_VK_ARGUMENT;struct ssx3_vk_antialias *a=*slot;if(!owner(a))return SSX3_VK_ARGUMENT;
 struct ssx3_vk_context *c=a->core;
 if(c->submission_in_use&&(!a->attempt||a->attempt!=c->attempted))return SSX3_VK_BUSY;
 if(!a->submitted&&!a->recording&&!a->attempt&&!c->device_lost&&c->command_state!=SSX3_VK_IDLE)return SSX3_VK_BUSY;
 if(a->submitted||a->recording||a->attempt){enum ssx3_vk_status s=ssx3_vk_retire_for_cleanup(c);if(s)return s;a->submitted=a->recording=0;a->attempt=0;}
 for(unsigned i=0;i<3;i++){if(a->pipeline[i])vkDestroyPipeline(c->device,a->pipeline[i],NULL);if(a->fragment[i])vkDestroyShaderModule(c->device,a->fragment[i],NULL);if(a->framebuffer[i])vkDestroyFramebuffer(c->device,a->framebuffer[i],NULL);a->pipeline[i]=VK_NULL_HANDLE;a->fragment[i]=VK_NULL_HANDLE;a->framebuffer[i]=VK_NULL_HANDLE;}
 if(a->vertex)vkDestroyShaderModule(c->device,a->vertex,NULL);if(a->layout)vkDestroyPipelineLayout(c->device,a->layout,NULL);if(a->sampler)vkDestroySampler(c->device,a->sampler,NULL);if(a->pool)vkDestroyDescriptorPool(c->device,a->pool,NULL);if(a->descriptors)vkDestroyDescriptorSetLayout(c->device,a->descriptors,NULL);if(a->pass)vkDestroyRenderPass(c->device,a->pass,NULL);
 a->vertex=VK_NULL_HANDLE;a->layout=VK_NULL_HANDLE;a->sampler=VK_NULL_HANDLE;a->pool=VK_NULL_HANDLE;a->descriptors=VK_NULL_HANDLE;a->pass=VK_NULL_HANDLE;
 enum ssx3_vk_status s=ssx3_vk_buffer_close(c,&a->lut);if(s)return s;
 struct ssx3_vk_image *images[]={&a->raw,&a->edge,&a->weight,&a->output,&a->area,&a->search};for(unsigned i=0;i<6;i++){s=ssx3_vk_image_close(c,images[i]);if(s)return s;}
 if(a->registered){s=ssx3_vk_child_close(c);if(s)return s;a->registered=0;}free(a);*slot=NULL;return SSX3_VK_OK;
}
