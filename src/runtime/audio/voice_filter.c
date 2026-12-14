#include "runtime/audio/voice_filter.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
struct native_voice_filter {
 float low, band, frequency, damping, input_gain;
 uint32_t settings[6];
 int configured,enabled;
};
native_voice_filter *native_voice_filter_create(void){return calloc(1,sizeof(native_voice_filter));}
void native_voice_filter_destroy(native_voice_filter *filter){free(filter);}
int native_voice_filter_reset(native_voice_filter *filter){
 if(!filter)return -1;
 filter->low=0.0f;filter->band=0.0f;return 0;
}
int native_voice_filter_set(native_voice_filter *filter,const uint32_t settings[6]){
 if(!filter)return -1;
 if(!settings)return filter->configured?0:-1;
 if(settings[0]==0&&settings[1]==0&&settings[2]==0&&settings[3]==0&&settings[4]==0&&settings[5]==0){
  memcpy(filter->settings,settings,sizeof filter->settings);filter->configured=1;filter->enabled=0;return 0;
 }
 if(settings[0]!=1||settings[1]!=0||settings[2]>0xffff||settings[3]!=0xffff||settings[4]!=0||settings[5]!=0)return -1;
 int32_t signed_cutoff=(settings[2]&0x8000)?(int32_t)settings[2]-0x10000:(int32_t)settings[2];
 float f=powf(2.0f,(float)signed_cutoff/4096.0f);
 if(f<0.003906f)f=0.003906f;
 if(f>1.0f)f=1.0f;
 /* SDK maps these settings to the upper FC1 halfword 0xffff. */
 float damping=1.0f;
 filter->frequency=f;filter->damping=damping;
 filter->input_gain=(float)sqrt((double)damping/2.0+0.01);
 memcpy(filter->settings,settings,sizeof filter->settings);filter->configured=1;filter->enabled=1;
 return 0;
}
int native_voice_filter_process(native_voice_filter *filter,float *samples,size_t count){
 if(!filter||!filter->configured||(!samples&&count))return -1;
 for(size_t i=0;i<count;i++)if(!isfinite(samples[i]))return -1;
 if(!filter->enabled)return 0;
 for(size_t i=0;i<count;i++){
  /* Chamberlin low-pass recurrence. The cubic limiter and gain scaling are
   * reference-model policy, not a claim about MCPX silicon. */
  float b=filter->band;
  b-=((b*b)*b)*0.001f;
  float high=filter->input_gain*samples[i]-filter->low-filter->damping*b;
  b+=filter->frequency*high;
  filter->low+=filter->frequency*b;
  filter->band=b;
  float output=filter->low;
  if(output>1.0f)output=1.0f;else if(output< -1.0f)output= -1.0f;
  samples[i]=output;
 }
 return 0;
}

