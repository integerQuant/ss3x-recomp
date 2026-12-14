#ifndef SSX3_GPU_VULKAN_MSAA_BROADCAST_H
#define SSX3_GPU_VULKAN_MSAA_BROADCAST_H
#include "runtime/vulkan/images.h"
struct ssx3_vk_msaa_broadcast;
enum ssx3_vk_status ssx3_vk_msaa_broadcast_prepare(struct ssx3_vk_context *,struct ssx3_vk_msaa_broadcast **,struct ssx3_vk_image *);
enum ssx3_vk_status ssx3_vk_msaa_broadcast_record(struct ssx3_vk_msaa_broadcast *,VkImageLayout);
void ssx3_vk_msaa_broadcast_pending(struct ssx3_vk_msaa_broadcast *);
void ssx3_vk_msaa_broadcast_complete(struct ssx3_vk_msaa_broadcast *);
enum ssx3_vk_status ssx3_vk_msaa_broadcast_close(struct ssx3_vk_msaa_broadcast **);
#endif
