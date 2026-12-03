#include "native_animation_segment.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

void ssx3_animation_segment_close(struct ssx3_animation_segment *segment)
{
 if(!segment)return;
 for(size_t i=0;i<segment->component_count;i++) {
  free(segment->components[i].integer_keys);free(segment->components[i].float_keys);
 }
 free(segment->components);memset(segment,0,sizeof *segment);
}
static uint16_t read16(const unsigned char *p)
{return (uint16_t)((uint16_t)p[0]|((uint16_t)p[1]<<8));}
static uint32_t read32(const unsigned char *p)
{return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static float packed_float(const unsigned char *p)
{
 uint32_t bits=((uint32_t)p[0]<<8)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<24);
 float result;memcpy(&result,&bits,sizeof result);return result;
}
static int advance(size_t *at,size_t amount,size_t length)
{if(*at>length||amount>length-*at)return 0;*at+=amount;return 1;}
enum ssx3_animation_decode_result ssx3_animation_segment_decode(
 struct ssx3_animation_segment *out,const void *data,size_t bytes,size_t frames)
{
 if(!out||out->components||out->component_count||!data||!bytes||!frames)
  return SSX3_ANIMATION_DECODE_INVALID;
 const unsigned char *p=data;size_t count=p[0];
 if(!count)return SSX3_ANIMATION_DECODE_INVALID;
 size_t header=1+(count+1)/2;if(header>bytes)return SSX3_ANIMATION_DECODE_INVALID;
 struct ssx3_animation_component *components=calloc(count,sizeof *components);
 if(!components)return SSX3_ANIMATION_DECODE_NOMEM;
 out->components=components;out->component_count=count;out->frame_count=frames;
 size_t types[4]={0};
 for(size_t i=0;i<count;i++) {
  unsigned type=(i&1)?(p[1+i/2]&15u):(p[1+i/2]>>4);
  if(type>9)goto invalid;
  components[i].kind=(uint8_t)type;
  if(type>=6)types[type-6]++;
 }
 size_t at=header;
 for(size_t i=0;i<count;i++) {
  unsigned type=components[i].kind;
  unsigned coefficients=type==1?1:type==2?2:type==3?3:type==4?4:type==5?3:
                        (type>=6&&type<=8)?2:0;
  for(unsigned j=0;j<coefficients;j++) {
   if(!advance(&at,3,bytes))goto invalid;
   components[i].coefficients[j]=packed_float(p+at-3);
  }
  if(type==5) {
   if(!advance(&at,2,bytes))goto invalid;
   components[i].coefficients[3]=(float)read16(p+at-2);
  }
 }
 if(types[1]&&frames<2)goto invalid;
 size_t half=frames/2+1;
 if((types[0]&&frames>SIZE_MAX/types[0])||(types[1]&&half>SIZE_MAX/types[1])||
    (types[2]&&frames>SIZE_MAX/types[2]/2)||(types[3]&&frames>SIZE_MAX/types[3]/4))goto invalid;
 size_t start8=at;if(!advance(&at,types[0]*frames,bytes))goto invalid;
 size_t start_half=at;if(!advance(&at,types[1]*half,bytes))goto invalid;
 /* 20FFA0 aligns offsets relative to this segment, not the containing
  * file. Its 32-bit stream adds the low two bits after 16-bit alignment.
  * Pointer formation alone reads no padding: require the
  * gap only when a later stream actually has backing to read. */
 if((types[2]||types[3])&&!advance(&at,at&1u,bytes))goto invalid;
 size_t start16=at;if(!advance(&at,types[2]*frames*2,bytes))goto invalid;
 if(types[3]&&!advance(&at,at&3u,bytes))goto invalid;
 size_t start32=at;if(!advance(&at,types[3]*frames*4,bytes))goto invalid;
 size_t ordinal[4]={0};
 for(size_t i=0;i<count;i++) {
  struct ssx3_animation_component *c=&components[i];
  if(c->kind<6)continue;
  unsigned group=c->kind-6;size_t index=ordinal[group]++;
  size_t n=group==1?half:frames;
  /*20F970's shared interpolation branch reads the next full-rate key
   * even when its fraction is zero (e.g. final frame29, half frame14.5).
   *20FFA0 retains pointers into the entire owned asset, so that next cell
   * can belong to the following encoded stream. Preserve its REAL bytes
   * at this decode boundary; never invent an endpoint duplicate or zero.
   * Missing backing still leaves the sampler's ordinary bounds refusal. */
  size_t starts[4]={start8,start_half,start16,start32};
  size_t width=group<2?1:group==2?2:4,stride=types[group]*width;
  c->stream_offset=starts[group]+index*width;c->stream_stride=stride;c->stream_width=(unsigned)width;
  size_t last=starts[group]+((n-1)*types[group]+index)*width;
  if(group!=1&&stride<=bytes-last&&width<=bytes-last-stride)++n;
  c->key_count=n;
  if(group==3) {
   if(n>SIZE_MAX/sizeof(float))goto invalid;
   c->float_keys=malloc(n*sizeof(float));if(!c->float_keys)goto nomem;
   for(size_t j=0;j<n;j++) {uint32_t bits=read32(p+start32+(j*types[group]+index)*4);memcpy(&c->float_keys[j],&bits,4);}
  } else {
   if(n>SIZE_MAX/sizeof(uint16_t))goto invalid;
   c->integer_keys=malloc(n*sizeof(uint16_t));if(!c->integer_keys)goto nomem;
   for(size_t j=0;j<n;j++) {
    size_t k=j*types[group]+index;
    c->integer_keys[j]=group==0?p[start8+k]:group==1?p[start_half+k]:read16(p+start16+k*2);
   }
  }
 }
 return SSX3_ANIMATION_DECODE_OK;
nomem:ssx3_animation_segment_close(out);return SSX3_ANIMATION_DECODE_NOMEM;
invalid:ssx3_animation_segment_close(out);return SSX3_ANIMATION_DECODE_INVALID;
}
