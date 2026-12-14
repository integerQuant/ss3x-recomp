#ifndef SSX3_NATIVE_SDL_INPUT_QUEUE_H
#define SSX3_NATIVE_SDL_INPUT_QUEUE_H
#include <stdint.h>
struct ssx3_native_input_notifications {unsigned joystick,controller,motion,retained;};
int ssx3_native_sdl_input_notify(uint32_t,int *);
struct ssx3_native_input_notifications ssx3_native_sdl_input_collect(uint32_t);
#endif
