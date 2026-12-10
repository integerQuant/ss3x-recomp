#ifndef SSX3_HOST_VIDEO_PREFERENCES_H
#define SSX3_HOST_VIDEO_PREFERENCES_H
#include <stdint.h>
struct ssx3_host_video_preferences {uint32_t version,width,height;};
void ssx3_host_video_preferences_defaults(struct ssx3_host_video_preferences *);
int ssx3_host_video_preferences_validate(const struct ssx3_host_video_preferences *);
int ssx3_host_video_preferences_load(struct ssx3_host_video_preferences *,unsigned *loaded);
int ssx3_host_video_preferences_save(const struct ssx3_host_video_preferences *,unsigned *committed);
#endif
