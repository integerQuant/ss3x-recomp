#ifndef SSX3_NATIVE_SOUND_EFFECT_GRAPH_H
#define SSX3_NATIVE_SOUND_EFFECT_GRAPH_H
#include "runtime/audio/output_settings.h"
#include "audio/device/engine_graph.h"
#include "audio/effects/sound_effect_convert_internal.h"
struct ssx3_native_audio_engine;
/* Native owner of 192550's embedded title effect and its actual graph. */
struct ssx3_sound_effect_graph {
 ssx3_native_engine_graph *graph;
 struct ssx3_native_audio_engine *engine;
 native_audio_effect_config initial_effect;
 struct ssx3_sound_effect_listener listener;
};
/* Output settings are the actual resolved native AV/device state. 192550's
 * immutable embedded title effect is represented by decoded native values. */
int ssx3_sound_effect_graph_open(struct ssx3_sound_effect_graph *,const ssx3_native_output_settings *);
int ssx3_sound_effect_graph_install(struct ssx3_sound_effect_graph *,struct ssx3_native_audio_engine *);
int ssx3_sound_effect_graph_refresh(struct ssx3_sound_effect_graph *,const struct ssx3_sound_effect_listener *);
/* Engine must have actually closed before the installed owner is retired. */
int ssx3_sound_effect_graph_close(struct ssx3_sound_effect_graph *,const struct ssx3_native_audio_engine *live_engine);
#endif
