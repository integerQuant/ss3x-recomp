#ifndef SSX3_NATIVE_AUDIO_FRONTEND_VOICE_H
#define SSX3_NATIVE_AUDIO_FRONTEND_VOICE_H
#include "native_audio_frontend_bank.h"
#include "native_audio_eaxa.h"
/* A real voice borrows its bank's source allocation until voice_close.
 * Source actor/host synchronization is required before either can mutate it. */
struct ssx3_audio_frontend_voice {
 struct ssx3_audio_frontend_bank *bank;
 struct ssx3_native_eaxa_channel channel[2];
 uint32_t remaining;
 uint16_t sample_rate;
 uint8_t channels,active_rate_mask;
};
int ssx3_audio_frontend_voice_open(struct ssx3_audio_frontend_voice *,
 struct ssx3_audio_frontend_bank *,size_t instrument,size_t layer);
int ssx3_audio_frontend_voice_pull(struct ssx3_audio_frontend_voice *,
 float *left,float *right,size_t requested,size_t capacity,size_t *produced);
int ssx3_audio_frontend_voice_close(struct ssx3_audio_frontend_voice *);
#endif
