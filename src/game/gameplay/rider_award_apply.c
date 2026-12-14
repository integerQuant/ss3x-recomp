#include "gameplay/rider_award_apply.h"
#include "gameplay/rider_award_progress.h"
#include "gameplay/rider_award_results.h"
#include "frontend/frontend_map.h"
#include "services/game_services.h"
#include <errno.h>
int ssx3_rider_award_apply(struct ssx3_rider_award_services *s,int32_t p,int32_t c,uint32_t amount){
 if(!s||!s->characters||!s->catalog||!s->results||!s->next_threshold||p<0||p>=3||c<0||c>=10)return EINVAL;
 int present,e=ssx3_game_services_kind_access(s->services,11,&present);if(e)return e;if(!present)return ENODATA;
 s->results->progress_total+=amount;
 uint32_t before;e=ssx3_rider_award_progress_get(s->characters,p,c,&before);if(e)return e;
 int snapshot=*s->next_threshold!=0 && before+amount>=*s->next_threshold;
 int old[3]={0,0,0};
 if(snapshot)for(unsigned i=0;i<3;i++){e=ssx3_game_services_finish_completion(s->services,s->catalog,s->characters,p,c,i,3,&old[i]);if(e)return e;}
 e=ssx3_rider_award_progress_add(s->characters,p,c,amount);if(e)return e;
 if(snapshot){
  uint32_t next=0;for(unsigned i=0;i<3;i++){
   int complete;e=ssx3_game_services_finish_completion(s->services,s->catalog,s->characters,p,c,i,3,&complete);if(e)return e;
   if(!complete){next=(uint32_t)s->catalog->progress_thresholds[i];break;}
  }
  *s->next_threshold=next;
  for(unsigned i=0;i<3;i++)if(!old[i]){
   int after;e=ssx3_game_services_finish_completion(s->services,s->catalog,s->characters,p,c,i,3,&after);if(e)return e;
   if(after){e=ssx3_rider_award_grant_peak(s,p,c,i,3);if(e)return e;}
  }
 }
 return 0;
}
