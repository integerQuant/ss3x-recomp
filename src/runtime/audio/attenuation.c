#include "runtime/audio/attenuation.h"
#include <string.h>
static uint32_t clamp_cb(uint32_t v) {
 if (v & 0x80000000u) return v < (uint32_t)-10000 ? (uint32_t)-10000 : v;
 return 0;
}
int ssx3_sdk_attenuation_259978(const ssx3_sdk_attenuation_input *in, ssx3_sdk_attenuation_lane out[6][8]) {
 ssx3_sdk_attenuation_lane tmp[6][8]={0};
 uint32_t base=0, send67=0, send89=0, send2=0, send10=0;
 if (!in || !out || !in->voice_count || in->voice_count>6 ||
     in->route_count>8 || in->has_3d<0 || in->has_3d>1) return -1;
 uint32_t selected=(in->route_count/in->voice_count)*in->voice_count;
 for (unsigned j=0;j<selected;j++) if(in->route[j]>=32) return -1;
 if(in->has_3d) {
  base=clamp_cb((uint32_t)in->d3_04+(uint32_t)in->d3_08);
  send67=clamp_cb((uint32_t)in->d3_1c+(uint32_t)in->d3_14+(uint32_t)in->d3_0c+base);
  send89=clamp_cb((uint32_t)in->d3_1c+(uint32_t)in->d3_10+base);
  send2=clamp_cb((uint32_t)in->d3_1c+(uint32_t)in->d3_18+(uint32_t)in->d3_0c+base);
  send10=clamp_cb((uint32_t)in->d3_20+base);
 }
 uint32_t per=in->route_count/in->voice_count;
 for(unsigned row=0;row<in->voice_count;row++) for(unsigned j=0;j<8;j++) {
  uint32_t bin=in->route[j], value=0xfffu;
  if(j>=row*per && j<(row+1)*per) {
   value=0u-((uint32_t)in->bin_attenuation[bin]+(uint32_t)in->master);
   if(in->has_3d) {
    uint32_t term=bin==2?send2:bin<6?base:bin<8?send67:bin<10?send89:bin==10?send10:base;
    value-=term;
   }
   value=(value<<6)/100u;
   if(value>0xfffu)value=0xfffu;
  }
  tmp[row][j].bin=(uint8_t)bin;
  tmp[row][j].attenuation=(uint16_t)value;
 }
 memcpy(out,tmp,sizeof tmp);
 return 0;
}
