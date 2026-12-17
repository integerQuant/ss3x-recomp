#include "gameplay/awards/progress.h"
#include "frontend/riders/character_process.h"
#include "frontend/mountain/map.h"
#include <errno.h>
static int settings(struct ssx3_character_process *owner,int32_t p,int32_t c,struct ssx3_character_settings **out){
 if(!owner||!out||p<0||p>=3||c<0||c>=10)return EINVAL;
 *out=&owner->profiles[p][c];return 0;
}
int ssx3_rider_award_progress_get(struct ssx3_character_process *owner,int32_t p,int32_t c,uint32_t *out){
 if(!out)return EINVAL;struct ssx3_character_settings *s;int e=settings(owner,p,c,&s);if(e)return e;
 *out=p>1?0:s->progress[1];return 0;
}
int ssx3_rider_award_progress_add(struct ssx3_character_process *owner,int32_t p,int32_t c,uint32_t amount){
 struct ssx3_character_settings *s;int e=settings(owner,p,c,&s);if(e)return e;
 if(p<=1){
  uint64_t balance=(uint64_t)s->progress[0]+amount;
  s->progress[0]=balance>INT32_MAX?INT32_MAX:(uint32_t)balance;
  s->progress[1]+=amount;
 }
 return 0;
}
int ssx3_rider_award_next_threshold(struct ssx3_character_process *owner,const struct ssx3_frontend_map_catalog *catalog,int32_t p,int32_t c,uint32_t *out){
 if(!catalog||!out)return EINVAL;uint32_t value;int e=ssx3_rider_award_progress_get(owner,p,c,&value);if(e)return e;
 for(unsigned i=0;i<3;i++){uint32_t threshold=(uint32_t)catalog->progress_thresholds[i];if(value<threshold){*out=threshold;return 0;}}
 *out=0;return 0;
}
