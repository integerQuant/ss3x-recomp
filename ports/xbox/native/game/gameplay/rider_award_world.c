#include "gameplay/rider_award_world.h"
#include "frontend/frontend_map.h"
#include <errno.h>
int ssx3_rider_award_world_score_complete(const struct ssx3_frontend_map_catalog *cat,const struct ssx3_character_settings *mapped,const struct ssx3_character_settings *raw,int32_t peak,int *complete){
 if(!cat||!mapped||!raw||!complete||peak<0||peak>=3)return EINVAL;
 int32_t items,item_total,marked,marked_total;
 int e=ssx3_frontend_map_career_group(cat,mapped,raw,peak,&items,&item_total,&marked,&marked_total);if(e)return e;
 int have_items=0,have_marked=0;
 for(unsigned i=0;i<4;i++){
  if(items>=cat->group_thresholds[peak][i])have_items=1;
  if(marked>=cat->marked_thresholds[peak][i])have_marked=1;
 }
 *complete=have_items&&have_marked;return 0;
}
