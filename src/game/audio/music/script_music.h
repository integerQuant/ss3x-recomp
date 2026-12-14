#ifndef SSX3_NATIVE_SOUND_SCRIPT_MUSIC_H
#define SSX3_NATIVE_SOUND_SCRIPT_MUSIC_H
#include "audio/music/countdown_music.h"
#include "audio/process/sound_cancel_outcome.h"
struct ssx3_native_sound_context;struct ssx3_sound_clock_entry;
struct ssx3_sound_chartune {
 unsigned stage,method;int error,valid;int32_t saved,selection;uint8_t active,deferred;
 unsigned cleanup_stage,stop_started,leave_pending,music_owned,music_pending;struct ssx3_sound_cancel_outcome cleanup,leave_out;
};
struct ssx3_sound_transition_music {
 struct ssx3_sound_song_choice choice;unsigned stage,cleanup_stage,stop_started,music_owned,music_pending,pending;int error,cleanup_error;
 struct ssx3_sound_cancel_outcome cleanup;
};
struct ssx3_sound_script_music {
 struct ssx3_sound_song_choice choice;
 unsigned phase,consuming,consuming_stage,consuming_program,reset_requested;int error;int32_t consuming_code;
 unsigned cleanup_stage,music_owned,music_pending;int consuming_error;struct ssx3_sound_cancel_outcome cleanup;
 int32_t pending_code; /* Source +5E30; protected by the real audio actor. */
};
/* 10F078 pulses21..25: selection, current-sequence fade, real clock entry. */
int ssx3_sound_script_music_scene11_timer(const struct ssx3_native_sound_context *,const struct ssx3_sound_clock_entry *);
int ssx3_sound_script_music_scene18_timer(const struct ssx3_native_sound_context *,const struct ssx3_sound_clock_entry *);
int ssx3_sound_script_music_pulse(struct ssx3_native_sound_context *,int32_t pulse);
/* 10E030, called only at its actual place after113130 in10BEB0. */
int ssx3_sound_gameplay_pending_music_update(struct ssx3_native_sound_context *,int *completed);
int ssx3_sound_gameplay_pending_music_abort_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_gameplay_pending_music_abort(struct ssx3_native_sound_context *,int *completed);
/* Successful admission retains the real recursive audio actor. The caller
 * releases it after its synchronous context operation. FF810's cross-actor
 * shared-context domain remains unsupported at these new joins. */
int ssx3_sound_source_context_enter(struct ssx3_native_sound_context *);
int ssx3_sound_challenge_cancel_music_clock(struct ssx3_native_sound_context *,int *done);
int ssx3_sound_script_music_schedule(struct ssx3_native_sound_context *,int32_t,int32_t,int,int *);
int ssx3_sound_chartune_start(struct ssx3_native_sound_context *,int *);
int ssx3_sound_chartune_enter(struct ssx3_native_sound_context *,int *);
int ssx3_sound_chartune_leave(struct ssx3_native_sound_context *,int *);
int ssx3_sound_chartune_leave_pending(const struct ssx3_native_sound_context *);
int ssx3_sound_chartune_abort_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_chartune_abort(struct ssx3_native_sound_context *,int *);
int ssx3_sound_gameplay_transition_music(struct ssx3_native_sound_context *,int *);
int ssx3_sound_gameplay_transition_music_abort_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_gameplay_transition_music_abort(struct ssx3_native_sound_context *,int *);
int ssx3_sound_chartune_leave_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
#endif
