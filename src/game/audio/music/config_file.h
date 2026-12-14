#ifndef SSX3_NATIVE_MUSIC_CONFIG_FILE_H
#define SSX3_NATIVE_MUSIC_CONFIG_FILE_H
#include "audio/process/sound_cancel_outcome.h"
#include "services/io/scene_sync_io.h"
#include <stddef.h>
struct ssx3_native_music_config_file {
 struct ssx3_native_file_channel *channel;
 struct ssx3_native_file *file;
 struct ssx3_native_file_result result;
 char *bytes;
 size_t length;
 int priority;unsigned closing;struct ssx3_sound_cancel_outcome close_out;
};
/* 101E60 / 201C00. The real file, byte allocation and failure remain owned
 * until close; the caller passes the current real 307A40 priority. */
int ssx3_native_music_config_file_open(struct ssx3_native_music_config_file *,struct ssx3_native_file_channel *,const int *live_priority);
/* Retire parser bytes at the source point; a failed CLOSE remains owned. */
void ssx3_native_music_config_file_release_bytes(struct ssx3_native_music_config_file *);
int ssx3_native_music_config_file_close_continue(struct ssx3_native_music_config_file *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_music_config_file_close(struct ssx3_native_music_config_file *);
#endif
