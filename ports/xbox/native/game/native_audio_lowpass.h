#ifndef SSX3_NATIVE_AUDIO_LOWPASS_H
#define SSX3_NATIVE_AUDIO_LOWPASS_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_audio_lowpass;
/* 1972B0 -> 19A0D0: existing state survives a coefficient change, while
 * a disabled filter releases its real allocation. Actor serialized. */
int ssx3_audio_lowpass_set(struct ssx3_audio_lowpass **,uint16_t output_rate,int32_t cutoff);
void ssx3_audio_lowpass_process(struct ssx3_audio_lowpass *,float *samples,size_t count);
void ssx3_audio_lowpass_close(struct ssx3_audio_lowpass **);
#endif
