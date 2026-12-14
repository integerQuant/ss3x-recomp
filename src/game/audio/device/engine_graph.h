#ifndef SSX3_NATIVE_ENGINE_GRAPH_H
#define SSX3_NATIVE_ENGINE_GRAPH_H
#include "audio/device/engine.h"
#include "runtime/audio/graph.h"
typedef struct ssx3_native_engine_graph ssx3_native_engine_graph;
/* All configuration comes from actual Source state. The owner outlives the
 * engine's device callback; close/join the engine before destroying it. */
int ssx3_native_engine_graph_create(ssx3_native_engine_graph **,
 const native_audio_effect_config *,const native_audio_effect_route *,
 const native_audio_mix_settings *,const uint8_t headroom[32]);
void ssx3_native_engine_graph_callbacks(ssx3_native_engine_graph *,ssx3_native_audio_graph *);
/* Headroom updates also enter through engine_mutate. */
int ssx3_native_engine_graph_headroom(ssx3_native_engine_graph *,unsigned bin,uint8_t value);
/* Publish the actual current output settings without resetting effect history. */
int ssx3_native_engine_graph_settings(ssx3_native_engine_graph *,const native_audio_mix_settings *);
/* Apply real converted 66-word parameters; caller must enter through
 * engine_mutate so updates serialize with voice rendering and cursor commit. */
int ssx3_native_engine_graph_update(ssx3_native_engine_graph *,const uint32_t words[66]);
void ssx3_native_engine_graph_destroy(ssx3_native_engine_graph **);
#endif
