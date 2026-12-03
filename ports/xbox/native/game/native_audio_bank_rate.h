#ifndef SSX3_NATIVE_AUDIO_BANK_RATE_H
#define SSX3_NATIVE_AUDIO_BANK_RATE_H
#include "native_audio_bank_voice.h"
/* 19A030 owns one native stage for each actual decoded channel. The voice
 * and bank stay live throughout every source-actor/mixer operation. */
struct ssx3_audio_bank_rate {
 struct ssx3_audio_bank_voice *voice;
 unsigned channel;
 uint32_t step,phase,source_position;
 uint32_t frequency,output_rate;
 float history[4];
 unsigned initialized,hardware,valid_history,paused;
};
int ssx3_audio_bank_rate_open(struct ssx3_audio_bank_rate *,
 struct ssx3_audio_bank_voice *,unsigned channel,uint16_t output_rate,uint16_t pitch);
/* 192CD0/1966C0/199E10 update only the real resampling step. */
int ssx3_audio_bank_rate_set(struct ssx3_audio_bank_rate *,uint16_t output_rate,uint16_t pitch);
/* Hardware family: 192CD0's integer frequency and a native rational phase.
 * Zero pitch suspends the voice without consuming decoder or filter state. */
int ssx3_audio_bank_rate_open_hardware(struct ssx3_audio_bank_rate *,struct ssx3_audio_bank_voice *,unsigned,uint16_t,uint16_t);
int ssx3_audio_bank_rate_set_hardware(struct ssx3_audio_bank_rate *,uint16_t,uint16_t);
void ssx3_audio_bank_rate_close(struct ssx3_audio_bank_rate *);
int ssx3_audio_bank_rate_pull(struct ssx3_audio_bank_rate *,size_t count,
 float *output,float *scratch,size_t scratch_capacity,size_t *produced);
#endif
