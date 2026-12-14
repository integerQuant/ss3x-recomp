#ifndef SSX3_NATIVE_FE_PROFILE_SCREEN_H
#define SSX3_NATIVE_FE_PROFILE_SCREEN_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_save_context_base;
struct ssx3_ui_object;
int ssx3_fe_profile_activate(struct ssx3_save_context_base *,int32_t mode,int *);
int ssx3_fe_profile_query(struct ssx3_save_context_base *,int32_t mode,uint32_t,uint32_t *,int *);
int ssx3_fe_profile_mode2_notice(struct ssx3_save_context_base *,struct ssx3_ui_object *,uint32_t,unsigned,int *);
int ssx3_fe_profile_status(struct ssx3_save_context_base *,int32_t mode,int *);
#endif
