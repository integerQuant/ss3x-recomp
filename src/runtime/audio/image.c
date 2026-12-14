#include "runtime/audio/image.h"
#include <string.h>
static uint32_t word(const uint8_t*p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void put32(uint8_t*p,uint32_t x){p[0]=(uint8_t)x;p[1]=(uint8_t)(x>>8);p[2]=(uint8_t)(x>>16);p[3]=(uint8_t)(x>>24);}
static int32_t signed24(uint32_t x){return (int32_t)((x&0xffffffu)^0x800000u)-0x800000;}
static uint32_t limit24(int64_t x){if(x>0x7fffff)x=0x7fffff;if(x< -0x800000)x= -0x800000;return (uint32_t)x&0xffffffu;}
static int mix_index(uint32_t x,unsigned *n){
 if(x>=0xc00&&x<0x1000)x+=0x800;
 if(x<0x1400||x>=0x1800||((x-0x1400)&31))return 0;
 *n=(x-0x1400)/32;return 1;
}
static int overlap(const void*a,size_t na,const void*b,size_t nb){
 uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;
 if(na>UINTPTR_MAX-x||nb>UINTPTR_MAX-y)return 1;
 return x<y+nb&&y<x+na;
}
int native_audio_image_decode(const uint8_t*image,size_t bytes,const uint8_t*original,size_t original_bytes,native_audio_image_result*out){
 if(!image||!original||!out||bytes!=NATIVE_AUDIO_IMAGE_BYTES||original_bytes!=NATIVE_AUDIO_IMAGE_BYTES)return -1;
 if(overlap(out,sizeof *out,image,bytes)||overlap(out,sizeof *out,original,original_bytes))return -1;
 /* This native graph is qualified for the authenticated initial image.
  * Reject all changes, including pointer and descriptor data whose aliasing
  * or evolution has not been modeled. */
 if(memcmp(image,original,NATIVE_AUDIO_IMAGE_BYTES))return -1;
 if(word(image+0x800)!=0||word(image+0x804)!=0x4bc||word(image+0x808)!=0x1b08||word(image+0x80c)!=0x60a||word(image+0x814)!=0||
 word(image+0x3330)!=1||word(image+0x3334)!=0x5d000||word(image+0x3338)!=0x818||word(image+0x333c)!=0x12ec||word(image+0x3340)!=0x1b08||word(image+0x3344)!=0x8a8||word(image+0x3350)!=0xc000||word(image+0x3354)!=0x5cc60)return -1;
 uint32_t x[554];for(unsigned i=0;i<554;i++){x[i]=word(image+0x1b08+4*i);if(x[i]>0xffffffu)return -1;}
 if(x[4]!=2||x[5]!=x[6]||x[11]<0x80||x[11]+31u*16u>0x1000u)return -1;
 native_audio_image_result r;memset(&r,0,sizeof r);memcpy(r.parameters,image+0x1b08,sizeof r.parameters);
 if(!mix_index(x[5],&r.route.send))return -1;
 for(unsigned i=0;i<4;i++){
  if(!mix_index(x[7+i],&r.route.returns[i])||r.route.returns[i]==r.route.send)return -1;
  for(unsigned j=0;j<i;j++)if(r.route.returns[i]==r.route.returns[j])return -1;
 }
 native_audio_effect_config*c=&r.effect;uint64_t total=0;
 for(unsigned i=0;i<14;i++){
  uint32_t size=x[0x2b+2*i]+1u;
  if(!size||(size&15u))return -1;
  c->delay_frames[i]=size/4;total+=size;
 }
 if(x[0]>0x7fffff||total>x[1]||(uint64_t)x[0]+total>0x7fffffu)return -1;
 uint32_t delay[31];for(unsigned i=0;i<5;i++)delay[i]=x[0x46+i];
 for(unsigned i=0;i<8;i++)delay[5+i]=limit24((int64_t)signed24(x[0x4b])+signed24(x[0x93+i]));
 for(unsigned i=0;i<8;i++)delay[13+i]=x[0x4c+i];
 for(unsigned i=0;i<4;i++)delay[21+i]=x[0x54+i];
 for(unsigned i=0;i<4;i++)delay[25+i]=x[0x9b+i];
 delay[29]=delay[30]=x[0x58];
 for(unsigned i=0;i<31;i++){if(signed24(delay[i])<0)return -1;c->tap_delay_frames[i]=((delay[i]+15u)&~15u)/4;}
 for(unsigned i=0;i<8;i++)c->cross_gain[i]=signed24(x[0x59+i]);
 for(unsigned i=0;i<2;i++)c->wet[i]=signed24(x[0x61+i]);
 for(unsigned i=0;i<6;i++)c->output_mix[i]=signed24(x[0x63+i]);
 c->four_returns=x[0x69]==4;
 if(x[0x69]!=4&&x[0x69]!=2)return -1;
 int32_t *filters[10]={c->input_filter,c->stage_filter[0],c->stage_filter[1],c->stage_filter[2],c->feedback_filter[0],c->feedback_filter[1],c->feedback_filter[2],c->feedback_filter[3],c->output_filter[0],c->output_filter[1]};
 for(unsigned i=0;i<10;i++){unsigned k=0x6a+3*i;if(x[k])return -1;filters[i][0]=signed24(x[k+1]);filters[i][1]=signed24(x[k+2]);}
 for(unsigned i=0;i<7;i++)c->mix_coeff[i]=signed24(x[0x88+i]);
 for(unsigned i=0;i<4;i++)c->cross_mix[i]=signed24(x[0x8f+i]);
 /* Original first-use initialization publishes this CPU-visible prefix:
  * flag, contiguous work pointers, and cumulative delay-line locations.
  * Later scratch descriptor/counter fields remain private native state. */
 put32(r.parameters+4*4,x[4]|1u);
 for(unsigned i=0;i<31;i++)put32(r.parameters+4*(11+i),x[11]+i*16u);
 uint32_t position=x[0];
 for(unsigned i=0;i<14;i++){put32(r.parameters+4*(0x2a+2*i),position);position+=c->delay_frames[i]*4;}
 *out=r;return 0;
}
