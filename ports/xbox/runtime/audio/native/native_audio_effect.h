#ifndef SSX3_NATIVE_AUDIO_EFFECT_H
#define SSX3_NATIVE_AUDIO_EFFECT_H
#include <stdint.h>
/* Native 32-frame effect object. It owns its delay lines, taps and filter
 * histories. Callers serialize an object; buffers are never retained. */
typedef struct native_audio_effect native_audio_effect;
typedef struct {
 uint32_t delay_frames[14],tap_delay_frames[31];
 /* Q1.23 coefficients: stateful one-pole stages and feedback network. */
 int32_t input_filter[2],stage_filter[3][2],feedback_filter[4][2],output_filter[2][2];
 int32_t mix_coeff[7],cross_gain[8],cross_mix[4],wet[2],output_mix[6];
 int four_returns;
} native_audio_effect_config;
/* Fill the actual title image's initial effect configuration. The caller may
 * instead provide a configuration mapped from its real effect settings. */
void native_audio_effect_default_config(native_audio_effect_config *);
native_audio_effect *native_audio_effect_create(const native_audio_effect_config *);
/* Begin the recovered six-gain transition; target values are signed Q1.23.
 * This represents the effect transition itself, not an SDK setter mapping. */
int native_audio_effect_transition_output(native_audio_effect *,const int32_t target[6]);
/* Apply the 66 converted effect words, either low 24 bits or sign-extended Q23. Existing
 * delay samples survive; the source-provided filter history words are applied. */
int native_audio_effect_update(native_audio_effect *,const uint32_t words[66]);
void native_audio_effect_destroy(native_audio_effect *);
int native_audio_effect_reset(native_audio_effect *);
/* Send and four return buses use signed Q1.23. The send is processed in
 * place; return buses are accumulated in place. All five buffers contain 32
 * samples and must be disjoint. */
int native_audio_effect_process(native_audio_effect *,int32_t *input,
 int32_t *return0,int32_t *return1,int32_t *return2,int32_t *return3);
#endif
