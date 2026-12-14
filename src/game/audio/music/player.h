#ifndef SSX3_NATIVE_MUSIC_PLAYER_H
#define SSX3_NATIVE_MUSIC_PLAYER_H
#include "audio/streams/high_stream.h"
#include <stdint.h>
/* Live 189670 player state used by the three original 18B0xx transitions.
 * Its containing real player owner retains table/actor and stream lifetime. */
struct ssx3_music_transition {uint32_t start;int8_t from,delta,target;};
struct ssx3_native_sequence_sample;
struct ssx3_music_player {
 struct ssx3_high_stream_table *table;
 struct ssx3_audio_channel_actor *actor;
 int32_t stream_handle;
 int16_t sample_selector;
 struct ssx3_music_transition transition[3];
 int8_t volume_target,factor;
 uint8_t paused;
 /* 18980A sets the synchronized timing branch for signed priority < 50. */
 uint8_t synchronized;
 /* Actual current bank sample and priority, set by the real selection path.
  * Its bank must outlive the player and its actor-serialized callbacks. */
 const struct ssx3_native_sequence_sample *current_sample;
 uint32_t priority;
 uint32_t sequence_bits,last_start,track_length,track_interval,track_deadline,wait_until;
 int32_t live_handle;
 int16_t range_previous;
 uint8_t range_cursor,range_parameter,range_parameter_previous;
};
/* 189710–1897F7 initializes these source fields from the live process
 * factor; player allocation and publication are separate real operations. */
void ssx3_music_player_initialize(struct ssx3_music_player *,struct ssx3_high_stream_table *,
 struct ssx3_audio_channel_actor *,int8_t process_factor);
#endif
