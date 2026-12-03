#include "native_music_header.h"
#include <stdbool.h>
#include <string.h>

static uint32_t le32(const uint8_t *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint32_t be_value(const uint8_t *p,size_t n)
{
 uint32_t value=0;for(size_t i=0;i<n;i++)value=(value<<8)|p[i];
 if(n&&n<4&&(p[0]&0x80u))value|=UINT32_MAX<<(n*8u);
 return value;
}
enum ssx3_native_music_header_result ssx3_native_music_header_decode(
 struct ssx3_native_music_header *out,const uint8_t *chunk,size_t bytes)
{
 if(!out||!chunk||bytes<12||memcmp(chunk,"SCHl",4))return SSX3_MUSIC_HEADER_INVALID;
 uint32_t length=le32(chunk+4);if(length<12||length>bytes)return SSX3_MUSIC_HEADER_TRUNCATED;
 bool gstr=length>=16&&!memcmp(chunk+8,"GSTR",4);
 if(!gstr&&(chunk[8]!='P'||chunk[9]!='T'))return SSX3_MUSIC_HEADER_UNSUPPORTED;
 /* 1974F0 uses its own defaults and consumes tags after GSTR plus its
  * four-byte version. 18FFB0 uses this format to read SCDl words big-endian. */
 struct ssx3_native_music_header result={.sample_rate=gstr?48000:24000,.channels=1,
  .codec=gstr?10:8,.mode=gstr?3:0,.flags=gstr?4:0,.packet_big_endian=gstr};
 size_t at=gstr?16:12;uint32_t last=0;bool ended=false;
 while(at<length){
  uint8_t tag=chunk[at++];if(tag==0xfcu)continue;if(tag==0xffu){ended=true;break;}
  if(tag==0xfeu&&gstr){ended=true;break;}
  if(tag==0xfdu||tag==0xfeu)continue;
  if(at>=length)return SSX3_MUSIC_HEADER_TRUNCATED;
  size_t n=chunk[at++];
  if(n==255){if(length-at<4)return SSX3_MUSIC_HEADER_TRUNCATED;n=be_value(chunk+at,4);at+=4;}
  if(n>length-at)return SSX3_MUSIC_HEADER_TRUNCATED;
  if(n<=4)last=be_value(chunk+at,n);
  switch(tag){
   case 0x06:if(!gstr)result.platform=(uint8_t)last;break;
   case 0x0a:if(!gstr)result.auxiliary_0a=(uint8_t)last;break;
   case 0x13:if(!gstr)result.auxiliary_13=(uint8_t)last;break;
   case 0x80:if(!gstr)result.mode=(uint8_t)last;break;
   case 0x82:result.channels=(uint8_t)last;break;
   case 0x84:result.sample_rate=(uint16_t)last;break;
   case 0x85:result.sample_count=last;break;
   case 0x8c:if(!gstr)result.flags=(uint16_t)last;break;
   case 0xa0:result.codec=(uint8_t)last;break;
   case 0x9c:case 0x9d:case 0x9e:case 0x9f:case 0xa6:case 0xa7:{
    unsigned index=tag<=0x9f?tag-0x9c:tag-0xa6+4;if(!gstr)memcpy(&result.channel_delta[index],&last,4);break;}
   /* These tags allocate/copy channel arrays in 1945D0. Their native
    * consumer and ownership must be admitted before accepting them. */
   case 0x14:case 0x98:case 0x99:case 0x9a:case 0x9b:case 0xa4:case 0xa5:
    return SSX3_MUSIC_HEADER_UNSUPPORTED;
   default:break;
  }
  at+=n;
 }
 if(!ended)return SSX3_MUSIC_HEADER_TRUNCATED;
 if(!result.channels||result.channels>6||!result.sample_rate)return SSX3_MUSIC_HEADER_INVALID;
 *out=result;return SSX3_MUSIC_HEADER_OK;
}
