#include "native_replay_original_codec.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>
struct bits {const unsigned char *bytes;size_t size,at;unsigned bit;};
static int take(struct bits *b,unsigned n,uint32_t *value)
{
 uint32_t v=0;if(n>32)return EILSEQ;
 for(unsigned i=0;i<n;i++){if(b->at>=b->size)return EILSEQ;v=v<<1|((b->bytes[b->at]>>(7-b->bit))&1u);if(++b->bit==8){b->bit=0;++b->at;}}
 *value=v;return 0;
}
static int number(struct bits *b,uint32_t *value)
{
 uint32_t bit,tail;int e=take(b,1,&bit);if(e)return e;
 if(bit){e=take(b,2,&tail);if(!e)*value=tail;return e;}
 unsigned n=3;
 for(;;){e=take(b,1,&bit);if(e)return e;if(bit)break;if(++n>31)return EILSEQ;}
 e=take(b,n,&tail);if(e)return e;uint64_t v=(UINT64_C(1)<<n)+tail-4;if(v>UINT32_MAX)return EILSEQ;*value=(uint32_t)v;return 0;
}
int ssx3_replay_original_unpack(const void *packed,size_t length,void *output,size_t expected)
{
 if(!packed||(!output&&expected)||length<6||expected>0xffffff)return EINVAL;
 const unsigned char *p=packed;unsigned header=(unsigned)p[0]<<8|p[1],kind=header&~0x100u;
 if(kind!=0x30fb&&kind!=0x32fb&&kind!=0x34fb)return ENOTSUP;
 size_t start=2;if(header&0x100){if(length<9)return EILSEQ;start=5;}
 size_t raw=(size_t)p[start]<<16|(size_t)p[start+1]<<8|p[start+2];if(raw!=expected)return EILSEQ;
 struct bits b={p,length,start+3,0};uint32_t escape;int e=take(&b,8,&escape);if(e)return e;
 uint32_t counts[17]={0},first[17]={0},offsets[17]={0};unsigned total=0,max=0;uint32_t next=0;
 for(unsigned n=1;n<=16;n++){next<<=1;first[n]=next;offsets[n]=total;e=number(&b,&counts[n]);if(e)return e;if(counts[n]>256-total||next+counts[n]>(1u<<n))return EILSEQ;total+=counts[n];next+=counts[n];if(counts[n]&&next==(1u<<n)){max=n;break;}}
 if(!max||!total)return EILSEQ;
 unsigned char used[256]={0},symbols[256];unsigned cursor=255;int escape_seen=0;
 for(unsigned i=0;i<total;i++){uint32_t rank;e=number(&b,&rank);if(e)return e;if(rank>=256-i)return EILSEQ;for(;;){cursor=(cursor+1)&255;if(!used[cursor]){if(!rank)break;--rank;}}used[cursor]=1;symbols[i]=(unsigned char)cursor;if(cursor==escape)escape_seen=1;}
 if(!escape_seen)return EILSEQ;
 unsigned char *out=output;size_t at=0;
 for(;;){uint32_t code=0,symbol=256;
  for(unsigned n=1;n<=max;n++){uint32_t bit;e=take(&b,1,&bit);if(e)return e;code=code<<1|bit;if(code>=first[n]&&code-first[n]<counts[n]){symbol=symbols[offsets[n]+code-first[n]];break;}}
  if(symbol==256)return EILSEQ;
  if(symbol!=escape){if(at>=expected)return EILSEQ;out[at++]=(unsigned char)symbol;continue;}
  uint32_t run;e=number(&b,&run);if(e)return e;
  if(run){if(!at||run>expected-at)return EILSEQ;memset(out+at,out[at-1],run);at+=run;continue;}
  uint32_t terminal;e=take(&b,1,&terminal);if(e)return e;if(terminal){if(at!=expected)return EILSEQ;break;}
  e=take(&b,8,&symbol);if(e)return e;if(at>=expected)return EILSEQ;out[at++]=(unsigned char)symbol;
 }
 if(kind==0x32fb){unsigned char sum=0;for(size_t i=0;i<at;i++){sum=(unsigned char)(sum+out[i]);out[i]=sum;}}
 else if(kind==0x34fb){unsigned char first_sum=0,second_sum=0;for(size_t i=0;i<at;i++){first_sum=(unsigned char)(first_sum+out[i]);second_sum=(unsigned char)(second_sum+first_sum);out[i]=second_sum;}}
 return 0;
}
