#ifndef SSX3_NATIVE_REPLAY_TIMED_SEEK_H
#define SSX3_NATIVE_REPLAY_TIMED_SEEK_H
#include "audio/process/sound_cancel_outcome.h"
#include <stdint.h>
struct ssx3_native_gameplay_state;
struct ssx3_native_sound_context;
struct ssx3_renderer;
struct ssx3_replay_frame;
struct ssx3_replay_timed_state;
struct ssx3_replay_timed_seek;
struct ssx3_native_replay;
int ssx3_replay_timed_return_capture(struct ssx3_native_gameplay_state *);
int ssx3_replay_timed_return_close(struct ssx3_native_replay *);
int ssx3_replay_timed_return_continue(struct ssx3_replay_timed_seek **,struct ssx3_native_gameplay_state *,
 struct ssx3_renderer *,struct ssx3_native_sound_context *,int *);
int ssx3_replay_timed_seek_pending(const struct ssx3_replay_timed_seek *);
int ssx3_replay_timed_seek_owns(const struct ssx3_native_gameplay_state *,const struct ssx3_replay_frame *);
int ssx3_replay_timed_seek_start(struct ssx3_replay_timed_seek **,struct ssx3_native_gameplay_state *,
 struct ssx3_replay_frame *,struct ssx3_renderer *,struct ssx3_native_sound_context *,uint64_t);
int ssx3_replay_timed_seek_continue(struct ssx3_replay_timed_seek *,int *);
int ssx3_replay_timed_seek_error(const struct ssx3_replay_timed_seek *);
int ssx3_replay_timed_seek_accept(struct ssx3_replay_timed_seek **,struct ssx3_replay_timed_state **);
int ssx3_replay_timed_seek_abort_continue(struct ssx3_replay_timed_seek **,struct ssx3_sound_cancel_outcome *);
#endif
