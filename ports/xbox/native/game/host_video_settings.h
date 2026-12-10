#ifndef SSX3_HOST_VIDEO_SETTINGS_H
#define SSX3_HOST_VIDEO_SETTINGS_H
#include "host_video_preferences.h"
#include <stdint.h>
struct ssx3_host_video_settings;
enum ssx3_host_video_phase {SSX3_HOST_VIDEO_IDLE,SSX3_HOST_VIDEO_APPLYING,
 SSX3_HOST_VIDEO_WAIT_PRESENT,SSX3_HOST_VIDEO_CONFIRM,SSX3_HOST_VIDEO_REVERTING,
 SSX3_HOST_VIDEO_SAVING,SSX3_HOST_VIDEO_CLOSING};
struct ssx3_host_video_observation {uint32_t width,height;uint64_t publication;
 unsigned minimized,closing,resize_pending,presented;};
struct ssx3_host_video_backend {
 int (*observe)(void *,struct ssx3_host_video_observation *);
 int (*resize)(void *,uint32_t,uint32_t,unsigned *restored);
 int (*cancel)(void *);
 void *context;
};
struct ssx3_host_video_snapshot {
 struct ssx3_host_video_preferences edited,applied,confirmed;
 enum ssx3_host_video_phase phase;uint64_t generation,remaining_ms;
 int operation_error,recovery_error,persistence_error;
 unsigned dirty,persistence_committed;
};
int ssx3_host_video_settings_create(struct ssx3_host_video_settings **,const struct ssx3_host_video_backend *);
int ssx3_host_video_settings_edit(struct ssx3_host_video_settings *,const struct ssx3_host_video_preferences *);
int ssx3_host_video_settings_apply(struct ssx3_host_video_settings *,uint64_t *generation);
int ssx3_host_video_settings_keep(struct ssx3_host_video_settings *,uint64_t generation);
int ssx3_host_video_settings_revert(struct ssx3_host_video_settings *,uint64_t generation);
int ssx3_host_video_settings_snapshot(struct ssx3_host_video_settings *,struct ssx3_host_video_snapshot *);
int ssx3_host_video_settings_pump(struct ssx3_host_video_settings *);
int ssx3_host_video_settings_stop(struct ssx3_host_video_settings *);
int ssx3_host_video_settings_destroy(struct ssx3_host_video_settings **);
#endif
