#ifndef SSX3_NATIVE_AUDIO_VOICE_POOL_H
#define SSX3_NATIVE_AUDIO_VOICE_POOL_H
#include "native_audio_bank_rate.h"
#include "native_audio_lowpass.h"
#include "native_audio_highpass.h"
#include "native_music_voice.h"
#include <stddef.h>
#include <stdint.h>
#include "native_audio_random.h"
#include "native_audio_gain_channel.h"
#include "native_audio_hardware_filter.h"
struct ssx3_audio_voice_group;
/* Live values written by the software mixer for a component. A component
 * enters this state only after its real mixer node has been published. */
struct ssx3_audio_software_component {
 float mono_gain,next_mono_gain,last_sample,bus_gain[6],previous_bus_gain[6],pan_gain[6];
 /* Admitted 192FD0 tables and their actual component lifetime. */
 struct ssx3_audio_gain_channel gain_channel;
 uint8_t gain_channel_ready;
 struct ssx3_audio_lowpass *lowpass;
 struct ssx3_audio_highpass *highpass;
 struct ssx3_audio_hardware_filter *hardware_filter;
 float samples[512],scratch[2052];
 uint8_t active,gain_dirty,pending_phase;
};
struct ssx3_audio_voice_group {
 struct ssx3_audio_voice_group *next;
 struct ssx3_audio_bank_voice voice;
 struct ssx3_audio_bank_rate rate[2];
 struct ssx3_audio_software_component component[2];
 const struct ssx3_audio_envelope_point *envelope;
 int32_t envelope_level,envelope_step,envelope_remaining;
 int32_t event_volume_q16,event_volume_step,event_volume_target;
 uint32_t source_frames;
 uint16_t base_pitch,source_factor,final_pitch,time_scale;
 int8_t event_velocity,layer_volume;
 int8_t layer_send,event_send;
 float source_amplitude;
 uint8_t envelope_count,envelope_index;
 int8_t envelope_release;
 uint32_t handle;
 int acquire_cleanup_error;
 int16_t bank_slot,base_pan,pan_secondary,base_cents,bend_range;
 int8_t bend_controller;
 struct ssx3_audio_gain_table pitch_modulation;
 int16_t pitch_modulation_depth;
 uint8_t gain_period,pitch_period,pitch_phase;
 uint16_t slots[2];
 uint8_t count,stopped,mixer_ready,hardware_family;
 /* A published device operation or source release callback needs its own
  * joined owner before a victim may be retired by this candidate. */
 uint8_t external_effects;
};
/* Process-lifetime state shared by every physical channel allocation. */
struct ssx3_audio_voice_process_state {
 uint32_t generation;
 /* Shared 1916B0 selection scratch, live through retirement callbacks. */
 uint16_t selection[6];
 float mixer_tail,mixer_bus_tail[6];
 uint8_t next_event_tag;
};
struct ssx3_audio_voice_pool {
 struct ssx3_audio_channel_actor *actor;
 struct ssx3_audio_channel_slot *slots;
 struct ssx3_audio_voice_group *groups;
 size_t count;
 struct ssx3_audio_voice_process_state *process;
 uint8_t mixer_channels,mixer_mono_enabled;
 /* No acquisition until the real audio construction has established slot
  * state; allocation of the native arrays alone does not establish it. */
 uint8_t initialized;
};
int ssx3_audio_voice_pool_open(struct ssx3_audio_voice_pool *,struct ssx3_audio_channel_actor *,struct ssx3_audio_voice_process_state *);
int ssx3_audio_voice_pool_close(struct ssx3_audio_voice_pool *);
struct ssx3_audio_layer_event {
 int8_t volume,velocity,send;
 int16_t pan,note;
 uint16_t pitch_scale,time_scale,filter_cutoff,effect_amount;
 int8_t controller;
 int16_t alternate_pan;
 uint16_t modulation,start_offset;
 int32_t layer_volume,extra_pitch;
};
int ssx3_audio_voice_pool_acquire(struct ssx3_audio_voice_pool *,
 struct ssx3_script_sound_bank *,int16_t bank_slot,size_t instrument,size_t layer,
 size_t first,size_t end,int32_t priority,const struct ssx3_audio_layer_event *,struct ssx3_audio_random *,struct ssx3_audio_voice_group **);
/* 18DE50: called under the shared actor lock before removal notifications. */
int ssx3_audio_voice_pool_retire_bank_locked(struct ssx3_audio_voice_pool *,int16_t bank_slot);
int ssx3_audio_voice_pool_release(struct ssx3_audio_voice_pool *,struct ssx3_audio_voice_group *);
/* Caller owns the audio actor lock; the result is the actual release result. */
int ssx3_audio_voice_pool_release_locked(struct ssx3_audio_voice_pool *,struct ssx3_audio_voice_group *);
/* Called by the locked actor only after the real code-10 decoder ends. */
int ssx3_audio_voice_pool_finish_component(struct ssx3_audio_voice_pool *,struct ssx3_audio_voice_group *,unsigned channel);
/* The caller must retain the actor lock while using the returned borrow. */
struct ssx3_audio_voice_group *ssx3_audio_voice_pool_lookup(struct ssx3_audio_voice_pool *,uint32_t handle);
uint8_t ssx3_audio_voice_pool_next_event_tag(struct ssx3_audio_voice_pool *);
int ssx3_audio_voice_pool_publish_event(struct ssx3_audio_voice_pool *,
 struct ssx3_audio_voice_group *const *,size_t count,uint8_t tag);
/* 1962A0 consumes each nonzero stop tail into a 16-frame mixer block. */
int ssx3_audio_voice_pool_mix_tails(struct ssx3_audio_voice_pool *,float mono[16],float *const buses[6]);
/* One actual 18E0C0 tick under the process actor lock. */
int ssx3_audio_voice_pool_tick(struct ssx3_audio_voice_pool *);
/* 194F20→193390, for a fully admitted live software group. */
int ssx3_audio_voice_pool_update_send(struct ssx3_audio_voice_pool *,struct ssx3_audio_voice_group *);
/* Actor already held; apply the current source amplitude to its real buses. */
int ssx3_audio_voice_pool_apply_gain_locked(struct ssx3_audio_voice_pool *,struct ssx3_audio_voice_group *);
/* Actor held: 18E5F0 updates the actual live event roots in physical order. An equal
 * value stops that traversal as in the source; signed declines are separate
 * from native failures. */
/* 18F390 applies the live pitch-bend controller to an event. */
int ssx3_audio_voice_pool_set_bend_locked(struct ssx3_audio_voice_pool *,uint32_t,int32_t,int32_t *game_result);
/* 18E3A0 updates the real per-event pan state under the actor. */
int ssx3_audio_voice_pool_set_pan_locked(struct ssx3_audio_voice_pool *,uint32_t,int32_t,int32_t,int32_t *game_result);
/* 1934B0 releases the actual event envelope under the audio actor. */
int ssx3_audio_voice_pool_note_off_locked(struct ssx3_audio_voice_pool *,uint32_t handle,int32_t *game_result);
int ssx3_audio_voice_pool_set_volume_locked(struct ssx3_audio_voice_pool *,uint32_t handle,int32_t volume,int32_t *game_result);
/* 18F040: publish the live per-event timed volume target under the actor. */
int ssx3_audio_voice_pool_set_filter_locked(struct ssx3_audio_voice_pool *,uint32_t,int32_t cutoff,int32_t *game_result);
int ssx3_audio_voice_pool_ramp_volume_locked(struct ssx3_audio_voice_pool *,uint32_t,int32_t duration,int32_t target,int32_t *game_result);
/* Actor held: 190940/190870 update the retained amplitude's bus or lane-zero
 * send targets without recalculating unrelated numeric state. */
int ssx3_audio_voice_pool_set_level_locked(struct ssx3_audio_voice_pool *,uint32_t,int8_t,int32_t *game_result);
int ssx3_audio_voice_pool_set_send_locked(struct ssx3_audio_voice_pool *,uint32_t,int8_t lane,int8_t value,int32_t *game_result);
int ssx3_audio_voice_pool_set_factor_locked(struct ssx3_audio_voice_pool *,uint32_t,int32_t factor,int32_t *game_result);
#endif
