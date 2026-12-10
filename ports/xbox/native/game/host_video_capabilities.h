#ifndef SSX3_HOST_VIDEO_CAPABILITIES_H
#define SSX3_HOST_VIDEO_CAPABILITIES_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_host_video_mode {
 uint32_t format;
 int width,height,refresh;
};
struct ssx3_host_video_rect {
 int x,y,width,height;
};
struct ssx3_host_video_display {
 char *name;
 struct ssx3_host_video_rect bounds,usable;
 struct ssx3_host_video_mode desktop,current;
 struct ssx3_host_video_mode *modes;
 size_t mode_count;
};
struct ssx3_host_video_capabilities {
 struct ssx3_host_video_display *displays;
 size_t display_count;
};
int ssx3_host_video_capabilities_query(struct ssx3_host_video_capabilities *);
void ssx3_host_video_capabilities_clear(struct ssx3_host_video_capabilities *);
int ssx3_host_video_capabilities_windowed_extent(const struct ssx3_host_video_capabilities *,size_t,uint32_t,uint32_t);
#endif
