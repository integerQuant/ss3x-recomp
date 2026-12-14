#include "frontend/lodge/stats.h"
#include "frontend/riders/character_process.h"
#include "frontend/mountain/map.h"
#include <string.h>
int ssx3_lodge_stats_target(const struct ssx3_frontend_map_catalog *catalog,int32_t course,int32_t type,int32_t *out)
{
 if(!catalog||!out)return 0;*out=-1;if(type==9||type==10||type==11||type==6||type==7||type==8)return 1;
 if(course<0||course>16)return 0;
 if(course<14){int32_t raw=catalog->lodge_targets[course];*out=type==0?raw:raw*100;return 1;}
 if(type==4)*out=catalog->lodge_targets[course];else if(type==5)*out=(int32_t)catalog->lodge_targets[course+3]*100;return 1;
}
void ssx3_lodge_stats_prepare(struct ssx3_lodge_stats *s,const struct ssx3_character_settings *mapped,struct ssx3_character_settings *raw)
{
 static const int32_t race[8]={14,0,1,15,2,3,16,4};
 static const int32_t freestyle[12]={14,5,8,11,15,6,9,12,16,7,10,13};
 memset(s,0,sizeof *s);s->race_count=3;s->freestyle_count=4;
 if(!(mapped->selection_flags&(1u<<12))){s->race_count+=3;s->freestyle_count+=4;}
 if(!(mapped->selection_flags&(1u<<13))){s->race_count+=2;s->freestyle_count+=4;}
 for(unsigned i=0;i<8;i++){struct ssx3_character_score *entry=ssx3_character_score_for_event(raw,race[i],i%3?0:4);
  if(entry&&entry->selection==0){s->race_gold_mask|=1u<<i;s->race_gold++;}}
 for(unsigned i=0;i<12;i++){int32_t type=(i%4)==0?5:ssx3_frontend_map_event_type(freestyle[i]);
  struct ssx3_character_score *entry=ssx3_character_score_for_event(raw,freestyle[i],type);
  if(entry&&entry->selection==0){s->freestyle_gold_mask|=1u<<i;s->freestyle_gold++;}}
}
