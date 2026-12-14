#include "gameplay/awards/results.h"
#include "frontend/riders/character_rewards.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
int ssx3_rider_award_results_create(struct ssx3_rider_award_results *o,const struct ssx3_character_rewards *r){
 if(!o||!r)return EINVAL;ssx3_rider_award_results_reset(o);return 0;
}
void ssx3_rider_award_results_reset(struct ssx3_rider_award_results *o){
 memset(o,0,sizeof *o);o->final_value=UINT16_MAX;
}
void ssx3_rider_award_results_close(struct ssx3_rider_award_results *o){(void)o;}
int ssx3_rider_award_results_record(struct ssx3_rider_award_results *o,unsigned reward_id,unsigned kind,int32_t item){
 if(!o||reward_id>=32||kind>=10)return EINVAL;
 if(kind<8){static const unsigned spans[8]={1,0,4,6,15,13,0,4};
  if(item<0||(unsigned)item>=spans[kind]*8u)return EINVAL;
  o->category_bits[kind][(unsigned)item>>3]|=(uint8_t)(1u<<((unsigned)item&7));++o->counts[reward_id][kind];}
 else if(kind==8)o->counts[reward_id][8]=(uint8_t)item;
 else{o->counts[reward_id][9]=1;o->final_value=(uint16_t)item;}
 return 0;
}
