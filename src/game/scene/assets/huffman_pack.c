#include "scene/assets/huffman_pack.h"
#include <stdint.h>
#include <string.h>
#include <errno.h>

struct packed_bits {const unsigned char *data;size_t size,byte;unsigned bit;};
static int bits(struct packed_bits *b,unsigned count,uint32_t *out)
{
 if(count>32)return EINVAL;
 uint32_t value=0;
 while(count--){if(b->byte>=b->size)return EILSEQ;
  value=(value<<1)|((b->data[b->byte]>>(7-b->bit))&1u);
  if(++b->bit==8){b->bit=0;++b->byte;}}
 *out=value;return 0;
}
static int number(struct packed_bits *b,uint32_t *out)
{
 uint32_t value;int e=bits(b,1,&value);if(e)return e;
 if(value){e=bits(b,2,&value);if(!e)*out=value;return e;}
 unsigned width=3;
 for(;;){e=bits(b,1,&value);if(e)return e;if(value)break;if(++width>31)return EILSEQ;}
 e=bits(b,width,&value);if(e)return e;
 uint64_t decoded=(UINT64_C(1)<<width)+value-4;
 if(decoded>UINT32_MAX)return EILSEQ;*out=(uint32_t)decoded;return 0;
}
static uint32_t be24(const unsigned char *p)
{return ((uint32_t)p[0]<<16)|((uint32_t)p[1]<<8)|p[2];}
int ssx3_huffman_pack_decode(const void *source,size_t size,void *destination,size_t capacity,size_t *written)
{
 if(!source||!destination||!written)return EINVAL;*written=0;
 const unsigned char *src=source;unsigned char *dst=destination;
 if(size<5||src[1]!=0xfb)return EILSEQ;
 unsigned kind=src[0]&0xfeu;if(kind!=0x30&&kind!=0x32&&kind!=0x34)return ENOTSUP;
 size_t start=(src[0]&1u)?5:2;if(size-start<3)return EILSEQ;
 size_t expected=be24(src+start);start+=3;if(expected>capacity)return EOVERFLOW;
 struct packed_bits input={.data=src,.size=size,.byte=start};uint32_t escape;
 int e=bits(&input,8,&escape);if(e)return e;
 uint32_t counts[17]={0},first[17]={0},offset[17]={0},total=0,code=0;unsigned max=0;
 for(unsigned width=1;width<=16;){
  uint32_t count;e=number(&input,&count);if(e)return e;
  code*=2;first[width]=code;offset[width]=total;
  if(count>256-total||count>(UINT32_C(1)<<width)-code)return EILSEQ;
  counts[width]=count;total+=count;code+=count;
  if(count&&code==(UINT32_C(1)<<width)){max=width;break;}
  ++width;
 }
 if(!max||!total)return EILSEQ;
 unsigned char symbols[256],used[256]={0};unsigned previous=255;
 for(uint32_t i=0;i<total;i++){
  uint32_t skip;e=number(&input,&skip);if(e)return e;
  if(skip>=256-i)return EILSEQ;
  do {previous=(previous+1)&255u;if(!used[previous]){if(!skip)break;--skip;}}while(1);
  used[previous]=1;symbols[i]=(unsigned char)previous;
 }
 size_t out=0;
 for(;;){
  uint32_t symbol_code=0,symbol=0;unsigned width;
  for(width=1;width<=max;width++){
   uint32_t bit;e=bits(&input,1,&bit);if(e)return e;symbol_code=(symbol_code<<1)|bit;
   if(symbol_code>=first[width]&&symbol_code-first[width]<counts[width]){
    symbol=symbols[offset[width]+symbol_code-first[width]];break;}
  }
  if(width>max)return EILSEQ;
  if(symbol!=escape){if(out>=expected)return EILSEQ;dst[out++]=(unsigned char)symbol;continue;}
  uint32_t repeat;e=number(&input,&repeat);if(e)return e;
  if(repeat){if(!out||repeat>expected-out)return EILSEQ;memset(dst+out,dst[out-1],repeat);out+=repeat;continue;}
  uint32_t terminal;e=bits(&input,1,&terminal);if(e)return e;
  if(terminal)break;
  e=bits(&input,8,&symbol);if(e)return e;if(out>=expected)return EILSEQ;dst[out++]=(unsigned char)symbol;
 }
 if(out!=expected)return EILSEQ;
 unsigned char sum=0,delta=0;
 if(kind==0x32)for(size_t i=0;i<out;i++){sum=(unsigned char)(sum+dst[i]);dst[i]=sum;}
 if(kind==0x34)for(size_t i=0;i<out;i++){delta=(unsigned char)(delta+dst[i]);sum=(unsigned char)(sum+delta);dst[i]=sum;}
 *written=out;return 0;
}
