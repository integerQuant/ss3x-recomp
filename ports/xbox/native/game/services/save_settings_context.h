#ifndef SSX3_NATIVE_SAVE_SETTINGS_CONTEXT_H
#define SSX3_NATIVE_SAVE_SETTINGS_CONTEXT_H
#include <stdint.h>
struct ssx3_save_settings_context;
struct ssx3_native_first_state;
struct ssx3_ui_context;
struct ssx3_ui_context_ops;
/* 90EE0's actual settings-save context; the slot survives UI retirement. */
int ssx3_save_settings_context_construct(struct ssx3_save_settings_context **,
 struct ssx3_native_first_state *,int *native_error);
int ssx3_save_settings_context_construct_mode(struct ssx3_save_settings_context **,
 struct ssx3_native_first_state *,unsigned kind,uint8_t save_mode,uint8_t return_override,int *);
struct ssx3_ui_context *ssx3_save_settings_context_ui(struct ssx3_save_settings_context *);
const struct ssx3_ui_context_ops *ssx3_save_settings_context_operations(void);
int ssx3_save_settings_context_close(struct ssx3_save_settings_context **,int *native_error);
#endif
