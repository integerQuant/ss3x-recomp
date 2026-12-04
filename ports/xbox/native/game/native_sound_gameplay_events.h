#ifndef SSX3_NATIVE_SOUND_GAMEPLAY_EVENTS_H
#define SSX3_NATIVE_SOUND_GAMEPLAY_EVENTS_H
#include <stdint.h>
#include "native_sound_cancel_outcome.h"
#include "native_sound_countdown_music.h"
#include "native_sound_player_finish.h"
struct ssx3_native_sound_context;struct ssx3_sound_clock_entry;
struct ssx3_player_manager;
struct ssx3_native_gameplay_state;
struct ssx3_sound_gameplay_events {
 struct ssx3_player_manager *manager;const void *event_owner;
 struct ssx3_sound_song_choice choice;
 struct ssx3_sound_finish_cue cue;
 struct ssx3_speech_reset_receipt event_reset,callback_reset;
 unsigned abort_stage,cancel_stage,event_pending,music_owned;
 struct ssx3_sound_cancel_outcome abort_out,cancel_out,speech_retire_out;
 unsigned stage,kind,callback_active,startup_phase,prepare_stage,prepare_loan,callback3_phase,callback3_retire_phase,callback3_group_reserved;
 struct ssx3_sound_clock_entry *callback3_entry;uint32_t callback3_language;
 int error,callback_error,prepare_error,event_cleanup_error;uint8_t speech_error,music_first,guard_53f0;
 int32_t course_5e38,prepare_target;
 struct ssx3_sound_song_choice prepare_choice;
 uint8_t enabled_5e34;
 uint8_t course_snapshot[23],snapshot_ready;
};
int ssx3_sound_gameplay_career_speech(struct ssx3_native_sound_context *,int *consumed);
int ssx3_sound_gameplay_prepare_course_abort(struct ssx3_native_sound_context *,int *);
int ssx3_sound_gameplay_prepare_course(struct ssx3_native_sound_context *,int32_t,int *);
int ssx3_sound_gameplay_events_suppress(struct ssx3_native_sound_context *,int *);
int ssx3_sound_gameplay_events_guard(struct ssx3_native_sound_context *,int *);
int ssx3_sound_gameplay_events_challenge_ready(struct ssx3_native_sound_context *,int *);
int ssx3_sound_gameplay_events_challenge_cancel(struct ssx3_native_sound_context *,int *);
int ssx3_sound_gameplay_scene11_timer(const struct ssx3_native_sound_context *,const struct ssx3_sound_clock_entry *);
int ssx3_sound_gameplay_scene11_announcement(struct ssx3_native_sound_context *,int,int *);
int ssx3_sound_gameplay_scene18_timer(const struct ssx3_native_sound_context *,const struct ssx3_sound_clock_entry *);
int ssx3_sound_gameplay_scene18_announcement(struct ssx3_native_sound_context *,int32_t,int *);
int ssx3_sound_gameplay_events_begin_tail(struct ssx3_native_sound_context *,int *);
int ssx3_sound_gameplay_events_snapshot(struct ssx3_native_sound_context *,struct ssx3_native_gameplay_state *);
void ssx3_sound_gameplay_events_initialize(struct ssx3_sound_gameplay_events *);
int ssx3_sound_gameplay_event(struct ssx3_native_sound_context *,int32_t,int *);
int ssx3_sound_gameplay_events_status(struct ssx3_native_sound_context *,int *);
int ssx3_sound_gameplay_events_abort(struct ssx3_native_sound_context *,int *);
int ssx3_sound_gameplay_events_cancel(struct ssx3_native_sound_context *,int *);
int ssx3_sound_gameplay_transition_clock_cancel(struct ssx3_native_sound_context *,int *);
int ssx3_sound_gameplay_transition_announcement(struct ssx3_native_sound_context *,int32_t,int *);
int ssx3_sound_gameplay_events_abort_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_gameplay_events_cancel_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_gameplay_prepare_course_abort_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_gameplay_event_continue(struct ssx3_native_sound_context *,int32_t,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_gameplay_event_owned_continue(struct ssx3_native_sound_context *,const void *,int32_t,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_gameplay_events_abort_owned_continue(struct ssx3_native_sound_context *,const void *,struct ssx3_sound_cancel_outcome *);
#endif
