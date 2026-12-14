#ifndef SSX3_GPU_VULKAN_PRESENT_DRAW_H
#define SSX3_GPU_VULKAN_PRESENT_DRAW_H
#include "runtime/vulkan/images.h"
struct ssx3_vk_present_draw;
enum ssx3_vk_status ssx3_vk_present_draw_open(struct ssx3_vk_present_draw **,struct ssx3_vk_context *,uint32_t,uint32_t);
enum ssx3_vk_status ssx3_vk_present_draw_record(struct ssx3_vk_present_draw *,VkCommandBuffer,struct ssx3_vk_image *,VkImage,VkImageLayout,const uint32_t[4],unsigned,unsigned,const unsigned char *,unsigned);
struct ssx3_vk_image *ssx3_vk_present_draw_source(struct ssx3_vk_present_draw *);
void ssx3_vk_present_draw_commit(struct ssx3_vk_present_draw *);
enum ssx3_vk_status ssx3_vk_present_draw_capture_record(struct ssx3_vk_present_draw *,VkCommandBuffer);
enum ssx3_vk_status ssx3_vk_present_draw_capture_read(struct ssx3_vk_present_draw *,void *,size_t);
enum ssx3_vk_status ssx3_vk_present_draw_close(struct ssx3_vk_present_draw **);
#endif
