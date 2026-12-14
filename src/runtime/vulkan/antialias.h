#ifndef SSX3_GPU_VULKAN_ANTIALIAS_H
#define SSX3_GPU_VULKAN_ANTIALIAS_H
#include "runtime/vulkan/images.h"
struct ssx3_vk_antialias;
enum ssx3_vk_antialias_mode { SSX3_VK_AA_FXAA=1, SSX3_VK_AA_SMAA=2 };
enum ssx3_vk_status ssx3_vk_antialias_capabilities(struct ssx3_vk_context *,uint32_t *);
enum ssx3_vk_status ssx3_vk_antialias_begin(struct ssx3_vk_context *,struct ssx3_vk_antialias **,struct ssx3_vk_image *,enum ssx3_vk_antialias_mode,const uint32_t [4]);
enum ssx3_vk_status ssx3_vk_antialias_finish(struct ssx3_vk_antialias *,uint64_t);
enum ssx3_vk_status ssx3_vk_antialias_close(struct ssx3_vk_antialias **);
#endif
