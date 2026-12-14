#include "audio/mixer/software_output.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <limits.h>
#include <string.h>

int ssx3_native_software_output(float *const buses[],unsigned channels,size_t frames,int16_t *output,size_t output_samples)
{
 if(!buses||!output||(channels!=2&&channels!=4&&channels!=6)||frames>512||output_samples<frames*channels)return EINVAL;
 for(unsigned c=0;c<channels;c++)if(!buses[c])return EINVAL;
 static const unsigned map2[2]={1,0},map4[4]={3,0,2,1},map6[6]={4,1,0,5,3,2};
 const unsigned *map=channels==2?map2:channels==4?map4:map6;
 int16_t converted[6][512];
 for(unsigned c=0;c<channels;c++)for(size_t i=0;i<frames;i++){
  float x=ssx3_native_original_add_f32(buses[c][i],12582912.0f);
  buses[c][i]=x;uint32_t bits;memcpy(&bits,&x,sizeof(bits));uint32_t low=bits&0xfffffu;
  uint32_t value=low;
  if(low>0x7fffu&&low<0xf8000u)value=low<0x80000u?0x7fffu:0x8000u;
  uint16_t raw=(uint16_t)value;memcpy(&converted[c][i],&raw,sizeof(raw));
 }
 for(size_t i=0;i<frames;i++)for(unsigned c=0;c<channels;c++)output[i*channels+c]=converted[map[c]][i];
 return 0;
}
