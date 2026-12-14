#ifndef SSX3_NATIVE_MUSIC_PAN_H
#define SSX3_NATIVE_MUSIC_PAN_H
#include <stdint.h>
double ssx3_audio_cosine(float);
double ssx3_audio_sine(float);
/* 195050's admitted five-speaker layout. Boundaries are the real mutable
 * process positions; output is unchanged when the layout is unsupported. */
int ssx3_native_music_pan_five(uint8_t output[5][256],const uint16_t positions[5]);
#endif
