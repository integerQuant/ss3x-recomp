#ifndef SSX3_NATIVE_GAME_MUSIC_H
#define SSX3_NATIVE_GAME_MUSIC_H
#include "native_sound_clock.h"
#include "native_sound_player_special.h"
#include "native_sound_cancel_outcome.h"
#include "native_loading_sound.h"
#include <stdint.h>
#include <stddef.h>
struct ssx3_native_sound_sequence_owner;
struct ssx3_sound_sequence;
struct ssx3_native_music_context;
struct ssx3_native_sound_context;
struct ssx3_renderer;
/* The high-level context owns5E44. Its actual embedded music context owns
 * the current sequence, playlist publication and enable byte. The distinct
 *5C4C sound mode remains in the shared master-settings owner. */
struct ssx3_native_game_audio {
 struct ssx3_native_music_context *music;
 struct ssx3_native_sound_context *owner;
 struct ssx3_renderer *source_renderer;
 uint32_t game_music_mode,pending_playlist;
 unsigned mode_pending;
 /* Independent 10E6B0 request, with its real published prefix retained. */
 unsigned ui_mode_phase;int32_t ui_mode_target;uint8_t ui_mode_secondary;
 int mode_error;
 uint8_t playlist_ui_flag;
 /* 10F100/10E590 real map-sound ownership; the gameplay producer of an
  * effect handle is not admitted by the frontend-only operation. */
 int32_t map_effect_handle;
 uint8_t map_pause_owned,map_pause_enter_started,map_pause_leave_started;
 unsigned map_enter_phase,map_leave_phase;
 uint8_t map_in_use,map_output_effect,map_pause_abort;
 const void *map_owner;
 int map_enter_error,map_leave_error;
 struct ssx3_native_loading_sound map_sound;
 /* Bound by the real timer producers before scheduling; the distinct
  * volume timer is deliberately not part of 105150 cancellation. */
 ssx3_sound_clock_callback effect_wait_timer,playlist_timer,effect_monitor_timer;
 struct ssx3_sound_player_special music_loop_launch;
 struct ssx3_sound_sequence *music_select_constructing;
 unsigned music_select_active,music_loop_stop_phase,music_loop_reset_started;
 unsigned stop_phase,stop_reset_started,stop_resume_phase,stop_timer_cursor,stop_abort_active,stop_pause_checked,stop_pending,loop_stop_pending;
 int stop_resume_error,stop_abort_error,stop_cleanup_error,loop_cleanup_error,stop_operation_error,loop_operation_error;
 int music_select_error,music_loop_start_error,stop_abort_operation_error;
 const void *stop_owner,*loop_stop_owner;
};
/* Queue the actual sound-program event against the native bank owner. Game
 * refusal is separate from native failure; caller retains the real owner. */
int ssx3_native_sound_sequence_event(struct ssx3_native_sound_sequence_owner *,uint32_t mask,
 uint32_t event,int32_t *game_result,int *native_error);
/* 10E2C0: initial mode 10 is published at the real 109D60 owner phase. */
int ssx3_native_game_audio_set_mode(struct ssx3_native_game_audio *,int32_t,int *native_error);
/* 103460: dispatch the authored preview selection through the live sequence.
 * completed records consumed admission even when a later unlock fails. */
/* 10E6B0 / 10E890, for the real gameplay-null frontend owner. */
int ssx3_native_game_audio_ui_mode(struct ssx3_native_game_audio *,int32_t,uint8_t,int *,int *);
int ssx3_native_game_audio_request_list(struct ssx3_native_game_audio *,uint64_t,int *);
int ssx3_native_game_audio_selection(struct ssx3_native_game_audio *,int32_t,int *,int *);
int ssx3_native_game_audio_preview(struct ssx3_native_game_audio *,size_t,int *,int *);
int ssx3_native_game_audio_submit_ui_event(struct ssx3_native_game_audio *,uint32_t,int *native_error);
int ssx3_native_game_audio_pause_cue(struct ssx3_native_game_audio *,int *native_error);
int ssx3_native_game_audio_select_named(struct ssx3_native_game_audio *,const char *,int32_t,uint8_t,int *);
int ssx3_native_game_audio_start_music_loop(struct ssx3_native_game_audio *,int *native_error);
int ssx3_native_game_audio_stop_music_loop_continue(struct ssx3_native_game_audio *,int *);
int ssx3_native_game_audio_stop_music_loop_owned_continue(struct ssx3_native_game_audio *,const void *,int *,int *);
int ssx3_native_game_audio_stop_music_loop_owned_outcome_continue(struct ssx3_native_game_audio *,const void *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_game_audio_stop_music_loop(struct ssx3_native_game_audio *,int *native_error);
int ssx3_native_game_audio_stop_music_continue(struct ssx3_native_game_audio *,int *);
int ssx3_native_game_audio_stop_music_owned_continue(struct ssx3_native_game_audio *,const void *,int *,int *);
int ssx3_native_game_audio_stop_music_owned_outcome_continue(struct ssx3_native_game_audio *,const void *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_game_audio_stop_music(struct ssx3_native_game_audio *,int *native_error);
int ssx3_native_game_audio_stop_music_abort(struct ssx3_native_game_audio *,int *consumed);
int ssx3_native_game_audio_stop_music_abort_continue(struct ssx3_native_game_audio *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_game_audio_stop_music_owned_abort_continue(struct ssx3_native_game_audio *,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_game_audio_map_enter_gameplay(struct ssx3_native_game_audio *,const void *owner,int *native_error);
int ssx3_native_game_audio_map_leave_gameplay(struct ssx3_native_game_audio *,const void *owner,int *native_error);
int ssx3_native_game_audio_map_retire_gameplay(struct ssx3_native_game_audio *,const void *owner,int *consumed,int *native_error);
int ssx3_native_game_audio_map_retire_gameplay_continue(struct ssx3_native_game_audio *,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_game_audio_map_enter(struct ssx3_native_game_audio *,int *native_error);
int ssx3_native_game_audio_map_leave(struct ssx3_native_game_audio *,int *native_error);
#endif
