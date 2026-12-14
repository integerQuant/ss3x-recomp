#include "native_audio_engine_graph.h"
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_native_engine_graph {
 pthread_mutex_t lock;native_audio_effect *effect;native_audio_mix *mix;
 native_audio_effect_route route;native_audio_mix_settings settings;uint8_t headroom[32];
};
static int headroom(void *owner,uint8_t out[32]){
 ssx3_native_engine_graph *g=owner;pthread_mutex_lock(&g->lock);memcpy(out,g->headroom,32);pthread_mutex_unlock(&g->lock);return 0;
}
static int block(void *owner,const float *chunks,size_t count,int16_t *out,size_t frames){
 ssx3_native_engine_graph *g=owner;if(!chunks||!out||count!=8192||frames!=256)return SSX3_ENGINE_INVALID;
 pthread_mutex_lock(&g->lock);int error=0;
 for(size_t i=0;i<8;i++){
  size_t consumed=0,produced=0;
  int r=native_audio_graph_push(g->effect,g->mix,chunks+i*1024,1024,&g->route,&g->settings,out,frames,&consumed,&produced);
  if(r||consumed!=32||produced!=(i==7?256u:0u)){error=r<0?r:SSX3_ENGINE_FAULT;break;}
 }
 pthread_mutex_unlock(&g->lock);return error;
}
int ssx3_native_engine_graph_create(ssx3_native_engine_graph **out,const native_audio_effect_config *effect,
 const native_audio_effect_route *route,const native_audio_mix_settings *settings,const uint8_t h[32]){
 if(!out||*out||!effect||!route||!settings||!h||route->send>=32||
    settings->mode<NATIVE_AUDIO_STEREO||settings->mode>NATIVE_AUDIO_FILTERED||
    (settings->gain_enabled!=0&&settings->gain_enabled!=1)||
    settings->gain_q23< -0x800000||settings->gain_q23>0x7fffff)return SSX3_ENGINE_INVALID;
 for(unsigned i=0;i<32;i++)if(h[i]>31)return SSX3_ENGINE_INVALID;
 for(unsigned i=0;i<4;i++){if(route->returns[i]>=32||route->returns[i]==route->send)return SSX3_ENGINE_INVALID;
  for(unsigned j=0;j<i;j++)if(route->returns[i]==route->returns[j])return SSX3_ENGINE_INVALID;}
 ssx3_native_engine_graph *g=calloc(1,sizeof(*g));if(!g)return SSX3_ENGINE_NOMEM;
 if(pthread_mutex_init(&g->lock,NULL)){free(g);return SSX3_ENGINE_DEVICE;}
 g->effect=native_audio_effect_create(effect);g->mix=native_audio_mix_create();
 if(!g->effect||!g->mix){int r=g->effect?SSX3_ENGINE_NOMEM:SSX3_ENGINE_FAULT;native_audio_effect_destroy(g->effect);native_audio_mix_destroy(g->mix);pthread_mutex_destroy(&g->lock);free(g);return r;}
 g->route=*route;g->settings=*settings;memcpy(g->headroom,h,32);*out=g;return 0;
}
void ssx3_native_engine_graph_callbacks(ssx3_native_engine_graph *g,ssx3_native_audio_graph *out){
 if(out)*out=(ssx3_native_audio_graph){g,headroom,block};
}
int ssx3_native_engine_graph_headroom(ssx3_native_engine_graph *g,unsigned bin,uint8_t value){
 if(!g||bin>=32||value>31)return SSX3_ENGINE_INVALID;
 pthread_mutex_lock(&g->lock);g->headroom[bin]=value;pthread_mutex_unlock(&g->lock);return 0;
}
int ssx3_native_engine_graph_settings(ssx3_native_engine_graph *g,const native_audio_mix_settings *settings){
 if(!g||!settings||settings->mode<NATIVE_AUDIO_STEREO||settings->mode>NATIVE_AUDIO_FILTERED||
    (settings->gain_enabled!=0&&settings->gain_enabled!=1)||settings->gain_q23< -0x800000||settings->gain_q23>0x7fffff)return SSX3_ENGINE_INVALID;
 pthread_mutex_lock(&g->lock);g->settings=*settings;pthread_mutex_unlock(&g->lock);return 0;
}
int ssx3_native_engine_graph_update(ssx3_native_engine_graph *g,const uint32_t words[66]){
 if(!g||!words)return SSX3_ENGINE_INVALID;
 pthread_mutex_lock(&g->lock);int r=native_audio_effect_update(g->effect,words);pthread_mutex_unlock(&g->lock);return r;
}
void ssx3_native_engine_graph_destroy(ssx3_native_engine_graph **owner){
 if(!owner||!*owner)return;
 ssx3_native_engine_graph *g=*owner;
 native_audio_effect_destroy(g->effect);native_audio_mix_destroy(g->mix);pthread_mutex_destroy(&g->lock);free(g);*owner=NULL;
}
