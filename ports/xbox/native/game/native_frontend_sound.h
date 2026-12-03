#ifndef SSX3_NATIVE_FRONTEND_SOUND_H
#define SSX3_NATIVE_FRONTEND_SOUND_H
#include "native_ui_file.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_audio_banks_config;
struct ssx3_script_sound_registry;
struct ssx3_audio_voice_pool;
struct ssx3_audio_bank_notifications;
/* Actual FDBC0 slot-zero resource, including a failed file-close owner. */
struct ssx3_frontend_sound {
 struct ssx3_ui_file file;
 struct ssx3_native_file_channel *channel;
 struct ssx3_script_sound_registry *registry;
 struct ssx3_audio_voice_pool *pool;
 struct ssx3_audio_bank_notifications *notifications;
 char *name;
 int32_t bank_slot;
 size_t next_config_entry;
 unsigned published,loading;
};
int ssx3_frontend_sound_load(struct ssx3_frontend_sound *,const struct ssx3_audio_banks_config *,struct ssx3_native_file_channel *,struct ssx3_script_sound_registry *,struct ssx3_audio_voice_pool *,struct ssx3_audio_bank_notifications *,int priority);
int ssx3_frontend_sound_close(struct ssx3_frontend_sound *);
#endif
