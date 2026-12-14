#ifndef SSX3_NATIVE_SOUND_EFFECT_CONVERT_INTERNAL_H
#define SSX3_NATIVE_SOUND_EFFECT_CONVERT_INTERNAL_H
#include <stdint.h>
#include "runtime/audio/effect.h"
/* Actual converter working values. The eventual admitted operation owns its
 * current native effect parameters through conversion and graph publication. */
struct ssx3_sound_effect_convert_work {
 uint32_t delay_sizes[14];
 int32_t target[66];
 float cross_blend,decay_factor;
};
/* Native semantic listener values; decoded once from the actual source
 * listener rather than retaining the serialized SDK structure. */
struct ssx3_sound_effect_listener {
 uint32_t dirty;
 int32_t room,room_hf;
 float room_rolloff,decay_time,decay_hf_ratio;
 int32_t reflections;
 float reflections_delay;
 int32_t reverb;
 float reverb_delay,diffusion,density,hf_reference;
};
void ssx3_sound_effect_convert_prepare(struct ssx3_sound_effect_convert_work *,const struct ssx3_sound_effect_listener *);
void ssx3_sound_effect_convert_begin(struct ssx3_sound_effect_convert_work *);
void ssx3_sound_effect_convert_delay_scale(struct ssx3_sound_effect_convert_work *,float);
void ssx3_sound_effect_convert_output_pair(struct ssx3_sound_effect_convert_work *,float);
void ssx3_sound_effect_convert_output_mix(struct ssx3_sound_effect_convert_work *,float);
void ssx3_sound_effect_convert_cross_gain(struct ssx3_sound_effect_convert_work *,float);
void ssx3_sound_effect_convert_delays(struct ssx3_sound_effect_convert_work *,float);
void ssx3_sound_effect_convert_decay(struct ssx3_sound_effect_convert_work *,float);
void ssx3_sound_effect_convert_finish(struct ssx3_sound_effect_convert_work *);
/* 25C12A: real integer gain conversion. Nonzero return is a native refusal
 * when the exact bounded conversion cannot be established. */
int ssx3_sound_effect_integer_gain(int32_t,float *);
int ssx3_sound_effect_real_gain(float,float *);
/* 25C42D: native filter coefficients in the source output order. */
int ssx3_sound_effect_filter(int32_t,int32_t,float,float,float *,float *);
int ssx3_sound_effect_convert_input_filter(struct ssx3_sound_effect_convert_work *,int32_t,float);
/* Source prefix through 25C1AC; the remaining filter network and final
 * publication are separate and must complete before graph update. */
int ssx3_sound_effect_convert_prefix(struct ssx3_sound_effect_convert_work *,const struct ssx3_sound_effect_listener *);
int ssx3_sound_effect_convert_filter_network(struct ssx3_sound_effect_convert_work *,const struct ssx3_sound_effect_listener *);
int ssx3_sound_effect_convert(const native_audio_effect_config *,const struct ssx3_sound_effect_listener *,uint32_t [66]);
#endif
