#ifndef SSX3_NATIVE_MUSIC_VOICE_H
#define SSX3_NATIVE_MUSIC_VOICE_H
#include "audio/music_rate.h"
#include "services/file_channel.h"
#include <stddef.h>
#include <stdint.h>
#include <pthread.h>
struct ssx3_native_actor;
struct ssx3_native_strm_retirement;
struct ssx3_native_music_stream;
struct ssx3_native_music_voice;
struct ssx3_audio_voice_group;
struct ssx3_audio_voice_pool;
enum ssx3_audio_channel_kind { SSX3_AUDIO_CHANNEL_FREE,SSX3_AUDIO_CHANNEL_MUSIC,SSX3_AUDIO_CHANNEL_OTHER };
struct ssx3_audio_channel_slot {
 enum ssx3_audio_channel_kind kind;
 struct ssx3_native_music_voice *music;
 struct ssx3_audio_voice_group *group;
 uint32_t age;uint8_t priority,state,event_tag,event_last;
};
/* Shared process actor storage: other native audio callers must use these
 * same slots. The three counts define 192150's consecutive ranges. */
struct ssx3_audio_channel_actor {
 pthread_mutex_t lock;
 pthread_cond_t gate_changed;
 pthread_t lock_owner;unsigned lock_depth;
 struct ssx3_native_actor *suspended_source;
 int suspended,callback_executing;
 struct ssx3_audio_voice_pool *effect_pool;
 struct ssx3_audio_channel_slot *slots;
 size_t slot_count;
 size_t hardware_count,alternate_count,software_count;
 uint16_t capabilities[2];uint32_t time;
 uint16_t output_rate;
 int8_t master_volume;
 const uint8_t (*pan_tables)[256];unsigned pan_channels;
 uint8_t pan_storage[5][256];
 /* Mutable process channel-layout offsets initialized by 190D2E. */
 uint16_t mono_pan_offset,stereo_pan_offset[2],six_pan_offset[6];
 uint8_t output_mode;
 /* 195620's live software send modifier; initial process BSS is zero. */
 int8_t software_send_scale;
 /* Set from the real process audio owner; enabled effect/LFE chains must be
  * joined before this bounded software mixer can consume them. */
 bool configured,effects_active;
 bool allow_equal_priority;
 bool mix_pending;size_t mix_slot,mix_count;unsigned mix_outputs;
 float *mix_output[6];
 /* 1960C0/1962A0 process-owned software-mixer input scratch. The prefix is
  * real output from prior graph operations; the rest was uninitialized. */
 float software_scratch[2052],software_output[2052];
 size_t software_scratch_written,software_output_written;
 bool render_pending;int16_t *render_pcm;size_t render_samples;
 float *render_buses[6];size_t render_count;unsigned render_outputs;
};
/* Actual default 190B70/192310/1923F0 software-side process storage. Call on
 * the initialized Source sound actor; other hardware/effect owners remain
 * separate real services and must be joined before their use. */
int ssx3_native_audio_actor_open_default(struct ssx3_audio_channel_actor **);
int ssx3_native_audio_actor_open_storage(struct ssx3_audio_channel_actor **);
int ssx3_native_audio_actor_finish_default(struct ssx3_audio_channel_actor *);
int ssx3_native_audio_actor_close(struct ssx3_audio_channel_actor **);
/* Retire the physical slot allocation while retaining the actor lock. */
int ssx3_native_audio_actor_retire_slots(struct ssx3_audio_channel_actor *);
/* The actual 18E280/18E2A0 audio owner lock; all source actor entry points
 * and stream callback dispatch share this recursive mutex. */
int ssx3_native_audio_actor_lock(struct ssx3_audio_channel_actor *);
int ssx3_native_audio_actor_unlock(struct ssx3_audio_channel_actor *);
int ssx3_native_audio_actor_call_source(struct ssx3_audio_channel_actor *,struct ssx3_native_actor *,void (*)(void *),void *,int *native_error);
int ssx3_native_audio_actor_init_pan_five(struct ssx3_audio_channel_actor *,const uint16_t [5]);
/* Both source channel slots are reserved by the process audio actor before
 * this transfer. Stream, queued segments and output buffers remain genuine
 * owner loans; actor operations serialize pulls, changes and stop. */
uint32_t ssx3_native_music_voice_handle(const struct ssx3_native_music_voice *);
struct ssx3_native_music_voice *ssx3_native_music_voice_lookup_locked(struct ssx3_audio_channel_actor *,uint32_t);
int ssx3_native_music_voice_open(struct ssx3_native_music_voice **,struct ssx3_native_music_stream **,struct ssx3_audio_channel_actor *,uint16_t,uint8_t,uint16_t);
/* gain provides one six-bus row per admitted source channel. */
int ssx3_native_music_voice_gains(struct ssx3_native_music_voice *,const float (*)[6],unsigned);
/* 195400/192860 consume the actor's live pan tables and the actual signed
 * level and volume state. The optional separate LFE route is not assigned. */
int ssx3_native_music_voice_update_pan(struct ssx3_native_music_voice *,const uint16_t [6],int8_t,float,unsigned);
/* 195F80 publishes the ready channel after its real gains are installed. */
int ssx3_native_music_voice_set_highpass(struct ssx3_native_music_voice *,uint16_t);
int ssx3_native_music_voice_start(struct ssx3_native_music_voice *);
/* Stop the real playback and return its still-owned stream for restart.
 * EAGAIN/EBUSY retain both owners for retry. */
/* Borrow only while holding the owning sound actor. */
struct ssx3_native_music_stream *ssx3_native_music_voice_stream(struct ssx3_native_music_voice *);
int ssx3_native_music_voice_bind_owner(struct ssx3_native_music_voice *,struct ssx3_native_music_voice **,struct ssx3_native_music_stream **,unsigned *,int8_t);
int ssx3_native_music_voice_live_volume(struct ssx3_native_music_voice *,int32_t *);
struct ssx3_native_music_voice_gain_snapshot {uint32_t handle;int32_t volume_q16,step,target;float amplitude;unsigned playing,configured,pending;float decoded_sample;};
int ssx3_native_music_voice_gain_snapshot(struct ssx3_native_music_voice *,struct ssx3_native_music_voice_gain_snapshot *);
/* 193C70/192FD0: retain the actual per-channel controls for later master
 * changes; caller holds the sound actor lock. */
int ssx3_native_music_voice_configure_gain(struct ssx3_native_music_voice *,uint8_t,int8_t,int8_t,const uint16_t [6],unsigned);
int ssx3_native_music_voice_refresh_gain(struct ssx3_native_music_voice *);
/*18E3A0/1929D0, with the real audio actor held. The original software
 * mixer uses mono root pan or the multichannel header's fixed channel pans. */
int ssx3_native_music_voice_set_pan(struct ssx3_native_music_voice *,int32_t,int32_t);
/* Source 1909F0 visits a group's primary physical slot once. Actor held. */
int ssx3_native_music_voice_is_primary(const struct ssx3_native_music_voice *,size_t);
/* 194F20/193390/196090, caller holds the real sound actor. */
int ssx3_native_music_voice_refresh_send(struct ssx3_native_music_voice *);
int ssx3_native_music_voice_set_level(struct ssx3_native_music_voice *,int8_t);
int ssx3_native_music_voice_set_send_zero(struct ssx3_native_music_voice *,int8_t);
int ssx3_native_music_voice_set_volume(struct ssx3_native_music_voice *,int32_t);
/*18F040/18E0C0: real Q16 fade state and one update per delivered audio
 * process tick. Caller holds the shared sound actor; physical stop retains
 * the lower stream and native callback ownership. */
int ssx3_native_music_voice_set_filter(struct ssx3_native_music_voice *,int32_t cutoff);
int ssx3_native_music_voice_ramp_volume(struct ssx3_native_music_voice *,int32_t duration,int32_t target);
int ssx3_native_music_voice_tick_volume(struct ssx3_native_music_voice *);
int ssx3_native_music_voice_set_factor(struct ssx3_native_music_voice *,int32_t);
/* 192760: actor lock held; retains the independent stream owner. */
int ssx3_native_music_voice_steal_locked(struct ssx3_native_music_voice *);
int ssx3_native_music_voice_stop_continue(struct ssx3_native_music_voice **,struct ssx3_native_music_stream **,struct ssx3_native_strm_retirement *);
int ssx3_native_music_voice_stop(struct ssx3_native_music_voice **,struct ssx3_native_music_stream **);
/* 1962A0 mixes each real channel in source order. A failed partial block
 * retains its destination buffers until this same operation is retried. */
int ssx3_native_audio_actor_mix(struct ssx3_audio_channel_actor *,float *const [],unsigned,size_t);
/* Actual 1962A0 mix followed by 199930/199AF0 output conversion. The caller
 * owns disjoint bus and PCM backing until a failed block is retried. */
int ssx3_native_audio_actor_render(struct ssx3_audio_channel_actor *,float *const [],unsigned,size_t,int16_t *,size_t);
/* Only after the real sound actor and output consumer have stopped/joined. */
void ssx3_native_audio_actor_abandon_stopped(struct ssx3_audio_channel_actor *);
/* Caller stops and joins the actual mixer before closing. An outstanding
 * segment, file callback or deferred event leaves the owner retryable. */
int ssx3_native_music_voice_close_continue(struct ssx3_native_music_voice **,struct ssx3_native_file_result *,struct ssx3_native_strm_retirement *);
int ssx3_native_music_voice_close(struct ssx3_native_music_voice **,struct ssx3_native_file_result *);
#endif
