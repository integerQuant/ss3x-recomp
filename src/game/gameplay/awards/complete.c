#include "gameplay/awards/complete.h"
#include "frontend/mountain/map.h"
#include "frontend/riders/character_settings.h"
#include "frontend/riders/character_process.h"
#include "gameplay/awards/world.h"
#include <errno.h>
#include <string.h>
static int values(const struct ssx3_frontend_map_catalog*c,const struct ssx3_character_settings*m,const struct ssx3_character_settings*r,unsigned peak,int32_t *items,int32_t *marked){int32_t a,b;return ssx3_frontend_map_career_group(c,m,r,(int32_t)peak,items,&a,marked,&b);}
int ssx3_rider_award_completion(const struct ssx3_frontend_map_catalog*c,const struct ssx3_character_settings*s,const struct ssx3_character_settings*m,const struct ssx3_character_settings*r,int32_t profile,unsigned peak,unsigned kind,int*out){
 if(!c||!s||!m||!r||!out||peak>=3||kind>3)return EINVAL;
 if(kind==2)return ssx3_rider_award_world_score_complete(c,m,r,(int32_t)peak,out);
 if(kind==3){*out=(profile<=1?s->progress[1]:0u)>=(uint32_t)c->progress_thresholds[peak];return 0;}
 for(unsigned i=0;i<5;i++){
  int event=c->score_requirements[peak][kind][i][0],course=c->score_requirements[peak][kind][i][1];if(event<0)break;
  struct ssx3_character_score *score=ssx3_character_score_for_event((struct ssx3_character_settings *)s,course,event);
  if(!score||score->selection==-1){*out=0;return 0;}
 }
 *out=1;return 0;
}
int ssx3_rider_award_perfect_peak(const struct ssx3_frontend_map_catalog*c,const struct ssx3_character_settings*s,const struct ssx3_character_settings*m,const struct ssx3_character_settings*r,unsigned peak,int*out){
 if(!c||!s||!m||!r||!out||peak>=3)return EINVAL;
 for(unsigned kind=0;kind<4;kind++)for(unsigned i=0;i<5;i++){
  int event=c->score_requirements[peak][kind][i][0],course=c->score_requirements[peak][kind][i][1];if(event<0)break;
  if(kind==3)continue;
  if(kind==2){int32_t found,marked;int e=values(c,m,r,peak,&found,&marked);if(e)return e;
   if(found<c->group_thresholds[peak][0]||marked<c->marked_thresholds[peak][0]){*out=0;return 0;}continue;}
  struct ssx3_character_score *score=ssx3_character_score_for_event((struct ssx3_character_settings *)s,course,event);int rank=score?score->selection:-1;
  if((event>=4&&event<=11)?rank==-1:(rank!=0&&rank!=1)){*out=0;return 0;}
 }
 *out=1;return 0;
}
int ssx3_rider_award_all_perfect(const struct ssx3_frontend_map_catalog*c,const struct ssx3_character_settings*s,const struct ssx3_character_settings*m,const struct ssx3_character_settings*r,int*out){
 if(!out||!r)return EINVAL;for(unsigned i=0;i<3;i++){int yes,e=ssx3_rider_award_perfect_peak(c,s,m,r,i,&yes);if(e)return e;if(!yes){*out=0;return 0;}}
 int total=0;for(unsigned i=0;i<8;i++){uint8_t byte=(uint8_t)(r->secondary_counters[i/4]>>(8*(i%4)));int8_t v;memcpy(&v,&byte,1);total+=v;}*out=total>=24;return 0;
}
