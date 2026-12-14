#include "gameplay/awards/reward.h"
#include "gameplay/awards/choice.h"
#include "gameplay/awards/grant.h"
#include "gameplay/awards/results.h"
#include "frontend/riders/character_settings.h"
#include "frontend/riders/character_rewards.h"
#include <errno.h>
#include <limits.h>
#include "services/game/game_services.h"
#include "gameplay/awards/apply.h"
#include "frontend/riders/character_process.h"
/* 53E10 chooses first; a successful 53A20/53AD0/53B80/53C30 then
 * acquires kind11 before mutating that particular reward and recording it. */
int ssx3_rider_award_finish_items(struct ssx3_rider_award_services *s,
 struct ssx3_character_settings *settings,unsigned reward_id,unsigned kind,unsigned limit)
{
 if(!s||!s->services||!s->characters||!settings||!s->results||!s->random||reward_id>=32)return EINVAL;
 unsigned start,span;switch(kind){case 3:start=0;span=6;break;case 4:start=6;span=15;break;
 case 5:start=21;span=13;break;case 7:start=35;span=4;break;default:return EINVAL;}
 size_t count=s->characters->rewards.categories[kind].count;if(count>INT32_MAX)return EOVERFLOW;
 for(unsigned n=0;n<limit;n++){
  int32_t choice;int e=ssx3_rider_award_choice((const uint8_t *)settings->detail+start,span,(int32_t)count,s->random,&choice);
  if(e)return e;if(choice<0)break;
  int present;e=ssx3_game_services_kind_access(s->services,11,&present);if(e)return e;if(!present)return ENODATA;
  e=ssx3_rider_award_grant_free(settings,kind,(int32_t)count,choice);if(e)return e;
  e=ssx3_rider_award_results_record(s->results,reward_id,kind,choice);if(e)return e;
 }
 return 0;
}
int ssx3_rider_award_reward_items(struct ssx3_character_settings *s,const struct ssx3_character_rewards *r,struct ssx3_rider_award_results *out,struct ssx3_game_random *rng,unsigned reward_id,unsigned kind,unsigned limit){
 if(!s||!r||!out||!rng||reward_id>=32)return EINVAL;
 unsigned start,span;
 switch(kind){case 3:start=0;span=6;break;case 4:start=6;span=15;break;case 5:start=21;span=13;break;case 7:start=35;span=4;break;default:return EINVAL;}
 if(r->categories[kind].count>INT32_MAX)return EOVERFLOW;
 int32_t count=(int32_t)r->categories[kind].count;const uint8_t *bits=(const uint8_t *)s->detail+start;
 for(unsigned n=0;n<limit;n++){
  int32_t choice;int e=ssx3_rider_award_choice(bits,span,count,rng,&choice);if(e)return e;if(choice<0)break;
  e=ssx3_rider_award_grant_free(s,kind,count,choice);if(e)return e;
  e=ssx3_rider_award_results_record(out,reward_id,kind,choice);if(e)return e;
 }
 return 0;
}
int ssx3_rider_award_release_peaks(struct ssx3_character_settings *s,struct ssx3_rider_award_results *out,unsigned reward_id,unsigned character,unsigned level){
 if(!s||!out||reward_id>=32||character>=10||level<1||level>2)return EINVAL;
 if(level==2&&(s->selection_flags&0x2000u)){
  s->selection_flags&=~0x2000u;int e=ssx3_rider_award_results_record(out,reward_id,2,(int32_t)(character*3u+2));if(e)return e;
 }
 if(s->selection_flags&0x1000u){
  s->selection_flags&=~0x1000u;int e=ssx3_rider_award_results_record(out,reward_id,2,(int32_t)(character*3u+1));if(e)return e;
 }
 return 0;
}
