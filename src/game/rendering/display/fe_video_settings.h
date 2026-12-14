#ifndef SSX3_NATIVE_FE_VIDEO_SETTINGS_H
#define SSX3_NATIVE_FE_VIDEO_SETTINGS_H
#include <stdint.h>
struct ssx3_fe_main_menu;
struct ssx3_ui_context;
struct ssx3_ui_text;
int ssx3_fe_video_settings_help(struct ssx3_ui_text *,const char *,float);
int ssx3_fe_video_settings_open(struct ssx3_fe_main_menu *,int *);
int ssx3_fe_video_settings_is_context(const struct ssx3_ui_context *);
int ssx3_fe_video_settings_prepare_retire(struct ssx3_ui_context *);
const uint16_t *ssx3_fe_video_settings_label(void);
#endif
