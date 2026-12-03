#include "native_game_score_defaults.h"
#include <string.h>
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int within(size_t bytes,size_t at,size_t n)
{return at<=bytes&&n<=bytes-at;}
int ssx3_game_score_defaults_decode_executable(struct ssx3_game_score_defaults *out,
 const void *data,size_t bytes)
{
 const unsigned char *p=data;
 if(!out||!p||!within(bytes,0,0x124)||memcmp(p,"XBEH",4))return 0;
 uint32_t base=u32(p+0x104),headers=u32(p+0x108),count=u32(p+0x11c),table=u32(p+0x120);
 if(headers>bytes||!count||count>64||table<base)return 0;
 size_t at=(size_t)(table-base);
 if(!within(headers,at,(size_t)count*56))return 0;
 for(uint32_t i=0;i<count;i++){
  const unsigned char *section=p+at+(size_t)i*56;
  uint32_t name=u32(section+20);
  if(name<base)return 0;
  size_t name_offset=(size_t)(name-base);
  if(!within(headers,name_offset,6))return 0;
  if(memcmp(p+name_offset,".data",6))continue;
  size_t raw=u32(section+12),length=u32(section+16);
  /* Original 4B000 copies the 130 twenty-byte records from the USA .data
   * asset at section offset37A0. Numeric PCs and VAs are offline evidence;
   * consumers receive these ordinary native values, not serialized pointers. */
  if(!within(bytes,raw,length)||!within(length,0x37a0,130u*20u))return 0;
  const unsigned char *entry=p+raw+0x37a0;
  struct ssx3_game_score_defaults decoded;
  for(unsigned group=0;group<26;group++)for(unsigned rank=0;rank<5;rank++,entry+=20){
   struct ssx3_game_score_entry *value=&decoded.entries[group][rank];
   uint32_t bits=u32(entry);memcpy(&value->score,&bits,sizeof bits);
   bits=u32(entry+4);memcpy(&value->character,&bits,sizeof bits);
   if(!memchr(entry+8,0,sizeof value->name))return 0;
   memcpy(value->name,entry+8,sizeof value->name);
  }
  *out=decoded;return 1;
 }
 return 0;
}
