#include "gameplay/awards/grant.h"
#include "frontend/riders/character_settings.h"
#include <errno.h>
int ssx3_rider_award_grant_free(struct ssx3_character_settings *s,unsigned kind,int32_t count,int32_t choice){
 if(!s||count<0||choice<0||choice>=count)return EINVAL;
 unsigned start,span,completion;
 switch(kind){case 3:start=0;span=6;completion=20;break;case 4:start=6;span=15;completion=17;break;
 case 5:start=21;span=13;completion=22;break;case 7:start=35;span=4;completion=19;break;default:return EINVAL;}
 if((uint32_t)count>span*8u)return EINVAL;
 unsigned char *bits=(unsigned char *)s->detail+start;
 bits[(unsigned)choice>>3]|=(unsigned char)(1u<<((unsigned)choice&7));
 int32_t used=0;for(int32_t i=0;i<count;i++)if(bits[(unsigned)i>>3]&(1u<<((unsigned)i&7)))++used;
 if(used==count){unsigned bit=completion-10u;unsigned char *summary=(unsigned char *)s->detail+39;summary[bit>>3]|=(unsigned char)(1u<<(bit&7));}
 /* 4DFB0 then reads this profile's current credit; its return is discarded. */
 return 0;
}
