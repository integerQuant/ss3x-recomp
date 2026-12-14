#ifndef SSX3_NATIVE_AUDIO_HIGHPASS_H
#define SSX3_NATIVE_AUDIO_HIGHPASS_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_audio_highpass;
int ssx3_audio_highpass_set(struct ssx3_audio_highpass **,uint16_t,uint16_t);
void ssx3_audio_highpass_process(struct ssx3_audio_highpass *,const float *,float *,size_t);
void ssx3_audio_highpass_close(struct ssx3_audio_highpass **);
#endif
