#include "native_audio_pt07.h"
#include <string.h>
/* 1983D0 signed big-endian integer construction for lengths 1..4. */
static uint32_t number(const unsigned char *p,unsigned n)
{
 uint32_t value=0;for(unsigned i=0;i<n;i++)value=(value<<8)|p[i];
 if(n&&n<4&&(p[0]&0x80u))value|=UINT32_MAX<<(n*8);
 return value;
}
int ssx3_audio_pt07_decode(struct ssx3_audio_sample_description *out,
 const unsigned char *bank,size_t bytes,const unsigned char *header)
{
 if(!out||!bank||!header||header<bank||(size_t)(header-bank)>bytes||bytes-(size_t)(header-bank)<4||
    header[0]!='P'||header[1]!='T'||header[2]!=7||header[3]!=0)return 0;
 struct ssx3_audio_sample_description result={.sample_rate=24000,.channels=1,.codec=8,.version=2};
 uint32_t offsets[6]={0};size_t at=(size_t)(header-bank)+4;int ended=0;
 while(at<bytes){
  unsigned tag=bank[at++];if(tag==0xfc||tag==0xfd||tag==0xfe)continue;
  if(tag==0xff){ended=1;break;}
  if(at==bytes)return 0;size_t length=bank[at++];
  if(length==255){if(bytes-at<4)return 0;length=(size_t)number(bank+at,4);at+=4;}
  if(length>bytes-at)return 0;
  int known=tag==0x80||tag==0x82||tag==0x84||tag==0x85||tag==0x86||tag==0x87||tag==0x8c||tag==0xa0||
   tag==0x88||tag==0x89||tag==0x94||tag==0x95||tag==0xa2||tag==0xa3;
  if(known&&length>4)return 0;
  uint32_t v=known?number(bank+at,(unsigned)length):0;
  switch(tag){case 0x80:result.version=(uint8_t)v;break;case 0x82:result.channels=(uint8_t)v;break;
   case 0x84:result.sample_rate=(uint16_t)v;break;case 0x85:result.frames=v;break;
   case 0x86:result.loop_start=(int32_t)v;break;case 0x87:result.loop_end=(int32_t)v;break;
   case 0x8c:result.flags=(uint16_t)v;break;case 0xa0:result.codec=(uint8_t)v;break;
   case 0x88:offsets[0]=v;break;case 0x89:offsets[1]=v;break;case 0x94:offsets[2]=v;break;
   case 0x95:offsets[3]=v;break;case 0xa2:offsets[4]=v;break;case 0xa3:offsets[5]=v;break;
  }
  at+=length;
 }
 if(!ended||result.channels>6||((result.flags&0x14u)==0&&result.flags!=0))return 0;
 for(unsigned i=0;i<result.channels;i++){
  if(offsets[i]>=bytes)return 0;result.channel[i]=bank+offsets[i];
 }
 *out=result;return 1;
}
