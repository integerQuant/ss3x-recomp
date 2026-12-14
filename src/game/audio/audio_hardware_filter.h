#ifndef SSX3_NATIVE_AUDIO_HARDWARE_FILTER_H
#define SSX3_NATIVE_AUDIO_HARDWARE_FILTER_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_audio_hardware_filter;
int ssx3_audio_hardware_filter_set(struct ssx3_audio_hardware_filter **,int32_t);
int ssx3_audio_hardware_filter_process(struct ssx3_audio_hardware_filter *,float *,size_t);
void ssx3_audio_hardware_filter_close(struct ssx3_audio_hardware_filter **);
#endif
