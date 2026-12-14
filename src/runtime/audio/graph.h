#ifndef SSX3_NATIVE_AUDIO_GRAPH_H
#define SSX3_NATIVE_AUDIO_GRAPH_H
#include "runtime/audio/mix.h"
#include "runtime/audio/effect.h"
/* Caller supplies the actual routing established by its audio effect setup.
 * 32 native buses each contain 32 planar float samples. The effect reads one
 * send bus and accumulates into four distinct return buses in source order. */
typedef struct {unsigned send,returns[4];} native_audio_effect_route;
/* Initial title graph: shared mix buffers are read and updated in order. */
void native_audio_effect_title_route(native_audio_effect_route *);
int native_audio_graph_push(native_audio_effect *,native_audio_mix *,
 const float *buses,size_t count,const native_audio_effect_route *,
 const native_audio_mix_settings *,int16_t *stereo,size_t capacity_frames,
 size_t *consumed_frames,size_t *produced_frames);
#endif
