#ifndef SSX3_NATIVE_RENDERER_ANTIALIAS_H
#define SSX3_NATIVE_RENDERER_ANTIALIAS_H
#include <stdint.h>
struct ssx3_renderer;
struct ssx3_command_banks;
int ssx3_renderer_antialias_queue(struct ssx3_renderer *,struct ssx3_command_banks *,unsigned,unsigned,const int32_t [2][4]);
#endif
