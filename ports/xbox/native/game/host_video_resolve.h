#ifndef SSX3_HOST_VIDEO_RESOLVE_H
#define SSX3_HOST_VIDEO_RESOLVE_H
#include <stddef.h>
#include <stdint.h>
int ssx3_host_video_resolve_rgba(const unsigned char *,size_t,uint32_t,uint32_t,unsigned,
 unsigned char *,size_t,uint32_t,uint32_t,const uint32_t[4]);
int ssx3_host_video_resolve_linear_rgba(const unsigned char *,size_t,uint32_t,uint32_t,unsigned,
 unsigned char *,size_t,uint32_t,uint32_t,const uint32_t[4]);
#endif
