#include "gameplay/rider_award_apply.h"
#include "gameplay/rider_award_reward.h"
#include "gameplay/rider_award_results.h"
#include "frontend/character_process.h"
#include <errno.h>
/* 54040's common tail must synchronously inspect/grant all other rewards. */
int ssx3_rider_award_reconcile_all(struct ssx3_rider_award_services *,int32_t,int32_t);
int ssx3_rider_award_finish_items(struct ssx3_rider_award_services *,struct ssx3_character_settings *,unsigned,unsigned,unsigned);
int ssx3_rider_award_grant_peak(struct ssx3_rider_award_services *s,int32_t p,int32_t c,unsigned peak,unsigned kind){
 if(!s||!s->characters||!s->results||p<0||p>=3||c<0||c>=10||peak>=3||kind>3)return EINVAL;
 unsigned id=5u+kind*3u+peak;
 struct ssx3_character_settings *settings=&s->characters->profiles[p][c];
 if(settings->summary&(UINT32_C(1)<<id))return 0;
 int e;
 if(id==14){
  e=ssx3_rider_award_finish_items(s,settings,id,4,4);if(e)return e;
  e=ssx3_rider_award_finish_items(s,settings,id,3,1);if(e)return e;
  e=ssx3_rider_award_release_peaks(settings,s->results,id,(unsigned)c,1);if(e)return e;
 }else if(id==15){
  e=ssx3_rider_award_finish_items(s,settings,id,7,1);if(e)return e;
  e=ssx3_rider_award_finish_items(s,settings,id,5,2);if(e)return e;
  e=ssx3_rider_award_release_peaks(settings,s->results,id,(unsigned)c,2);if(e)return e;
 }else if(id==16){
  /* 54287 -> 542C5: record reward group8/value21 and set 537B0's bit. */
  settings->summary|=UINT32_C(1)<<id;
  e=ssx3_rider_award_results_record(s->results,id,8,21);if(e)return e;
  ((unsigned char *)settings->detail)[39+((21u-10u)>>3)]|=(uint8_t)(1u<<((21u-10u)&7));
  return ssx3_rider_award_reconcile_all(s,p,c);
 }else{
  /* Other reward IDs require their own real 54040 branch, including the
   * recursive completion checks; this function is not selectable until joined. */
  extern int ssx3_rider_award_grant_other(struct ssx3_rider_award_services *,int32_t,int32_t,unsigned);
  return ssx3_rider_award_grant_other(s,p,c,id);
 }
 settings->summary|=UINT32_C(1)<<id;
 return ssx3_rider_award_reconcile_all(s,p,c);
}
