#include "gameplay/awards/apply.h"
#include "gameplay/awards/complete.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_services.h"
#include <errno.h>
int ssx3_rider_award_grant_other(struct ssx3_rider_award_services *,int32_t,int32_t,unsigned);
static int reward(struct ssx3_rider_award_services*s,int32_t p,int32_t c,unsigned id){
 struct ssx3_character_settings *v=&s->characters->profiles[p][c];
 if(v->summary&(UINT32_C(1)<<id))return 0;
 return ssx3_rider_award_grant_other(s,p,c,id);
}
int ssx3_rider_award_reconcile_all(struct ssx3_rider_award_services*s,int32_t p,int32_t c){
 if(!s||!s->services||!s->characters||!s->catalog||p<0||p>=3||c<0||c>=10)return EINVAL;
 int e,yes;
 e=ssx3_game_services_finish_all_perfect(s->services,s->catalog,s->characters,p,c,&yes);if(e)return e;
 if(yes){e=reward(s,p,c,0);if(e)return e;}
 int all=1;
 for(unsigned peak=0;peak<3&&all;peak++)for(unsigned kind=0;kind<4;kind++){
  e=ssx3_game_services_finish_completion(s->services,s->catalog,s->characters,p,c,peak,kind,&yes);if(e)return e;if(!yes){all=0;break;}
 }
 if(all){e=reward(s,p,c,1);if(e)return e;}
 for(unsigned peak=0;peak<3;peak++){
  int complete=1;
  for(unsigned kind=0;kind<4;kind++){
   e=ssx3_game_services_finish_completion(s->services,s->catalog,s->characters,p,c,peak,kind,&yes);if(e)return e;if(!yes){complete=0;break;}
  }
  if(complete){e=reward(s,p,c,2+peak);if(e)return e;}
 }
 for(unsigned peak=0;peak<3;peak++)for(unsigned kind=0;kind<4;kind++){
  e=ssx3_game_services_finish_completion(s->services,s->catalog,s->characters,p,c,peak,kind,&yes);if(e)return e;
  if(yes){e=ssx3_rider_award_grant_peak(s,p,c,peak,kind);if(e)return e;}
 }
 return 0;
}
