#include "gameplay/rider_award_apply.h"
#include "gameplay/rider_award_reward.h"
#include "gameplay/rider_award_results.h"
#include "gameplay/rider_award_notice_threshold.h"
#include "frontend/character_process.h"
#include "services/game_services.h"
#include "gameplay/rider_award_notices.h"
#include <errno.h>
int ssx3_rider_award_reconcile_all(struct ssx3_rider_award_services *,int32_t,int32_t);
int ssx3_rider_award_finish_items(struct ssx3_rider_award_services *,struct ssx3_character_settings *,unsigned,unsigned,unsigned);
int ssx3_rider_award_grant_other(struct ssx3_rider_award_services *s,int32_t p,int32_t c,unsigned id){
 if(!s||!s->characters||!s->results||p<0||p>=3||c<0||c>=10||id>13)return EINVAL;
 struct ssx3_character_settings *v=&s->characters->profiles[p][c];int e;int32_t special=0;
 /* 5408A checks the selected profile's reward bit before any side effect. */
 if(v->summary&(UINT32_C(1)<<id))return 0;
 if(id<=4){
  if(!s->live_phase)return EINVAL;
  if(*s->live_phase==0||*s->live_phase>=10){
   static const uint8_t tested[]={56,60,57,58,59},set[]={56,60,57,57,59};
   static const uint8_t notice[]={0xfb,0xff,0xfc,0xfd,0xfe};
   struct ssx3_character_settings *flags=NULL;
   e=ssx3_game_services_finish_notice_profile(s->services,&flags);if(e)return e;
   if(!(flags->result_flags[1]&(UINT32_C(1)<<(tested[id]-32u)))){
    e=ssx3_game_services_finish_notice_profile(s->services,&flags);if(e)return e;
    flags->result_flags[1]|=UINT32_C(1)<<(set[id]-32u);
    struct ssx3_character_settings *notices=NULL;
    e=ssx3_game_services_finish_notice_profile(s->services,&notices);if(e)return e;
    e=ssx3_rider_award_notice_enqueue(notices,s->random,s->ui,notice[id]);if(e)return e;
   }
  }
  static const int value[]={29,24,18,25,26};special=value[id];
 }else if(id==5||id==8||id==11){
  e=ssx3_rider_award_finish_items(s,v,id,4,4);if(e)return e;
  e=ssx3_rider_award_finish_items(s,v,id,3,1);if(e)return e;
  if(id==11){e=ssx3_game_services_finish_world_notices(s,p);if(e)return e;}
  e=ssx3_rider_award_release_peaks(v,s->results,id,(unsigned)c,1);if(e)return e;
 }else if(id==6||id==9||id==12){
  e=ssx3_rider_award_finish_items(s,v,id,7,1);if(e)return e;
  e=ssx3_rider_award_finish_items(s,v,id,5,2);if(e)return e;
  if(id==12){e=ssx3_game_services_finish_world_notices(s,p);if(e)return e;}
  e=ssx3_rider_award_release_peaks(v,s->results,id,(unsigned)c,2);if(e)return e;
 }else {static const int value[]={27,23,28};special=value[(id-7u)/3u];}
 v->summary|=UINT32_C(1)<<id;
 if(special){e=ssx3_rider_award_results_record(s->results,id,8,special);if(e)return e;
  unsigned n=(unsigned)special-10;((unsigned char *)v->detail)[39+(n>>3)]|=(uint8_t)(1u<<(n&7));}
 return ssx3_rider_award_reconcile_all(s,p,c);
}
