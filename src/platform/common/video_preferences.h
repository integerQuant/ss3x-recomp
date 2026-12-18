#ifndef SSX3_HOST_VIDEO_PREFERENCES_H
#define SSX3_HOST_VIDEO_PREFERENCES_H
#include "platform/common/video_limits.h"
#include "platform/common/video_presentation.h"
#include "platform/common/render_limits.h"
#include "platform/common/video_aspect.h"
#include "platform/common/video_quality.h"
#include <stdint.h>
enum ssx3_host_video_mode_kind {SSX3_HOST_VIDEO_WINDOWED,SSX3_HOST_VIDEO_BORDERLESS,SSX3_HOST_VIDEO_FULLSCREEN};
struct ssx3_host_video_display_hint {
 uint64_t name_hash;
 char name[256];
 int32_t x,y;
 uint32_t width,height,ordinal;
};
struct ssx3_host_video_preferences {
 uint32_t version,width,height;
 enum ssx3_host_video_mode_kind mode;
 enum ssx3_host_video_presentation presentation;
 enum ssx3_host_video_aspect aspect;
 uint32_t refresh,format,render_width,render_height;
 uint32_t physics_hz,frame_limit;
 struct ssx3_host_video_quality quality;
 struct ssx3_host_video_display_hint display;
 int32_t window_x,window_y;
 uint32_t window_width,window_height,window_positioned;
};
void ssx3_host_video_preferences_defaults(struct ssx3_host_video_preferences *);
enum { SSX3_FRAME_LIMIT_COUNT=7, SSX3_FRAME_LIMIT_MAX=240 };
extern const uint32_t ssx3_host_video_frame_limits[SSX3_FRAME_LIMIT_COUNT];
int ssx3_host_video_frame_limit_valid(uint32_t);
int ssx3_host_video_uncapped(uint32_t);
int ssx3_host_video_preferences_validate(const struct ssx3_host_video_preferences *);
int ssx3_host_video_render_extent(const struct ssx3_host_video_preferences *,uint32_t *,uint32_t *);
int ssx3_host_video_preferences_equal(const struct ssx3_host_video_preferences *,const struct ssx3_host_video_preferences *);
void ssx3_host_video_preferences_defaults_geometry(struct ssx3_host_video_preferences *,uint32_t,uint32_t);
int ssx3_host_video_preferences_load(struct ssx3_host_video_preferences *,unsigned *loaded);
int ssx3_host_video_preferences_save(const struct ssx3_host_video_preferences *,unsigned *committed);
#endif
