#include "runtime/audio/graph.h"
#include <math.h>
void native_audio_effect_title_route(native_audio_effect_route*route){
 if(route)*route=(native_audio_effect_route){11,{0,1,4,5}};
}
int native_audio_graph_push(native_audio_effect*effect,native_audio_mix*mix,const float*buses,size_t count,const native_audio_effect_route*route,const native_audio_mix_settings*cfg,int16_t*out,size_t cap,size_t*consumed,size_t*produced){
 if(!effect||!mix||!buses||count!=1024||!route||!cfg||!consumed||!produced||consumed==produced||route->send>=32||
    cfg->mode<NATIVE_AUDIO_STEREO||cfg->mode>NATIVE_AUDIO_FILTERED||(cfg->gain_enabled!=0&&cfg->gain_enabled!=1)||cfg->gain_q23< -0x800000||cfg->gain_q23>0x7fffff)return NATIVE_AUDIO_MIX_INVALID;
 *consumed=*produced=0;
 for(unsigned i=0;i<4;i++){if(route->returns[i]>=32||route->returns[i]==route->send)return NATIVE_AUDIO_MIX_INVALID;for(unsigned j=0;j<i;j++)if(route->returns[i]==route->returns[j])return NATIVE_AUDIO_MIX_INVALID;}
 for(unsigned i=0;i<1024;i++)if(!isfinite(buses[i]))return NATIVE_AUDIO_MIX_INVALID;
 int ready=native_audio_mix_ready(mix,out,cap);if(ready)return ready;
 int32_t quantized[32][32];
 for(unsigned c=0;c<32;c++)for(unsigned i=0;i<32;i++){
  double v=(double)buses[c*32+i]*8388608.0;
  quantized[c][i]=v>=8388607.0?8388607:v<=-8388608.0?-8388608:(int32_t)v;
 }
 /* Effect buffers have independent ownership. */
 int32_t send[32];for(unsigned i=0;i<32;i++)send[i]=quantized[route->send][i];
 if(native_audio_effect_process(effect,send,quantized[route->returns[0]],quantized[route->returns[1]],quantized[route->returns[2]],quantized[route->returns[3]]))return NATIVE_AUDIO_MIX_INVALID;
 for(unsigned i=0;i<32;i++)quantized[route->send][i]=send[i];
 native_audio_buses selected={quantized[0],quantized[2],quantized[1],quantized[4],quantized[5]};
 return native_audio_mix_push(mix,&selected,cfg,out,cap,consumed,produced);
}
