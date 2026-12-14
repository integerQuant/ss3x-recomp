#ifndef SSX3_NATIVE_AUDIO_BANK_VOICE_H
#define SSX3_NATIVE_AUDIO_BANK_VOICE_H
#include "scripts/sound/script_sound_bank.h"
#include "audio/codecs/eaxa.h"
#include "audio/codecs/microtalk.h"
/* A real voice borrows its bank's source allocation until voice_close.
 * Source actor/host synchronization is required before either can mutate it. */
struct ssx3_audio_bank_voice {
 struct ssx3_script_sound_bank *bank;
 struct ssx3_native_eaxa_channel channel[2],loop_channel[2];
 struct ssx3_native_microtalk_channel *speech[2];
 struct ssx3_audio_channel_actor *software_actor;
 const unsigned char *speech_loop[2];size_t speech_loop_bytes[2];
 const unsigned char *hardware_pcm[2];
 uint32_t position[2],loop_start,loop_limit;
 uint8_t looping,speech_looping[2];
 uint32_t remaining,hardware_frames;
 uint16_t sample_rate;
 uint8_t channels,codec,active_rate_mask,hardware_pcm16;
};
int ssx3_audio_bank_voice_hardware_pcm_admit(const struct ssx3_script_sound_bank *,const struct ssx3_audio_sample_description *);
int ssx3_audio_bank_voice_open_hardware_pcm(struct ssx3_audio_bank_voice *,struct ssx3_script_sound_bank *,const struct ssx3_audio_sample_description *,int *);
int ssx3_audio_bank_voice_open(struct ssx3_audio_bank_voice *,
 struct ssx3_script_sound_bank *,size_t instrument,size_t layer,int *native_error);
int ssx3_audio_bank_voice_pull(struct ssx3_audio_bank_voice *,
 float *left,float *right,size_t requested,size_t capacity,size_t *produced);
/* Actual per-channel source pull, including the inclusive loop boundary. */
int ssx3_audio_bank_voice_pull_channel(struct ssx3_audio_bank_voice *,unsigned,float *,size_t,size_t,size_t *);
int ssx3_audio_bank_voice_close(struct ssx3_audio_bank_voice *);
#endif
