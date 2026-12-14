#include "audio/effects/sound_effect_graph.h"
#include "audio/device/engine.h"
#include <errno.h>
#include <string.h>

int ssx3_sound_effect_graph_open(struct ssx3_sound_effect_graph *owner,const ssx3_native_output_settings *settings)
{
 if(!owner||!settings||owner->graph||owner->engine)return EINVAL;
 native_audio_effect_route route;
 /* 192550 downloads the fixed image at 2E2610. These are the existing
  * native effect/route values decoded from that title resource, not a
  * retained DSP program or Xbox-address object. */
 native_audio_effect_default_config(&owner->initial_effect);
 native_audio_effect_title_route(&route);
 /*253F6B→253EFE→253DC5→253164:2531CF–2531E3 writes31
  * one-bytes atowner+10 using7STOSD/STOSW/STOSB, then zero at+2F. */
 uint8_t headroom[32];for(unsigned i=0;i<31;i++)headroom[i]=1;headroom[31]=0;
 /* Source device constructor's actual 273740 listener defaults. */
 owner->listener=(struct ssx3_sound_effect_listener){.dirty=0xfff,.room=-1000,.room_hf=-100,.reflections=-2602,.reverb=200};
 const uint32_t bits[8]={0,0x3fbeb852u,0x3f547ae1u,0x3be56042u,0x3c343958u,0x42c80000u,0x42c80000u,0x459c4000u};
 float *fields[8]={&owner->listener.room_rolloff,&owner->listener.decay_time,&owner->listener.decay_hf_ratio,&owner->listener.reflections_delay,&owner->listener.reverb_delay,&owner->listener.diffusion,&owner->listener.density,&owner->listener.hf_reference};
 for(unsigned i=0;i<8;i++)memcpy(fields[i],&bits[i],sizeof bits[i]);
 return ssx3_native_engine_graph_create(&owner->graph,&owner->initial_effect,&route,&settings->mix,headroom);
}

struct effect_update {ssx3_native_engine_graph *graph;uint32_t words[66];};
static int apply_effect_update(void *context)
{struct effect_update *update=context;return ssx3_native_engine_graph_update(update->graph,update->words);}
int ssx3_sound_effect_graph_refresh(struct ssx3_sound_effect_graph *owner,const struct ssx3_sound_effect_listener *listener)
{
 if(!owner||!owner->graph||!owner->engine||!listener)return EINVAL;
 /* 253AFA publishes the real listener before converting its current value. */
 uint32_t dirty=owner->listener.dirty;
 owner->listener=*listener;owner->listener.dirty=dirty|0xfffu;
 struct effect_update update={.graph=owner->graph};
 int error=ssx3_sound_effect_convert(&owner->initial_effect,&owner->listener,update.words);if(error)return error;
 error=ssx3_native_audio_engine_mutate(owner->engine,apply_effect_update,&update);
 if(!error)owner->listener.dirty=0;
 return error;
}

int ssx3_sound_effect_graph_install(struct ssx3_sound_effect_graph *owner,struct ssx3_native_audio_engine *engine)
{
 if(!owner||!owner->graph||owner->engine||!engine)return EINVAL;
 ssx3_native_audio_graph callbacks;ssx3_native_engine_graph_callbacks(owner->graph,&callbacks);
 int error=ssx3_native_audio_engine_set_graph(engine,&callbacks);
 if(!error)owner->engine=engine;
 return error;
}

int ssx3_sound_effect_graph_close(struct ssx3_sound_effect_graph *owner,const struct ssx3_native_audio_engine *live_engine)
{
 if(!owner)return EINVAL;
 if(owner->engine&&live_engine)return EBUSY;
 owner->engine=NULL;ssx3_native_engine_graph_destroy(&owner->graph);return 0;
}
