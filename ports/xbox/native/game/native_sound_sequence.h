#ifndef SSX3_NATIVE_SOUND_SEQUENCE_H
#define SSX3_NATIVE_SOUND_SEQUENCE_H
#include "native_sound_cancel_outcome.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_native_game_scheduler;
struct ssx3_native_sound_sequence_owner;
struct ssx3_native_sound_event;
struct ssx3_native_sequence_player;
struct ssx3_audio_channel_actor;
struct ssx3_audio_stream_registry;
struct ssx3_audio_tick_owner;
struct ssx3_high_stream_table;
struct ssx3_manual_stream_events;
struct ssx3_audio_event_request;
struct ssx3_native_file_result;
struct ssx3_scene_backing;
/* 18BC60 counts live players in the original four physical bank slots. */
int ssx3_native_sound_sequence_queued_program(const struct ssx3_native_sound_sequence_owner *,uint32_t,unsigned *);
unsigned ssx3_native_sound_sequence_player_count(const struct ssx3_native_sound_sequence_owner *,uint32_t mask);
/* 189650 installs a process-owned callback for retirement of an event
 * borrowed from outside the selected bank's arena. The event remains live
 * for the entire callback; the registration owner must outlive registration. */
typedef void (*ssx3_native_sound_borrower_retire)(void *,
 struct ssx3_native_sound_event *,int reason);
/* The other 189650 callback observes sample selection in 18DA00. */
typedef void (*ssx3_native_sound_sample_selected)(void *,uint32_t bank_mask,int16_t sample);
/* Original program command fields are meaningful game-script values. Native
 * programs own these decoded values; they never contain Xbox addresses. */
struct ssx3_native_sound_command {
 uint32_t targets,time,operation,argument;
};
struct ssx3_native_sound_program {
 uint32_t duration,metadata;size_t command_count;
 struct ssx3_native_sound_command *commands;
};
/* Actor-serialized process owner; scheduler and its clock outlive this owner. */
int ssx3_native_sound_sequence_open(struct ssx3_native_sound_sequence_owner **,
 struct ssx3_native_game_scheduler *,int32_t clock_frequency,int *native_error);
/* These are the actual process owners; all outlive the joined sequence. */
int ssx3_native_sound_sequence_bind(struct ssx3_native_sound_sequence_owner *,
 struct ssx3_audio_channel_actor *,struct ssx3_audio_stream_registry *,struct ssx3_audio_tick_owner *,
 struct ssx3_high_stream_table *,struct ssx3_manual_stream_events *);
/* 189670 publishes a real bank player then creates its direct or manual high
 * stream. The out slot is stable native owner storage until retirement; a
 * partial failure may still publish *out for real cleanup. */
int ssx3_native_sound_sequence_player_create(struct ssx3_native_sound_sequence_owner *,
 struct ssx3_native_sequence_player **,uint32_t mask,const char *path,int32_t priority,
 const struct ssx3_audio_event_request *,size_t tracks,unsigned chunks,void *workspace,size_t bytes,
 int32_t *game_result,int *native_error);
int ssx3_native_sound_sequence_player_close_continue(struct ssx3_native_sound_sequence_owner *,struct ssx3_native_sequence_player **,struct ssx3_native_file_result *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_sound_sequence_player_close(struct ssx3_native_sound_sequence_owner *,
 struct ssx3_native_sequence_player **,struct ssx3_native_file_result *,int *native_error);
/*103AF0's actual primary-stream fade, using189AC0 query semantics. */
int ssx3_native_sound_sequence_fade_primary_continue(struct ssx3_native_sound_sequence_owner *,uint32_t,float,struct ssx3_sound_cancel_outcome *);
int ssx3_native_sound_sequence_fade_primary(struct ssx3_native_sound_sequence_owner *,uint32_t mask,float seconds,int *native_error);
int ssx3_native_sound_sequence_primary_stream(struct ssx3_native_sound_sequence_owner *,int32_t *);
/* 102E40's consumed 18AB10 sample field. The real high-stream query still
 * refreshes invalidated timing under the shared actor lock. */
int ssx3_native_sound_sequence_primary_elapsed(struct ssx3_native_sound_sequence_owner *,int32_t *elapsed);
int ssx3_native_sound_sequence_primary_sample(struct ssx3_native_sound_sequence_owner *,int32_t *sample);
/* 18A810: update the real range-selection byte on every player in each
 * matching live bank; the mask selects banks, not individual players. */
int ssx3_native_sound_sequence_range_parameter(struct ssx3_native_sound_sequence_owner *,
 uint32_t mask,uint8_t value,int *native_error);
int ssx3_native_sound_sequence_primary_filter(struct ssx3_native_sound_sequence_owner *,int32_t cutoff,int32_t *cached,int *native_error);
int ssx3_native_sound_sequence_primary_volume(struct ssx3_native_sound_sequence_owner *,float volume,int *native_error);
int ssx3_native_sound_sequence_primary_pause(struct ssx3_native_sound_sequence_owner *,int pause,int *completed,int *native_error);
int ssx3_native_sound_sequence_set_factor(struct ssx3_native_sound_sequence_owner *,uint32_t mask,int8_t factor,int *native_error);
int ssx3_native_sound_sequence_pause_mask_attempt_continue(struct ssx3_native_sound_sequence_owner *,const void *,uint32_t,uint8_t,struct ssx3_sound_cancel_outcome *);
int ssx3_native_sound_sequence_pause_mask_attempt(struct ssx3_native_sound_sequence_owner *,const void *caller,uint32_t mask,uint8_t pause,int *completed,int *native_error);
int ssx3_native_sound_sequence_pause_mask_pending(struct ssx3_native_sound_sequence_owner *,const void *,int *pending);
int ssx3_native_sound_sequence_pause_mask_cancel_continue(struct ssx3_native_sound_sequence_owner *,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_sound_sequence_pause_mask_cancel(struct ssx3_native_sound_sequence_owner *,const void *caller,int *completed,int *native_error);
/* 189F60 -> 105770: select the real addressed player and publish a manual
 * bank mapping. completed records the real call before a late unlock error;
 * the signed game result is independent of native failure. */
int ssx3_native_sound_sequence_assign_manual(struct ssx3_native_sound_sequence_owner *,uint32_t mask,
 int32_t key,int32_t bank,int32_t *game_result,int *completed,int *native_error);
/* 189980 selects the first live physical player matching mask. On a partial
 * native retirement, retained holds that exact owner for subsequent close. */
int ssx3_native_sound_sequence_remove_mask_continue(struct ssx3_native_sound_sequence_owner *,uint32_t,struct ssx3_native_sequence_player **,struct ssx3_native_file_result *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_sound_sequence_remove_mask(struct ssx3_native_sound_sequence_owner *,uint32_t mask,
 struct ssx3_native_sequence_player **retained,struct ssx3_native_file_result *,int *completed,int *native_error);
/* 189D80 -> 105A90: bind a real backing to the first addressed direct player. */
int ssx3_native_sound_sequence_bind_memory(struct ssx3_native_sound_sequence_owner *,uint32_t mask,
 struct ssx3_scene_backing *,size_t offset,size_t size);
/* 1893E0 decodes an actual xDFP v4 bank. game_result is the original signed
 * category/negative result. Backing is copied and references resolved once. */
int ssx3_native_sound_sequence_load_bank(struct ssx3_native_sound_sequence_owner *,
 const void *bytes,size_t length,int32_t *game_result,int *native_error);
/* 18D350 applies all matching remap pairs in source order, feeding each
 * result into the next pair. The selected bank remains process-owned. */
int ssx3_native_sound_sequence_remap_sample(const struct ssx3_native_sound_sequence_owner *,
 uint32_t bank_mask,int32_t previous,int32_t desired,int32_t *result);
/* 18D500 positive-marker launch through the real direct or manual stream.
 * The caller retains the enclosing command snapshot and restores it on a
 * game failure. Remaining native control/error seams stay explicit. */
int ssx3_native_sound_sequence_launch_file(struct ssx3_native_sound_sequence_owner *,
 struct ssx3_native_sequence_player *,int32_t sample,int32_t *game_result,int *native_error);
/* 18A630 selects and queues native program instances. A native allocation or
 * ownership failure is separate from the original game-result value. */
int ssx3_native_sound_sequence_event(struct ssx3_native_sound_sequence_owner *,
 uint32_t mask,uint32_t event,int32_t *game_result,int *native_error);
void ssx3_native_sound_sequence_set_callbacks(struct ssx3_native_sound_sequence_owner *,
 ssx3_native_sound_sample_selected,ssx3_native_sound_borrower_retire,void *);
/* Run the source actor's queue pass with its already sampled time. Completed
 * commands advance. Native failures and command progress are separate results. */
int ssx3_native_sound_sequence_retire_ready(struct ssx3_native_sound_sequence_owner *,
 unsigned bank_index,uint32_t actor_time_ms,unsigned *advanced,int *native_error);
/* Refuses to discard actual queued program owners. Real drain/retirement and
 * bank unload must run before this process owner is destroyed. */
int ssx3_native_sound_sequence_close(struct ssx3_native_sound_sequence_owner **,int *native_error);
#endif
