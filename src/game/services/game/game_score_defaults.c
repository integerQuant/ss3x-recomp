#include "media/title_data.h"
#include "services/game/game_score_defaults.h"
#include <string.h>
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int within(size_t bytes,size_t at,size_t n)
{return at<=bytes&&n<=bytes-at;}
int ssx3_game_score_defaults_decode_executable(struct ssx3_game_score_defaults *out,
 const void *data,size_t bytes)
{
 struct ssx3_title_data t;
 if(!out||ssx3_title_data_open(&t,data,bytes)||!t.values.data)return 0;
 const unsigned char *p=t.values.data;
 size_t length=t.values.size;
 /* Original 4B000 copies the 130 twenty-byte records from the USA .data
  * asset at section offset37A0. Numeric PCs and VAs are offline evidence;
  * consumers receive these ordinary native values, not serialized pointers. */
 if(!within(length,0x37a0,130u*20u))return 0;
 const unsigned char *entry=p+0x37a0;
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
