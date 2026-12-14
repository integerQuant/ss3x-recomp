#ifndef SSX3_NATIVE_SOUND_MASTER_SETTINGS_H
#define SSX3_NATIVE_SOUND_MASTER_SETTINGS_H
#include <stdint.h>
struct ssx3_audio_channel_actor;
struct ssx3_sound_gain_value {float requested,scaled,factored,effective;};
/* The original writable process-level factors. They outlive individual
 * sound contexts and are shared with real settings writers. */
struct ssx3_sound_gain_globals {float multipliers[10],effect_multipliers[10];};
extern struct ssx3_sound_gain_globals ssx3_process_sound_gain_globals;
extern float ssx3_process_sound_monitor_release_seconds;
extern float ssx3_process_sound_surface_stop_seconds;
struct ssx3_native_music_context;
/* Owned by the real high-level sound context. The two factor arrays have
 * separate live writers; they are initialized by 10B940, not per update. */
struct ssx3_sound_master_settings {
 struct ssx3_audio_channel_actor *actor;
 struct ssx3_sound_gain_globals *globals;
 /* The actual embedded 103C10 owner. Its current sequence is read at each
  * original 104F10 call, not duplicated in this settings object. */
 struct ssx3_native_music_context *music;
 int (*music_update)(void *);
 void *music_update_context;
 int music_update_error;
 struct ssx3_sound_gain_value values[11];
 float factors[11],modifiers[11];
 float effect_gains[10];
 /* 109400/109460 channel-factor ramps, shared with 108FB0. */
 float factor_step[11],factor_target[11];
 float fade_step,fade_target,fade_value;
 uint32_t fade_channels;
 uint8_t factor_ramping,fade_active;
 int32_t monitored_stream;
 float monitored_target;
 uint8_t monitor_enabled,monitor_seen;
 int32_t output_mode;
 uint8_t secondary_enabled,extra_enabled;
};
int ssx3_sound_master_settings_construct(struct ssx3_sound_master_settings *,struct ssx3_audio_channel_actor *,struct ssx3_sound_gain_globals *,struct ssx3_native_music_context *);
/* Actual index-zero path in 108940; returns native service failures with all
 * effects already performed retained. Other channels need their real effect
 * and sound-object owners and are deliberately not admitted here. */
int ssx3_sound_master_settings_set(struct ssx3_sound_master_settings *,float);
/* Channel 1 invokes the owning 104F10 update at both original positions. */
int ssx3_sound_gain_settings_set_channel(struct ssx3_sound_master_settings *,unsigned,float);
int ssx3_sound_settings_option_a(struct ssx3_sound_master_settings *,int32_t);
int ssx3_sound_settings_option_b(struct ssx3_sound_master_settings *,int32_t);
int ssx3_sound_settings_option_c(struct ssx3_sound_master_settings *,int32_t);
int ssx3_sound_settings_secondary(struct ssx3_sound_master_settings *,uint8_t);
int ssx3_sound_settings_extra(struct ssx3_sound_master_settings *,uint8_t);
void ssx3_sound_settings_update_fade(struct ssx3_sound_master_settings *);
void ssx3_sound_settings_update_factors(struct ssx3_sound_master_settings *);
void ssx3_sound_settings_fade(struct ssx3_sound_master_settings *,uint32_t,float,float);
int ssx3_sound_settings_factor_target(struct ssx3_sound_master_settings *,unsigned,float,float,uint8_t);
void ssx3_sound_settings_monitor(struct ssx3_sound_master_settings *,int32_t,float,float);
#endif
