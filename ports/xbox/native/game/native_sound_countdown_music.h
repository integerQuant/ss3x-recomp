#ifndef SSX3_NATIVE_SOUND_COUNTDOWN_MUSIC_H
#define SSX3_NATIVE_SOUND_COUNTDOWN_MUSIC_H
#include <stdint.h>
#include "native_sound_cancel_outcome.h"
struct ssx3_player_manager;
struct ssx3_sound_sequence;
struct ssx3_sound_countdown_music {
 unsigned stage,remaining,frame_active,executing,startup,named_peak,requested_program,ambient;int error;int32_t previous_song,frame_depth,selection;int8_t level;
 struct ssx3_player_manager *manager;struct ssx3_sound_sequence *constructing;const void *caller;
 unsigned stop_started,abort_stage,pending;struct ssx3_sound_cancel_outcome cancel;
};
struct ssx3_native_sound_context;
int ssx3_sound_countdown_music_owned_continue(struct ssx3_native_sound_context *,unsigned,int32_t,unsigned,const void *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_countdown_music_pending(const struct ssx3_native_sound_context *,unsigned,int32_t,unsigned);
/* 10DE50 ends after selection; it does not load or replace a sequence. */
struct ssx3_sound_song_choice {
 unsigned stage,remaining;int32_t previous;int error;
};
int ssx3_sound_gameplay_choose_song(struct ssx3_native_sound_context *,struct ssx3_sound_song_choice *,int *completed);
/* 10DE50 -> 10DBA0(0,0,-1,0) -> 104650 after the accepted 1145B0(1)
 * cue. Resumable actual Sound/Manager/sequence ownership; completed is Source
 * completion, while an error retains the real prefix for abort. */
int ssx3_sound_countdown_music_one(struct ssx3_native_sound_context *,int *completed);
int ssx3_sound_countdown_music_one_owned_continue(struct ssx3_native_sound_context *,const void *,int *,struct ssx3_sound_cancel_outcome *);
/* 10C110: same genuine 10DE50/10DBA0 body, selection36 and no pause. */
int ssx3_sound_gameplay_start_music(struct ssx3_native_sound_context *,int32_t selection,int *completed);
int ssx3_sound_gameplay_load_current_music(struct ssx3_native_sound_context *,int32_t selection,int *completed);
int ssx3_sound_gameplay_load_ambient(struct ssx3_native_sound_context *,unsigned,int *completed);
int ssx3_sound_gameplay_load_peak(struct ssx3_native_sound_context *,unsigned,int *completed);
int ssx3_sound_gameplay_load_peak_owned_continue(struct ssx3_native_sound_context *,unsigned,const void *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_gameplay_load_program_owned_continue(struct ssx3_native_sound_context *,unsigned,int32_t,const void *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_countdown_music_one_owned_abort_continue(struct ssx3_native_sound_context *,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_gameplay_load_program(struct ssx3_native_sound_context *,unsigned,int32_t,int *completed);
int ssx3_sound_countdown_music_one_abort_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_countdown_music_one_abort(struct ssx3_native_sound_context *,int *completed);
int ssx3_sound_gameplay_load_chartune(struct ssx3_native_sound_context *,int32_t,int *);
#endif
