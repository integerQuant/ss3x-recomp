#ifndef SSX3_NATIVE_AUDIO_SETTINGS_NUMERIC_H
#define SSX3_NATIVE_AUDIO_SETTINGS_NUMERIC_H
#include <stdint.h>
/* Pure numeric portions of 109A50 and 10A8C0. The actual audio actor must
 * still apply their results to the real channel effects. */
int32_t ssx3_native_audio_output_mode(uint8_t option);
float ssx3_native_audio_option_gain(int32_t option);
#endif
