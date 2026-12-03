#ifndef SSX3_NATIVE_AUDIO_FRONTEND_RATE_H
#define SSX3_NATIVE_AUDIO_FRONTEND_RATE_H
#include "native_audio_frontend_voice.h"
/* 19A030 owns one native stage for each actual decoded channel. The voice
 * and bank stay live throughout every source-actor/mixer operation. */
struct ssx3_audio_frontend_rate {
 struct ssx3_audio_frontend_voice *voice;
 unsigned channel;
 uint32_t step,phase;
 float history[4];
 unsigned initialized;
};
int ssx3_audio_frontend_rate_open(struct ssx3_audio_frontend_rate *,
 struct ssx3_audio_frontend_voice *,unsigned channel,uint16_t output_rate,uint16_t pitch);
void ssx3_audio_frontend_rate_close(struct ssx3_audio_frontend_rate *);
int ssx3_audio_frontend_rate_pull(struct ssx3_audio_frontend_rate *,size_t count,
 float *output,float *scratch,size_t scratch_capacity,size_t *produced);
#endif
