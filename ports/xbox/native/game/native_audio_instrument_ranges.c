#include "native_audio_instrument_ranges.h"
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>

/* 190FB0 initializes these four fields anew for each FE-delimited
 * descriptor; 193940 compares the resulting bytes as signed values. */
int ssx3_audio_instrument_ranges_decode(struct ssx3_audio_instrument_ranges *out,
 const unsigned char *bank,size_t size,const unsigned char *header)
{
 if(!out||out->layers||out->count||!bank||!header||header<bank||
    (size_t)(header-bank)>size||size-(size_t)(header-bank)<4||
    header[0]!='P'||header[1]!='T'||header[2]!=7||header[3]!=0)return EINVAL;
 size_t at=(size_t)(header-bank)+4,count=0,capacity=0;
 struct ssx3_audio_instrument_range *layers=NULL;
 struct ssx3_audio_instrument_range initial={.key_max=127,.velocity_max=127,
  .root_note=60,.pan=64,.volume=127,.initial_level=127,.envelope_start=-1,.envelope_count=1,
  .sample={.sample_rate=24000,.channels=1,.codec=8,.version=2}};
 struct ssx3_audio_instrument_range current=initial;
 uint32_t offsets[6]={0};
 size_t envelope_at=0;int has_envelope=0;
 size_t modulation_at[2]={0};unsigned modulation_present=0;
 for(;;){
  if(at==size)goto invalid;
  unsigned tag=bank[at++];
  if(tag==0xfc||tag==0xfd)continue;
  if(tag==0xfe||tag==0xff){
   for(unsigned i=0;i<2;i++)if(modulation_present&(1u<<i)){
    size_t n=i?current.pitch_period:current.gain_period;
    if(!n)n=1;
    /* Gain's random divisor is its signed random flag (1937D1),
     * whereas pitch uses its unsigned period (1937EE). */
    if(!i&&current.gain_random_phase<0)n=256;
    else if(!i&&(size_t)current.gain_random_phase>n)n=(uint8_t)current.gain_random_phase;
    if(i&&current.pitch_random_phase&&!current.pitch_period)goto invalid;
    if(modulation_at[i]>size||n>size-modulation_at[i])goto invalid;
    struct ssx3_audio_gain_table *table=i?&current.pitch_modulation:&current.gain_modulation;
    *table=(struct ssx3_audio_gain_table){.entries=(const int8_t *)(bank+modulation_at[i]),.count=n};
   }
   if(current.envelope_count<=0)goto invalid;
   size_t envelope_count=(uint8_t)current.envelope_count;
   if(has_envelope&&(envelope_at>size||envelope_count>(size-envelope_at)/8))goto invalid;
   if(!has_envelope&&envelope_count!=1)goto invalid;
   current.envelope=calloc(envelope_count,sizeof *current.envelope);
   if(!current.envelope)goto nomem;
   if(!has_envelope){current.envelope[0].duration=INT32_MAX;current.envelope[0].value=127;}
   else for(size_t i=0;i<envelope_count;i++){
    const unsigned char *q=bank+envelope_at+i*8;
    uint32_t duration=(uint32_t)q[0]|(uint32_t)q[1]<<8|(uint32_t)q[2]<<16|(uint32_t)q[3]<<24;
    uint32_t value=(uint32_t)q[4]|(uint32_t)q[5]<<8|(uint32_t)q[6]<<16|(uint32_t)q[7]<<24;
    current.envelope[i].duration=(int32_t)duration;current.envelope[i].value=(int32_t)value;
   }
   if(current.sample.channels>6||
      (current.sample.flags!=0&&(current.sample.flags&0x14u)==0)){free(current.envelope);goto invalid;}
   for(unsigned i=0;i<current.sample.channels;i++){
    if(offsets[i]>=size){free(current.envelope);goto invalid;}
    current.sample.channel[i]=bank+offsets[i];
   }
   if(count==capacity){
    size_t next=capacity?capacity*2:4;
    if(next<capacity||next>SIZE_MAX/sizeof *layers){free(current.envelope);goto nomem;}
    void *p=realloc(layers,next*sizeof *layers);
    if(!p){free(current.envelope);goto nomem;}layers=p;capacity=next;
   }
   layers[count++]=current;
   if(tag==0xff){out->layers=layers;out->count=count;return 0;}
   current=initial;
   has_envelope=0;envelope_at=0;
   modulation_present=0;modulation_at[0]=modulation_at[1]=0;
   for(unsigned i=0;i<6;i++)offsets[i]=0;
   continue;
  }
  if(at==size)goto invalid;
  size_t length=bank[at++];
  if(length==255){
   if(size-at<4)goto invalid;
   uint32_t n=(uint32_t)bank[at]<<24|(uint32_t)bank[at+1]<<16|
              (uint32_t)bank[at+2]<<8|bank[at+3];
   at+=4;length=n;
  }
  if(length>size-at)goto invalid;
  if(tag==0x14){if(current.notification_count==4)goto invalid;
   current.notifications[current.notification_count].data=bank+at;
   current.notifications[current.notification_count++].size=length;}
  if(tag==0x12||tag==0x17||
     tag==0x98||tag==0x99||tag==0x9a||tag==0x9b||tag==0xa4||tag==0xa5)
   current.unsupported_modulation=1;
  if((tag>=1&&tag<=4)||tag==6||tag==7||tag==8||tag==9||tag==10||(tag>=12&&tag<=17)||tag==0x13||tag==0x3f||tag==0x40||(tag>=0x47&&tag<=0x4e)||tag==0x19||tag==0x1a||(tag>=0x26&&tag<=0x2a)||(tag>=0x1c&&tag<=0x24)||tag==0x80||
     tag==0x82||tag==0x84||tag==0x85||tag==0x86||tag==0x87||tag==0x8c||tag==0xa0||
     tag==0x88||tag==0x89||tag==0x94||tag==0x95||tag==0xa2||tag==0xa3){
   /* 1957A0 leaves its numeric result unchanged for longer fields; the
    * admitted native asset domain must not depend on that stale value. */
   if(length>4)goto invalid;
   uint32_t value=0;
   for(size_t i=0;i<length;i++)value=value<<8|bank[at+i];
   if(length&&length<4&&(bank[at]&0x80))value|=UINT32_MAX<<(length*8);
   int8_t v=(int8_t)(uint8_t)value;
   if(tag==0x1a)current.sample.loop_byte_offset[0]=value;
   else if(tag>=0x26&&tag<=0x2a)current.sample.loop_byte_offset[tag-0x25]=value;
   /* 191361 and 19151C..19155D publish these controller/modulation
    * inputs. Their live update owners are not admitted by this decoder. */
   if(value&&(tag==0x3f||tag==0x40||tag==0x4d||tag==0x4e))current.unsupported_modulation=1;
   if(tag>=0x47&&tag<=0x4c)current.channel_pan_offset[tag-0x47]=(int16_t)(uint16_t)value;
   switch(tag){case 1:current.key_min=v;break;case 2:current.key_max=v;break;
    case 3:current.velocity_min=v;break;case 4:current.velocity_max=v;break;
    case 6:current.priority=v;break;
    case 7:current.root_note=v;break;case 8:current.envelope_start=v;break;
    case 9:current.envelope_count=v;break;case 10:current.pitch_bend_range=v;break;case 12:current.pan=v;break;
    case 13:current.pan_random=v;break;case 14:current.volume=v;break;
    case 15:current.volume_random=v;break;case 16:current.pitch_cents=(int16_t)(uint16_t)value;break;
    case 17:current.pitch_random=(int16_t)(uint16_t)value;break;
    case 0x13:current.send_level=v;break;
    case 0x24:current.group_pitch_random=(int16_t)(uint16_t)value;break;
    case 0x1c:current.initial_level=v;break;
    case 0x1d:case 0x20:{unsigned i=tag==0x20;
     int64_t target=(int64_t)at+(int32_t)value;
     if(target<0||(uint64_t)target>size)goto invalid;
     modulation_at[i]=(size_t)target;modulation_present|=1u<<i;break;}
    case 0x1e:current.gain_period=(uint8_t)value;break;
    case 0x1f:current.gain_random_phase=v;break;
    case 0x21:current.pitch_period=(uint8_t)value;break;
    case 0x22:current.pitch_modulation_depth=(int16_t)(uint16_t)value;break;
    case 0x23:current.pitch_random_phase=v;break;
    case 0x19:{int64_t target=(int64_t)at+(int32_t)value;
     if(target<0||(uint64_t)target>size)goto invalid;
     envelope_at=(size_t)target;has_envelope=1;break;}
    case 0x80:current.sample.version=(uint8_t)value;break;
    case 0x82:current.sample.channels=(uint8_t)value;break;
    case 0x84:current.sample.sample_rate=(uint16_t)value;break;
    case 0x85:current.sample.frames=value;break;
    case 0x86:current.sample.loop_start=(int32_t)value;break;
    case 0x87:current.sample.loop_end=(int32_t)value;break;
    /* 1914CA publishes the same PT07 cell as the 197210 family request. */
    case 0x8c:current.sample.flags=(uint16_t)value;current.capability_request=(uint16_t)value;break;
    case 0xa0:current.sample.codec=(uint8_t)value;break;
    case 0x88:offsets[0]=value;break;case 0x89:offsets[1]=value;break;
    case 0x94:offsets[2]=value;break;case 0x95:offsets[3]=value;break;
    case 0xa2:offsets[4]=value;break;case 0xa3:offsets[5]=value;break;}
  }
  at+=length;
 }
invalid:
 for(size_t i=0;i<count;i++)free(layers[i].envelope);
 free(layers);return EINVAL;
nomem:
 for(size_t i=0;i<count;i++)free(layers[i].envelope);
 free(layers);return ENOMEM;
}
