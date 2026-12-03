#include "native_audio_pitch.h"
#include <fenv.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
int ssx3_audio_source_pitch(uint32_t requested,uint32_t default_rate,uint16_t cw,int32_t *out) {
 if(!out||(cw&~0x0c00u)!=0x027fu)return -1;
 uint32_t frequency=requested?requested:default_rate;
 if(frequency<188u||frequency>192239u)return -1;
 if(frequency==48000u){*out=0;return 0;}
 fenv_t env;if(feholdexcept(&env))return -1;
 static const int modes[4]={FE_TONEAREST,FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO};
 int status=fesetround(modes[(cw>>10)&3]);
 uint32_t bits=0x37aec33eu;float scale;memcpy(&scale,&bits,4);
 volatile double product=(double)frequency*(double)scale;
 volatile float ratio=(float)product;
 uint32_t ratio_bits;float ratio_copy=ratio;memcpy(&ratio_bits,&ratio_copy,4);
 double value;
 if((ratio_bits&0x807fffffu)==0 && (ratio_bits&0x7f800000u)!=0)
  value=((int)((ratio_bits>>23)&255u)-127)*4096.0;
 else value=4096.0*log2((double)ratio);
 double rounded=nearbyint(value);
 int ok=!status&&isfinite(rounded)&&rounded>=-2147483648.0&&rounded<2147483648.0;
 if(fesetenv(&env))return -1;
 if(!ok)return -1;
 *out=(int32_t)rounded;return 0;
}

int ssx3_audio_source_pitch_2d(uint32_t requested,uint32_t default_rate,uint16_t cw,int32_t *out) {
 if(!out)return -1;
 int32_t value;
 if(ssx3_audio_source_pitch(requested,default_rate,cw,&value))return -1;
 if(value < -32767)value=-32767;
 if(value > 8191)value=8191;
 *out=value;return 0;
}
