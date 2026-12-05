#ifndef SSX3_NATIVE_FRONTEND_SEQUENCE_H
#define SSX3_NATIVE_FRONTEND_SEQUENCE_H
#include "native_sound_cancel_outcome.h"
#include "native_audio_event.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_native_music_context;
struct ssx3_native_music_song;
struct ssx3_native_sound_sequence_owner;
struct ssx3_native_sequence_player;
struct ssx3_audio_channel_actor;
struct ssx3_native_game_scheduler;
struct ssx3_sound_inherited;
struct ssx3_game_random;
/* 105260 searches the live music table backwards with a case-sensitive name. */
int ssx3_frontend_sequence_find_song(const struct ssx3_native_music_context *,
 const char *name,size_t *index);
/* 104C90 owner. The song and the process player service are borrowed for its
 * entire lifetime; the workspaces are owned here and the music context owns
 * the in-flight file operation and buffer. */
struct ssx3_sound_sequence {
 struct ssx3_native_music_context *music;
 const struct ssx3_native_music_song *song;
 struct ssx3_native_sound_sequence_owner *players;
 struct ssx3_audio_channel_actor *actor;
 struct ssx3_native_game_scheduler *scheduler;
 struct ssx3_sound_inherited *inherited;
 struct ssx3_native_sequence_player *primary,*loop;
 struct ssx3_native_sequence_player *retiring;
 struct ssx3_audio_event_request event;
 unsigned char *primary_workspace,*loop_workspace;
 char archive_prefix[64];
 int32_t primary_result,loop_result,pending_selection,resource_index;
 int32_t transition_state,flag_48,flag_4c,last_value;
 int8_t level;int32_t last_filter;
 /*Actual context target remains borrowed until ordered sequence retirement.*/
 float *volume_control;
 uint8_t loaded,flag_50,flag_51,selection_blocked,synchronous;
 unsigned load_attempted,constructor_complete,bank_published,start_phase,flushing_selection,close_phase;
 unsigned primary_remove_done,loop_remove_done;
 unsigned loop_effect_phase,music_loop_loans,pause_operation_stage;
 uint8_t pause_operation_direction;int pause_operation_error;
 unsigned pause_cleanup_stage,closing;struct ssx3_sound_cancel_outcome pause_cancel,close_cancel;
 int start_error,loop_effect_error;
};
/* Source construction is deliberately separate from 105260 publication.
 * On failure *out retains every real partial owner for ordered cleanup. */
int ssx3_frontend_sequence_construct(struct ssx3_sound_sequence **out,
 struct ssx3_native_music_context *,const struct ssx3_native_music_song *,
 struct ssx3_native_sound_sequence_owner *,struct ssx3_audio_channel_actor *,
 struct ssx3_native_game_scheduler *,struct ssx3_sound_inherited *,const struct ssx3_audio_event_request *,
 int32_t resource_index,int8_t level,uint8_t synchronous,int *native_error);
/* 1038C0 readiness/start prefix. ready is false while the actual file is
 * pending. A native failure retains any bank/player already published. */
int ssx3_frontend_sequence_start(struct ssx3_sound_sequence *,
 int *ready,int *native_error);
/* 104A70 advances a requested loop-effect transition. A native failure
 * retains the live sequence. */
int ssx3_frontend_sequence_transition(struct ssx3_sound_sequence *,int *native_error);
/* 1049D0 runs after current-sequence publication. random is the real
 * 202C60 process RNG owner (37E15C), not the separate 202C70 stream. */
int ssx3_frontend_sequence_load_loop_effect(struct ssx3_sound_sequence *,struct ssx3_game_random *,int *native_error);
/* 102D30: queue one selection before loading, otherwise enqueue it against
 * the actual sequence bank. A forced selection bypasses the live block. */
int ssx3_frontend_sequence_select_attempt(struct ssx3_sound_sequence *,int32_t,
 uint8_t force,int32_t *game_result,int *completed,int *native_error);
int ssx3_frontend_sequence_select(struct ssx3_sound_sequence *,int32_t,
 uint8_t force,int32_t *game_result,int *native_error);
/*103AF0: real stream fade, followed by its own sequence flag store. */
int ssx3_frontend_sequence_fade_continue(struct ssx3_sound_sequence *,float,struct ssx3_sound_cancel_outcome *);
int ssx3_frontend_sequence_fade(struct ssx3_sound_sequence *,float seconds,int *native_error);
/*1037F0/103830: primary factor then the real loop-player pause traversal. */
int ssx3_frontend_sequence_pause(struct ssx3_sound_sequence *,uint8_t pause,int *native_error);
int ssx3_frontend_sequence_pause_abort_continue(struct ssx3_sound_sequence *,struct ssx3_sound_cancel_outcome *);
int ssx3_frontend_sequence_pause_abort(struct ssx3_sound_sequence *,int *completed,int *native_error);
/* 102CD0 resource retirement. 105150's earlier timer and effect operations
 * must already have run; native failures retain the real remaining owners. */
int ssx3_frontend_sequence_close_continue(struct ssx3_sound_sequence **,struct ssx3_sound_cancel_outcome *);
int ssx3_frontend_sequence_close(struct ssx3_sound_sequence **,int *native_error);
#endif
