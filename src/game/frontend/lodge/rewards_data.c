#include "frontend/lodge/rewards_data.h"
#include "frontend/riders/character_process.h"
#include <errno.h>
#include <limits.h>
#include <string.h>
/* 53870 selects the decoded category count; 538D0 counts the corresponding
 * bits of the actual per-profile detail array (526C0). Category 8 counts its
 * authored 20 positions, independent of the decoded list length. */
int ssx3_fe_rewards_counts(const struct ssx3_character_process *characters,unsigned profile,
 unsigned character,unsigned kind,uint32_t *unlocked,uint32_t *total,int *error)
{
 if(!error||!unlocked||!total)return 0;*error=0;*unlocked=*total=0;
 if(!characters||profile>=3||character>=10){*error=EINVAL;return 0;}
 if(kind<3||kind>8)return 1;
 static const unsigned offsets[]={0,6,21,34,35,39};
 size_t count=kind==8?20:characters->rewards.categories[kind].count;
 unsigned first=offsets[kind-3]*8u;
 if(count>UINT32_MAX||count>640u-first){*error=ERANGE;return 0;}
 const struct ssx3_character_settings *settings=&characters->profiles[profile][character];
 for(size_t i=0;i<count;i++){unsigned bit=first+(unsigned)i;
  *unlocked+=(settings->detail[bit/32]>>(bit%32))&1u;}
 *total=(uint32_t)count;return 1;
}
static int reward_bit(unsigned kind,size_t index,unsigned *bit)
{static const unsigned offsets[]={0,6,21,34,35,39};if(kind<3||kind>8||index>UINT_MAX)return 0;
 unsigned first=offsets[kind-3]*8u;if(index>=640u-first)return 0;*bit=first+(unsigned)index;return 1;}
int ssx3_fe_rewards_item(const struct ssx3_character_process *c,unsigned profile,unsigned character,
 unsigned kind,size_t index,int *unlocked,int32_t *price,int32_t *peak,int *error)
{
 if(!error||!unlocked||!price||!peak)return 0;*error=0;*unlocked=0;*price=*peak=0;
 if(!c||profile>=3||character>=10||kind<3||kind>8||index>=c->rewards.categories[kind].count){*error=EINVAL;return 0;}
 unsigned bit;if(!reward_bit(kind,index,&bit)){*error=ERANGE;return 0;}
 const struct ssx3_character_settings *p=&c->profiles[profile][character];
 *unlocked=(int)((p->detail[bit/32]>>(bit%32))&1u);
 uint32_t data=c->rewards.categories[kind].items[index].value;int16_t raw;uint16_t low=(uint16_t)data;memcpy(&raw,&low,sizeof raw);
 *price=raw>0?(int32_t)raw*10:raw;int8_t level;uint8_t b=(uint8_t)(data>>16);memcpy(&level,&b,1);*peak=level;return 1;
}
int ssx3_fe_rewards_purchase(struct ssx3_character_process *c,unsigned profile,unsigned character,
 unsigned kind,size_t index,int32_t *remaining,int *error)
{
 if(!remaining||!error)return 0;int unlocked;int32_t cost,peak;
 if(!ssx3_fe_rewards_item(c,profile,character,kind,index,&unlocked,&cost,&peak,error))return 0;
 (void)unlocked;(void)peak;unsigned bit;if(!reward_bit(kind,index,&bit)){*error=ERANGE;return 0;}
 uint32_t count=0,total=0;if(!ssx3_fe_rewards_counts(c,profile,character,kind,&count,&total,error))return 0;
 struct ssx3_character_settings *p=&c->profiles[profile][character];
 p->detail[bit/32]|=UINT32_C(1)<<(bit%32);p->progress[0]-=(uint32_t)cost;if(!unlocked)++count;
 static const unsigned award[]={20,17,22,0,19,0};unsigned a=award[kind-3];
 if(a&&count==total){unsigned bonus=39u*8u+(a-10u);p->detail[bonus/32]|=UINT32_C(1)<<(bonus%32);}
 memcpy(remaining,&p->progress[0],sizeof *remaining);return 1;
}
