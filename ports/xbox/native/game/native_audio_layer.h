#ifndef SSX3_NATIVE_AUDIO_LAYER_H
#define SSX3_NATIVE_AUDIO_LAYER_H
#include "native_audio_instrument_ranges.h"
#include "native_audio_random.h"
#include <stdint.h>
/* Values stored on one allocated 1935C0 voice before envelope/channel setup. */
struct ssx3_audio_layer_parameters {
 int16_t pan,pitch_cents;
 int8_t volume;
};
void ssx3_audio_layer_parameters_prepare(struct ssx3_audio_layer_parameters *,
 const struct ssx3_audio_instrument_range *,struct ssx3_audio_random *,
 int16_t note,int16_t event_pan,int32_t event_volume,int32_t extra_pitch);
/* 193550: native admission of the original 128-entry controller curve. */
int ssx3_audio_layer_pan_curve(unsigned value,int16_t *result);
/* 193080: source 12-bit pitch multiplier for the actual signed cent value. */
uint16_t ssx3_audio_layer_pitch_multiplier(int32_t cents);
/* 193120's uncached pitch, with the optional bend table absent. */
uint16_t ssx3_audio_layer_modulated_pitch(int16_t cents,int16_t bend_range,
 int8_t controller,const int8_t *pitch_table,uint8_t phase,int16_t depth);
#endif
