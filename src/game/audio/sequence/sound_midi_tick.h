#ifndef SSX3_NATIVE_SOUND_MIDI_TICK_H
#define SSX3_NATIVE_SOUND_MIDI_TICK_H
#include "audio/process/event.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_audio_tick_owner;
struct ssx3_sound_device;
struct ssx3_world_crowd_config;
struct ssx3_world_crowd_cue;
struct ssx3_sound_group_monitor_binding;
struct ssx3_sound_midi_recipe;
struct ssx3_sound_midi_channel {int32_t handle;int8_t player,channel,note,pressed;};
struct ssx3_sound_midi_lane {uint8_t program,volume,pitch;uint16_t pan;};
struct ssx3_sound_midi_player {
 int32_t handle;uint8_t state,delay,repeat,loop_valid;
 struct ssx3_world_crowd_config *source;
 const struct ssx3_world_crowd_cue *cue;
 size_t cursor,loop_start;
 uint32_t clock,processed;
 unsigned pause_cursor,pause_pending;
 uint16_t tempo,base_pan,pitch_scale;
 int16_t bank,drum_bank;
 int32_t volume_q16,volume_step,volume_target;
 struct ssx3_sound_midi_lane lanes[16];
};
/* Real process-owned MIDI players and physical note channels. */
struct ssx3_sound_midi_tick {
 struct ssx3_audio_tick_owner *ticks;
 struct ssx3_sound_device *device;
 struct ssx3_sound_midi_channel channels[24];
 struct ssx3_sound_midi_player players[16];
 uint32_t *generation,*channel_cursor;
 size_t monitor_references;
 unsigned initialized,registered,retired,closing;
 struct ssx3_sound_cancel_outcome close_out;
};
int ssx3_sound_midi_tick_construct(struct ssx3_sound_midi_tick *,struct ssx3_audio_tick_owner *);
int ssx3_sound_midi_tick_bind(struct ssx3_sound_midi_tick *,struct ssx3_sound_device *,uint32_t *generation,uint32_t *channel_cursor);
int ssx3_sound_midi_monitor_binding(struct ssx3_sound_midi_tick *,struct ssx3_sound_group_monitor_binding *);
int ssx3_sound_midi_recipe_capture(const struct ssx3_sound_group_monitor_binding *,int32_t,struct ssx3_sound_midi_recipe *);
int ssx3_sound_midi_recipe_release(const struct ssx3_sound_group_monitor_binding *,struct ssx3_sound_midi_recipe *);
int ssx3_sound_midi_recipe_start(const struct ssx3_sound_group_monitor_binding *,const struct ssx3_sound_midi_recipe *,const struct ssx3_audio_event_request *,int32_t *,int *);
int ssx3_sound_midi_tick_close(struct ssx3_sound_midi_tick *);
/* 18F190: actual retained cue and bank; native failures and game decline are separate. */
int ssx3_sound_midi_start(struct ssx3_sound_midi_tick *,struct ssx3_world_crowd_config *,const struct ssx3_world_crowd_cue *,int16_t bank,int16_t drum_bank,const struct ssx3_audio_event_request *,int32_t *game_result);
int ssx3_sound_midi_tick_close_continue(struct ssx3_sound_midi_tick *,struct ssx3_sound_cancel_outcome *);
#endif
