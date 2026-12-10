#include "native_mesh_decode.h"
#include <string.h>
#include <stdint.h>

/* RNE integer conversion of a signed normalized source component, with no
 * floating-point operations or exceptions on the game thread. The pinned
 * NV2A reference maps the negative extra code to -1. Hardware last-bit
 * normalization remains to be qualified before this loader is activated. */
static inline float snorm_value(int32_t value,uint32_t denominator)
{
 uint32_t bits=0,sign=value<0?0x80000000u:0;
 uint32_t magnitude=value<0?(uint32_t)(-value):(uint32_t)value;
 if(magnitude>denominator)magnitude=denominator;
 if(magnitude){
  uint32_t numerator=magnitude;int exponent=0;
#if defined(__GNUC__) || defined(__clang__)
  unsigned shift=(unsigned)__builtin_clz(magnitude)-(unsigned)__builtin_clz(denominator);
  numerator<<=shift;exponent=-(int)shift;
  if(numerator<denominator){numerator<<=1;--exponent;}
#else
  while(numerator<denominator){numerator<<=1;--exponent;}
#endif
  uint64_t scaled=(uint64_t)numerator<<23;
  uint32_t significand=(uint32_t)(scaled/denominator),remainder=(uint32_t)(scaled%denominator);
  if((uint64_t)remainder*2u>denominator ||
     ((uint64_t)remainder*2u==denominator&&(significand&1u)))++significand;
  if(significand==(1u<<24)){significand>>=1;++exponent;}
  bits=sign|((uint32_t)(exponent+127)<<23)|(significand&0x7fffffu);
 }
 float result;memcpy(&result,&bits,sizeof result);return result;
}
static int32_t signed_field(uint32_t value,unsigned bits)
{
 uint32_t sign=1u<<(bits-1),mask=(1u<<bits)-1u;
 value&=mask;
 return (value&sign)?-(int32_t)((1u<<bits)-value):(int32_t)value;
}
int ssx3_native_mesh_decode_vertices(struct ssx3_vk_mesh_vertex *destination,
 size_t count,const unsigned char *first,size_t first_bytes,
 const unsigned char *morph,size_t morph_bytes,size_t morph_stride)
{
 if(!destination||!first||!morph||(morph_stride!=0&&morph_stride!=12)||
    count>SIZE_MAX/24||count*24>first_bytes||
    (count && (morph_bytes<12 || (morph_stride && count>(morph_bytes/12)))))return 0;
 for(size_t i=0;i<count;i++){
  const unsigned char *source=first+i*24,*delta=morph+i*morph_stride;
  uint32_t packed;uint16_t uv[2];
  memcpy(destination[i].position,source,12);memcpy(&packed,source+12,4);
  memcpy(uv,source+16,4);memcpy(&destination[i].palette_row,source+20,4);
  destination[i].normal[0]=snorm_value(signed_field(packed,11),1023);
  destination[i].normal[1]=snorm_value(signed_field(packed>>11,11),1023);
  destination[i].normal[2]=snorm_value(signed_field(packed>>22,10),511);
  destination[i].uv[0]=snorm_value(signed_field(uv[0],16),32767);
  destination[i].uv[1]=snorm_value(signed_field(uv[1],16),32767);
  memcpy(destination[i].morph_delta,delta,12);
 }
 return 1;
}
