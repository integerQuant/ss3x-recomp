#ifndef SSX3_NATIVE_MUSIC_CONTEXT_H
#define SSX3_NATIVE_MUSIC_CONTEXT_H
#include "native_music_config_file.h"
#include "native_music_song.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_native_music_entry {
 char section[11],title[100],artist[100],album[100];
 uint8_t categories[5];
 struct ssx3_native_music_song *song;
};
struct ssx3_native_async_file_load;
struct ssx3_sound_sequence;
struct ssx3_native_music_context {
 struct ssx3_native_music_config_file input;
 struct ssx3_native_file_channel *channel;
 struct ssx3_native_music_context **process_slot;
 const int *live_priority;
 unsigned char *sequence_buffer;
 struct ssx3_native_async_file_load *sequence_load;
 char *sequence_path;
 struct ssx3_native_file *sequence_file;
 struct ssx3_native_file_result sequence_result;
 size_t sequence_bytes;
 int sequence_priority;
 unsigned sequence_sync_completed;
 struct ssx3_sound_sequence *current_sequence;
 /*103CFC/10540C..105416 and103010: these are the real music-context
  * publications, shared by frontend and high-level sound callers. */
 uint8_t playlist_enabled;
 uint32_t active_playlist;
 char base_path[32];
 struct ssx3_native_music_entry entries[64];
 size_t count,owned_entries;
 uint32_t frontend_count;
 /*103CDE / 103CE4 initialize the actual frontend song count/current index. */
 int32_t current_song;
 uint64_t available;
 unsigned started;
 int native_error;
};
/* Zero-initialize the owner before opening. The actual process file channel
 * and live priority owner must outlive it. 103C10's music.inf-owned subset:
 * input and partially published entries are
 * retained on failure; the enclosing owner performs real close before reuse. */
int ssx3_native_music_context_open(struct ssx3_native_music_context *,struct ssx3_native_music_context **process_slot,struct ssx3_native_file_channel *,const int *live_priority);
int ssx3_native_music_context_close(struct ssx3_native_music_context *);
struct ssx3_audio_channel_actor;
int ssx3_native_music_context_beat_remaining(struct ssx3_native_music_context *,struct ssx3_audio_channel_actor *,uint8_t *,float *);
/* 103480: stop/join an earlier real load, then submit the async chunk chain
 * or execute one synchronous provider read into the same owned buffer. */
int ssx3_native_music_context_load_sequence(struct ssx3_native_music_context *,const char *path,uint8_t synchronous);
/* Joins and retires the actual prior async chain; failure keeps live owners. */
int ssx3_native_music_context_stop_load(struct ssx3_native_music_context *);
/* 1034F0: check the real async child without waiting. A false result is
 * pending unless native_error reports a retained native failure. */
int ssx3_native_music_context_sequence_ready(struct ssx3_native_music_context *,uint8_t synchronous);
/* Real completed backing loan for the 103520 consumer. The context and its
 * buffer remain live; no new load may overwrite it while the consumer uses it. */
int ssx3_native_music_context_sequence_data(struct ssx3_native_music_context *,const unsigned char **,size_t *);
#endif
