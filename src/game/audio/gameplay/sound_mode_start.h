#ifndef SSX3_NATIVE_SOUND_MODE_START_H
#define SSX3_NATIVE_SOUND_MODE_START_H
#include "services/process/runtime_cancel.h"
#include "physics/sound/player_finish.h"
struct ssx3_native_sound_context;
struct ssx3_player_manager;
struct ssx3_sound_mode_start {
 struct ssx3_player_manager *manager;
 struct ssx3_sound_finish_cue cue;
 unsigned stage,loan,speech_error,music_owned,music_pending,pending;
 int error,cleanup_error;struct ssx3_runtime_cancel cancel;
};
int ssx3_sound_mode_start(struct ssx3_native_sound_context *,struct ssx3_sound_mode_start *,int *);
int ssx3_sound_mode_start_abort(struct ssx3_native_sound_context *,struct ssx3_sound_mode_start *,int *);
int ssx3_sound_mode_start_abort_continue(struct ssx3_native_sound_context *,struct ssx3_sound_mode_start *,struct ssx3_sound_cancel_outcome *);
#endif
