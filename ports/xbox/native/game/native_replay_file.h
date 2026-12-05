#ifndef SSX3_NATIVE_REPLAY_FILE_H
#define SSX3_NATIVE_REPLAY_FILE_H
#include "native_sound_cancel_outcome.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_native_replay;struct ssx3_native_gameplay_state;struct ssx3_replay_file_capture;struct ssx3_replay_file_image;
struct ssx3_replay_file_header {int32_t humans,participants[2];uint32_t frames;};
int ssx3_native_replay_file_peek(const void *,size_t,struct ssx3_replay_file_header *);
int ssx3_native_replay_file_encode(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *,void **,size_t *);
int ssx3_native_replay_file_capture_close(struct ssx3_native_replay *,int *);
int ssx3_native_replay_file_publish(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *,const void *,size_t,int *);
int ssx3_native_replay_file_image_close(struct ssx3_native_replay *);
int ssx3_native_replay_file_capture_pending(const struct ssx3_native_replay *);
int ssx3_native_replay_file_publish_pending(const struct ssx3_native_replay *,int);
int ssx3_native_replay_file_playback(const struct ssx3_native_replay *);
int ssx3_native_replay_file_capture_close_continue(struct ssx3_native_replay *,struct ssx3_sound_cancel_outcome *);
#endif
