#include "native_audio_eaxa.h"
#include <stdint.h>
#include <string.h>

#include <xmmintrin.h>

/* The original table rows at 309918 are signed nibbles multiplied by these
 * exact powers of two. All products are exact; constructing a lookup value
 * therefore introduces no additional floating-point exception. */
static float nibble_value(unsigned scale, unsigned bits)
{
 static const float scale_factor[16]={4096.0f,2048.0f,1024.0f,512.0f,
  256.0f,128.0f,64.0f,32.0f,16.0f,8.0f,4.0f,2.0f,1.0f,0.0f,0.0f,0.0f};
 /* The original final three table rows are positive-zero initialized. */
 if(scale>=13u)return 0.0f;
 int value=bits<8u?(int)bits:(int)bits-16;
 return (float)value*scale_factor[scale];
}
/* Indexed original loads intentionally allow all four-bit predictor values.
 * Indices beyond the four coefficients address the following table entries. */
static float first_coefficient(unsigned predictor)
{
 static const float first[4]={0.0f,0.9375f,1.796875f,1.53125f};
 static const float second[4]={0.0f,0.0f,-0.8125f,-0.859375f};
 if(predictor<4u)return first[predictor];
 if(predictor<8u)return second[predictor-4u];
 return nibble_value(0,predictor-8u);
}
static float second_coefficient(unsigned predictor)
{
 static const float second[4]={0.0f,0.0f,-0.8125f,-0.859375f};
 return predictor<4u?second[predictor]:nibble_value(0,predictor-4u);
}
static int16_t big_endian_i16(const uint8_t *p)
{
 uint16_t x=(uint16_t)((uint16_t)p[0]<<8)|p[1];
 return (int16_t)(x<0x8000u?(int32_t)x:(int32_t)x-65536);
}
/* A frame extent was admitted by the owning operation before this call. */
static const uint8_t *decode_one(struct ssx3_native_eaxa_history *history,
 const uint8_t *p,float out[28])
{
 __m128 latest=_mm_set_ss(history->latest),previous=_mm_set_ss(history->previous);
 if(*p==0xeeu){
  latest=_mm_set_ss((float)big_endian_i16(p+1));
  previous=_mm_set_ss((float)big_endian_i16(p+3));
  for(unsigned i=0;i<28;i++)out[i]=(float)big_endian_i16(p+5+2*i);
  p+=61;
 } else {
  unsigned predictor=p[0]>>4,scale=p[0]&15u;
  __m128 first=_mm_set_ss(first_coefficient(predictor));
  __m128 second=_mm_set_ss(second_coefficient(predictor));
  __m128 current=latest;
  for(unsigned i=0;i<14;i++){
   __m128 a=_mm_set_ss(nibble_value(scale,p[1+i]>>4));
   __m128 b=_mm_set_ss(nibble_value(scale,p[1+i]&15u));
   current=_mm_mul_ss(current,first);
   previous=_mm_mul_ss(previous,second);
   current=_mm_add_ss(current,a);
   latest=_mm_mul_ss(latest,second);
   current=_mm_add_ss(current,previous);
   _mm_store_ss(&out[2*i],current);previous=current;
   current=_mm_mul_ss(current,first);
   current=_mm_add_ss(current,b);
   current=_mm_add_ss(current,latest);
   latest=current;_mm_store_ss(&out[2*i+1],current);
  }
  p+=15;
 }
 _mm_store_ss(&history->latest,latest);_mm_store_ss(&history->previous,previous);
 return p;
}
enum ssx3_native_eaxa_result ssx3_native_eaxa_decode(
 struct ssx3_native_eaxa_history *history,const uint8_t *input,size_t bytes,
 size_t frames,float *output,size_t capacity,size_t *consumed)
{
 if(!history||!consumed||(frames&&(!input||!output))||frames>SIZE_MAX/28u||capacity<frames*28u)
  return SSX3_NATIVE_EAXA_INVALID;
 size_t at=0;
 for(size_t i=0;i<frames;i++){
  if(at>=bytes)return SSX3_NATIVE_EAXA_TRUNCATED;
  size_t length=input[at]==0xeeu?61u:15u;
  if(length>bytes-at)return SSX3_NATIVE_EAXA_TRUNCATED;
  at+=length;
 }
 const uint8_t *p=input;float *out=output;
 for(size_t frame=0;frame<frames;frame++)p=decode_one(history,p,out+frame*28u);
 *consumed=at;return SSX3_NATIVE_EAXA_OK;
}


static int16_t little_endian_i16(const uint8_t *p)
{
 uint16_t x=(uint16_t)p[0]|(uint16_t)p[1]<<8;
 return (int16_t)(x<0x8000u?(int32_t)x:(int32_t)x-65536);
}
enum ssx3_native_eaxa_result ssx3_native_eaxa_channel_open(
 struct ssx3_native_eaxa_channel *channel,const uint8_t *block,size_t bytes,size_t samples,bool has_history)
{
 if(!channel||!block||samples>SIZE_MAX-27u)return SSX3_NATIVE_EAXA_INVALID;
 if(channel->remaining)return SSX3_NATIVE_EAXA_BUSY;
 size_t prefix=has_history?4u:0u;
 if(bytes<prefix)return SSX3_NATIVE_EAXA_TRUNCATED;
 size_t cached=channel->pending_count-channel->pending_at;
 size_t needed=samples>cached?samples-cached:0;
 size_t frames=(needed+27u)/28u,at=prefix;
 for(size_t i=0;i<frames;i++){
  if(at>=bytes)return SSX3_NATIVE_EAXA_TRUNCATED;
  size_t length=block[at]==0xeeu?61u:15u;
  if(length>bytes-at)return SSX3_NATIVE_EAXA_TRUNCATED;
  at+=length;
 }
 struct ssx3_native_eaxa_channel value=*channel;
 value.next=block+prefix;value.remaining=samples;
 if(has_history){value.history.latest=(float)little_endian_i16(block);
  value.history.previous=(float)little_endian_i16(block+2);}
 *channel=value;return SSX3_NATIVE_EAXA_OK;
}
enum ssx3_native_eaxa_result ssx3_native_eaxa_channel_pull(
 struct ssx3_native_eaxa_channel *channel,float *output,size_t requested,size_t capacity,size_t *actual)
{
 if(!channel||!actual)return SSX3_NATIVE_EAXA_INVALID;
 size_t count=requested<channel->remaining?requested:channel->remaining;
 if(capacity<count||(count&&!output))return SSX3_NATIVE_EAXA_INVALID;
 size_t done=0;
 while(done<count){
  if(channel->pending_at==channel->pending_count){
   channel->next=decode_one(&channel->history,channel->next,channel->pending);
   channel->pending_at=0;channel->pending_count=28;
  }
  size_t n=channel->pending_count-channel->pending_at;
  if(n>count-done)n=count-done;
  memcpy(output+done,channel->pending+channel->pending_at,n*sizeof(float));
  channel->pending_at+=(unsigned)n;done+=n;
 }
 channel->remaining-=count;*actual=count;return SSX3_NATIVE_EAXA_OK;
}

/* 18FFB0 resolves SCDl channel offsets relative to the end of the channel
 * table. 19BA8F reads LE histories according to mode and continuation. */
static uint32_t packet_le32(const uint8_t *p)
{
 return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
}
enum ssx3_native_eaxa_result ssx3_native_eaxa_packet_open_channels(
 struct ssx3_native_eaxa_packet *packet,const uint8_t *chunk,size_t bytes,bool continuation,unsigned channels,bool big_endian)
{
 if(!packet||!chunk||!channels||channels>6||bytes<12u+4u*channels||memcmp(chunk,"SCDl",4))return SSX3_NATIVE_EAXA_INVALID;
 uint32_t chunk_size=packet_le32(chunk+4);
 size_t base=12u+4u*channels;
 if(chunk_size<base||chunk_size>bytes)return SSX3_NATIVE_EAXA_TRUNCATED;
 uint32_t count_word=packet_le32(chunk+8);if(big_endian)count_word=__builtin_bswap32(count_word);
 uint32_t count=count_word&UINT32_C(0x7fffffff);
 if(!count)return SSX3_NATIVE_EAXA_EMPTY;
 struct ssx3_native_eaxa_packet value={0};
 value.sample_count=count;value.continuation=continuation;value.channels=channels;
 uint32_t offsets[6];
 for(unsigned ch=0;ch<channels;ch++){
  uint32_t offset=packet_le32(chunk+12+ch*4);if(big_endian)offset=__builtin_bswap32(offset);
  if(offset>(size_t)chunk_size-base)return SSX3_NATIVE_EAXA_TRUNCATED;
  offsets[ch]=offset;
 }
 for(unsigned ch=0;ch<channels;ch++){
  size_t begin=base+(size_t)offsets[ch],end=chunk_size;
  for(unsigned other=0;other<channels;other++)if(offsets[other]>offsets[ch]&&base+(size_t)offsets[other]<end)
   end=base+(size_t)offsets[other];
  value.blocks[ch]=chunk+begin;value.block_bytes[ch]=end-begin;
 }
 *packet=value;return SSX3_NATIVE_EAXA_OK;
}
enum ssx3_native_eaxa_result ssx3_native_eaxa_pt07_packet_open_channels(
 struct ssx3_native_eaxa_packet *packet,const uint8_t *chunk,size_t bytes,bool continuation,unsigned channels)
{return ssx3_native_eaxa_packet_open_channels(packet,chunk,bytes,continuation,channels,false);}
enum ssx3_native_eaxa_result ssx3_native_eaxa_pt07_packet_open(
 struct ssx3_native_eaxa_packet *packet,const uint8_t *chunk,size_t bytes,bool continuation)
{return ssx3_native_eaxa_pt07_packet_open_channels(packet,chunk,bytes,continuation,2);}

enum ssx3_native_eaxa_result ssx3_native_eaxa_packet_begin_channel(
 const struct ssx3_native_eaxa_packet *packet,unsigned channel,int32_t stream_mode,
 struct ssx3_native_eaxa_channel *state)
{
 if(!packet||channel>=packet->channels||!state||!packet->blocks[channel])return SSX3_NATIVE_EAXA_INVALID;
 /* 19B9F9 initializes the tested local before the per-channel loop;
  * 194150 writes its separate continuation output to a different local. */
 return ssx3_native_eaxa_channel_open(state,packet->blocks[channel],
   packet->block_bytes[channel],packet->sample_count,stream_mode<=2);
}
