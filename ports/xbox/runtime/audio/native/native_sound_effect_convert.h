#ifndef SSX3_NATIVE_SOUND_EFFECT_CONVERT_H
#define SSX3_NATIVE_SOUND_EFFECT_CONVERT_H
#include "native_audio_effect.h"
#include <stdint.h>
/* Decoded listener values owned by the actual native audio effect caller.
 * Source uses PC24 here. The native thread establishes its one fixed RNE
 * environment; explicit algorithms retain original widths/rounding/flags.
 * This API has no represented machine state, guest stack or numeric dispatch. */
struct ssx3_sound_effect_listener {
 uint32_t dirty;
 int32_t room,room_hf;
 float room_rolloff,decay_time,decay_hf_ratio;
 int32_t reflections;
 float reflections_delay;
 int32_t reverb;
 float reverb_delay,diffusion,density,hf_reference;
};
/* Returns0 on actual conversion; errno-style failure retains caller-owned
 * listener/effect values and leaves output unpublished. */
int ssx3_sound_effect_convert(const native_audio_effect_config *,
 const struct ssx3_sound_effect_listener *,uint32_t output[66]);
#endif
