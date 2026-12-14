#include "runtime/audio/output_settings.h"
int ssx3_native_output_settings_resolve(uint32_t override,int32_t status,
 uint32_t audio,uint32_t connector,const uint32_t *tail,size_t words,
 ssx3_native_output_settings *out){
 if(!tail||words!=24||!out)return SSX3_OUTPUT_INVALID;
 uint32_t speaker=override;
 if((override&0xffffu)>2u||(override&0xfffc0000u)){
  speaker=status<0?0u:audio;
  if(connector==3u)speaker=1u;
  else if(connector==6u)speaker&=0xffffu;
 }
 /* Original 25E174 leaves the EP tail's filtered/digital defaults in these
  * branches. Native digital output is not implemented, so refuse explicitly. */
 if((speaker&0xffffu)==2u||(speaker&0x10000u))return SSX3_OUTPUT_UNSUPPORTED;
 uint32_t gain=tail[17]&0xffffffu;
 ssx3_native_output_settings result;
 result.speaker=speaker;
 result.mix.mode=(speaker&0xffffu)==1u?NATIVE_AUDIO_MONO:NATIVE_AUDIO_STEREO;
 result.mix.gain_enabled=(tail[16]&0xffffffu)!=0;
 result.mix.gain_q23=gain&0x800000u?(int32_t)gain-0x1000000:(int32_t)gain;
 result.mix.effect_level=tail[7]&0xffffffu;
 *out=result;return SSX3_OUTPUT_OK;
}
