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
 uint32_t presentation_mask,render_max_width,render_max_height,antialiasing_mask;
 uint32_t max_anisotropy,max_mip_bias_quarters;
};
struct ssx3_host_video_preferences;
struct ssx3_host_video_display_hint;
int ssx3_host_video_capabilities_query(struct ssx3_host_video_capabilities *);
int ssx3_host_video_capabilities_clone(struct ssx3_host_video_capabilities *,const struct ssx3_host_video_capabilities *);
int ssx3_host_video_capabilities_bind_display(struct ssx3_host_video_preferences *,const struct ssx3_host_video_capabilities *,size_t);
int ssx3_host_video_capabilities_resolve_display(const struct ssx3_host_video_capabilities *,const struct ssx3_host_video_display_hint *,size_t *);
int ssx3_host_video_capabilities_validate_request(const struct ssx3_host_video_capabilities *,struct ssx3_host_video_preferences *);
void ssx3_host_video_capabilities_clear(struct ssx3_host_video_capabilities *);
int ssx3_host_video_capabilities_windowed_extent(const struct ssx3_host_video_capabilities *,size_t,uint32_t,uint32_t);
#endif
