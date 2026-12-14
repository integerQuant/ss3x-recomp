#ifndef SSX3_NATIVE_MANUAL_VOICE_QUERY_H
#define SSX3_NATIVE_MANUAL_VOICE_QUERY_H
#include <stdint.h>
struct ssx3_audio_voice_pool;
struct ssx3_script_sound_registry;
struct ssx3_audio_channel_actor;
struct ssx3_manual_voice_result {int32_t game_result;int native_error;};
/* 190680 resolves the live 191B60 root handle and reads its current signed
 * channel +3A value. The shared sound actor and pool outlive the operation. */
struct ssx3_manual_voice_result ssx3_manual_voice_volume(struct ssx3_audio_voice_pool *,int32_t handle);
/* 1906B0: MUSIC stream components have no position callback and return -7.
 * Nonlooping code-10 bank voices use the real 19BFA0 decoder-consumed count;
 * invalid roots retain the original signed decline. */
struct ssx3_manual_voice_result ssx3_manual_software_voice_remaining(struct ssx3_audio_channel_actor *,int32_t);
struct ssx3_manual_voice_result ssx3_manual_actor_voice_volume(struct ssx3_audio_channel_actor *,int32_t);
/* The 1906B0 software-component arithmetic. Inputs are the real channel
 * length/cursor/rate and live +8A/+6A Q12 values, not mixer estimates.
 * The real 194EA0 negative-cursor branch skips the component before this. */
int ssx3_manual_voice_remaining_ms(int32_t length,int32_t cursor,uint16_t sample_rate,
 uint16_t pitch_q12,uint16_t time_q12,int32_t *result);
struct ssx3_manual_sample_rate_result {uint16_t sample_rate;uint32_t frames;int32_t game_result;int native_error;};
/* 190780/191610 sample-rate consumer. This borrows the actual bank while the
 * shared sound lock is held; unadmitted serialized formats remain errors. */
struct ssx3_manual_sample_rate_result ssx3_manual_sample_rate(
 struct ssx3_script_sound_registry *,int32_t bank_slot,int32_t instrument);
#endif
