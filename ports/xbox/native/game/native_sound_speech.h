#ifndef SSX3_NATIVE_SOUND_SPEECH_H
#define SSX3_NATIVE_SOUND_SPEECH_H
#include "native_sound_cancel_outcome.h"
#include <stdint.h>
struct ssx3_sound_context;struct ssx3_sound_streams;struct ssx3_audio_stream_registry;
struct ssx3_native_file_channel;struct ssx3_speech_events;struct ssx3_speech_banks;
struct ssx3_sound_speech_voice;struct ssx3_native_music_voice_gain_snapshot;
struct ssx3_sound_stream;
struct ssx3_speech_reset_receipt {struct ssx3_sound_stream *stream;int error,cleanup_error;};
struct ssx3_sound_clock;struct ssx3_sound_clock_entry;
struct ssx3_sound_clock_callback_result;struct ssx3_sound_master_settings;
struct ssx3_sound_inherited;struct ssx3_game_services_owner;
struct ssx3_native_speech_entity;
struct ssx3_native_speech_completion;
struct ssx3_speech_play_request;
struct ssx3_sound_speech;
struct ssx3_native_sound_context;
struct ssx3_sound_speech_publication { struct ssx3_sound_speech *current; };
struct ssx3_sound_speech_mapping {
 int32_t active,remaining,voice,event;
 struct ssx3_native_speech_entity *entity;
 int32_t category,parameter;
 struct ssx3_native_speech_completion *completion;
};
struct ssx3_sound_speech {
 struct ssx3_sound_speech_publication *publication;
 struct ssx3_sound_speech_voice **voices;
 struct ssx3_sound_speech_voice *constructing_voice;
 struct ssx3_sound_clock *clock;
 struct ssx3_sound_master_settings *settings;
 const float *dj_monitor_seconds,*dj_monitor_target; /* process-owned mutable .data */
 struct ssx3_sound_inherited *inherited;
 struct ssx3_game_services_owner *services;
 struct ssx3_sound_speech_mapping timers[10];
 /* The pending 11A700 speech-action flags; constructor 10B940 clears
  * them. Indices follow 5388/89,5390..93,5398,53A0..A2,53A8,53B0/B1. */
 uint8_t pending_actions[13];
 int32_t pending_player;
 struct ssx3_native_sound_context *sound_owner; /* enclosing native lifetime */
 unsigned update_cursor,update_phase,update_in_progress,retirement_in_progress;
 unsigned play_cursor,play_in_progress,play_executing,update_executing,actor_lost;
 unsigned retire_active,retire_release,retire_cursor,update_aborting;
 struct ssx3_sound_cancel_outcome retire_out,update_cancel;
 struct ssx3_speech_reset_receipt reset_zero;
 struct ssx3_speech_reset_receipt *reset_owner;
 int32_t active_count,mode,selected;
 /* 10B940 +5378: live channel-11 gain for front-end DJ speech. */
 float frontend_dj_gain;
 int32_t classified_channel; /* 116250 publication, read by 116380. */
 char speech_path[17],english_path[18],french_path[17],german_path[17],spanish_path[18];
};
int ssx3_sound_speech_construct(struct ssx3_sound_speech *,struct ssx3_sound_speech_publication *);
int ssx3_sound_speech_construct_char(struct ssx3_sound_speech *,struct ssx3_sound_context *,struct ssx3_sound_streams *,struct ssx3_audio_stream_registry *,struct ssx3_native_file_channel *,const int *priority,struct ssx3_speech_events *,struct ssx3_speech_banks *,const uint32_t *live_selector,float *live_volume);
int ssx3_sound_speech_retire_voices(struct ssx3_sound_speech *);
int ssx3_sound_speech_retire_voices_attempt(struct ssx3_sound_speech *,int *timer_wait);
int ssx3_sound_speech_release_voices(struct ssx3_sound_speech *);
void ssx3_sound_speech_tick_timers(struct ssx3_sound_speech *);
/*106F60/106D40: missing voice declines; otherwise inspect the actual stream
 * and its playing first track, including the strict remaining <500ms test. */
int ssx3_sound_speech_voice_ready(struct ssx3_sound_speech *,unsigned,int *ready);
/*117A50/1179E0: query/interrupt only the actual first-track monitor whose
 * authored character subject matches. Missing playback is a real decline. */
int ssx3_sound_speech_first_category_gain(struct ssx3_sound_speech *,int32_t,struct ssx3_native_music_voice_gain_snapshot *);
int ssx3_sound_speech_character_active(struct ssx3_sound_speech *,int32_t character,int *);
int ssx3_sound_speech_interrupt_character(struct ssx3_sound_speech *,int32_t character,int *);
int ssx3_sound_speech_register_mapping(struct ssx3_sound_speech *,int32_t voice,int32_t event,
 struct ssx3_native_speech_entity *,int32_t category,int32_t parameter,
 struct ssx3_native_speech_completion *,uint8_t refresh);
int ssx3_sound_speech_register_mapping_attempt(struct ssx3_sound_speech *,int32_t voice,int32_t event,
 struct ssx3_native_speech_entity *,int32_t category,int32_t parameter,struct ssx3_native_speech_completion *,uint8_t refresh,int *accepted);
int ssx3_sound_speech_clear_mapping(struct ssx3_sound_speech *,int32_t voice,int32_t event,int *completed);
struct ssx3_sound_clock_callback_result ssx3_sound_speech_clock_started(void *,struct ssx3_sound_clock_entry *);
struct ssx3_sound_clock_callback_result ssx3_sound_speech_clock_waiting(void *,struct ssx3_sound_clock_entry *);
/* The 107010-initialized empty mapping branch of 108670/108270. */
int ssx3_sound_speech_play_initial(struct ssx3_sound_speech *,const struct ssx3_speech_play_request *,int32_t *game_result);
struct ssx3_speech_schedule;
int ssx3_sound_speech_play_from_update(struct ssx3_sound_speech *,const struct ssx3_speech_play_request *,int32_t *game_result);
int ssx3_sound_speech_update_initial(struct ssx3_sound_speech *,struct ssx3_speech_schedule *,struct ssx3_speech_banks *,const uint32_t *live_selection_flag);
/* 106FC0(0) and 107210(0), using the actual voice and speech scheduler. */
int ssx3_sound_speech_reset_voice_zero(struct ssx3_sound_speech *,int *completed);
int ssx3_sound_speech_reset_voice_zero_owned(struct ssx3_sound_speech *,struct ssx3_speech_reset_receipt *,int aborting,int *completed);
int ssx3_sound_speech_process_scene18_group_zero(struct ssx3_sound_speech *,struct ssx3_speech_schedule *,struct ssx3_speech_banks *,const uint32_t *,int32_t *);
int ssx3_sound_speech_scene18_pending(struct ssx3_sound_speech *,int *,int *);
int ssx3_sound_speech_process_group_zero(struct ssx3_sound_speech *,struct ssx3_speech_schedule *,struct ssx3_speech_banks *,const uint32_t *,int32_t *count);
int ssx3_sound_speech_abort_dispatch_continue(struct ssx3_sound_speech *,struct ssx3_speech_schedule *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_speech_abort_dispatch(struct ssx3_sound_speech *,struct ssx3_speech_schedule *);
int ssx3_sound_speech_abort_update(struct ssx3_sound_speech *,struct ssx3_speech_schedule *);
int ssx3_sound_speech_process_pending_group_zero(struct ssx3_sound_speech *,struct ssx3_speech_schedule *,struct ssx3_speech_banks *,const uint32_t *,int32_t *);
int ssx3_sound_speech_can_stop_source(const struct ssx3_sound_speech *);
int ssx3_sound_speech_abort_entity(struct ssx3_sound_speech *,struct ssx3_native_speech_entity *);
int ssx3_sound_speech_close(struct ssx3_sound_speech *);
int ssx3_sound_speech_retire_voices_continue(struct ssx3_sound_speech *,int *timer_wait,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_speech_release_voices_continue(struct ssx3_sound_speech *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_speech_close_continue(struct ssx3_sound_speech *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_speech_reset_voice_zero_continue(struct ssx3_sound_speech *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_speech_reset_voice_zero_owned_continue(struct ssx3_sound_speech *,struct ssx3_speech_reset_receipt *,int aborting,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_speech_abort_update_continue(struct ssx3_sound_speech *,struct ssx3_speech_schedule *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_speech_abort_entity_continue(struct ssx3_sound_speech *,struct ssx3_native_speech_entity *,struct ssx3_sound_cancel_outcome *);
#endif
