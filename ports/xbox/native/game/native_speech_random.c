#include "native_speech_random.h"
#include <errno.h>
#include <string.h>
void ssx3_speech_random_seed(struct ssx3_speech_random *owner,uint32_t draw)
{
 for(unsigned i=0;i<32;i++){owner->history[i].value=UINT16_MAX;owner->history[i].key=UINT16_MAX;}
 owner->cursor=0;ssx3_game_random_seed(&owner->generator,(draw<<16)+draw);
}
static uint16_t draw_value(struct ssx3_speech_random *owner,int32_t count)
{
 uint32_t high=ssx3_game_random_next(&owner->generator)>>16;
 return (uint16_t)((high*(uint32_t)count)>>16);
}
static int history_age(const struct ssx3_speech_random *owner,uint16_t value,unsigned maximum,uint16_t key)
{
 unsigned seen=0,index=owner->cursor;
 for(unsigned checked=0;checked<=32;checked++){
  if(seen>=maximum)return -1;
  if(owner->history[index].key==key){
   ++seen;if(owner->history[index].value==value)return (int)(seen-1);
  }
  index=(index+31u)%32u;
 }
 return -1;
}
int ssx3_speech_random_select(struct ssx3_speech_random *owner,int32_t count,int32_t key,uint16_t *result)
{
 if(!owner||!result||count<=0)return EINVAL;
 uint16_t selected=draw_value(owner,count);if(key==-1){*result=selected;return 0;}
 unsigned maximum=(unsigned)count/2u;if(maximum>10)maximum=10;
 int best=-1;uint16_t candidate=0;
 for(unsigned i=0;i<32;i++){
  candidate=draw_value(owner,count);int age=history_age(owner,candidate,maximum,(uint16_t)key);
  if(age<0){selected=candidate;break;}
  if(age>best){best=age;selected=candidate;}
 }
 owner->cursor=(owner->cursor+1u)%32u;owner->history[owner->cursor].value=selected;owner->history[owner->cursor].key=(uint16_t)key;
 /* 1A0463 returns SI, the last trial, even when EDI selected another. */
 *result=candidate;return 0;
}
