#ifndef SSX3_HOST_VIDEO_ASPECT_H
#define SSX3_HOST_VIDEO_ASPECT_H
#include <stdint.h>
enum ssx3_host_video_aspect {SSX3_HOST_VIDEO_ASPECT_4_3,SSX3_HOST_VIDEO_ASPECT_16_10,SSX3_HOST_VIDEO_ASPECT_16_9,SSX3_HOST_VIDEO_ASPECT_COUNT};
static inline enum ssx3_host_video_aspect ssx3_host_video_aspect_extent(uint32_t w,uint32_t h)
{
 if(w&&h){if((uint64_t)w*3u==(uint64_t)h*4u)return SSX3_HOST_VIDEO_ASPECT_4_3;
  if((uint64_t)w*10u==(uint64_t)h*16u)return SSX3_HOST_VIDEO_ASPECT_16_10;
  if((uint64_t)w*9u==(uint64_t)h*16u)return SSX3_HOST_VIDEO_ASPECT_16_9;}
 return SSX3_HOST_VIDEO_ASPECT_COUNT;
}
#endif
