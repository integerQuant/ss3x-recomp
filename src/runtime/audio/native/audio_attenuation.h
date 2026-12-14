#ifndef SSX3_NATIVE_AUDIO_ATTENUATION_H
#define SSX3_NATIVE_AUDIO_ATTENUATION_H
#include <stdint.h>
typedef struct {
 int32_t master;
 uint32_t route_count, voice_count;
 uint8_t route[8];
 int32_t bin_attenuation[32];
 int has_3d;
 int32_t d3_04,d3_08,d3_0c,d3_10,d3_14,d3_18,d3_1c,d3_20;
} ssx3_sdk_attenuation_input;
typedef struct { uint8_t bin; uint16_t attenuation; } ssx3_sdk_attenuation_lane;
int ssx3_sdk_attenuation_259978(const ssx3_sdk_attenuation_input *, ssx3_sdk_attenuation_lane out[6][8]);
#endif
