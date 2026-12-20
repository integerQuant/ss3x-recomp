#include "frontend/mountain/mountain_data.h"
#include "frontend/mountain/map.h"
#include "services/game/game_services.h"
#include "frontend/riders/character_process.h"
#include <errno.h>

int ssx3_mountain_peak_reward(struct ssx3_game_services_owner *services,
 const struct ssx3_frontend_map_catalog *catalog,unsigned player,unsigned peak,unsigned kind,
 const struct ssx3_character_reward **reward,int *complete,int *error)
{
 if(!error||!reward||!complete)return 0;*error=0;*reward=NULL;*complete=0;
 if(!services||!catalog||player>=2||peak>=3||kind>=4){*error=EINVAL;return 0;}
 struct ssx3_character_process *characters=NULL;struct ssx3_native_gameplay_state *gameplay=NULL;
 unsigned character=0;
 /* Preserve the selected player rather than sampling player zero. */
 if(!ssx3_game_services_peak_room_inputs(services,player,&characters,&character,&gameplay,error))return 0;
 size_t index=(size_t)peak+3u*kind;
 if(index>=characters->rewards.categories[0].count){*error=EINVAL;return 0;}
 *reward=&characters->rewards.categories[0].items[index];
 return ssx3_frontend_map_score_complete(catalog,characters,gameplay,player,character,peak,kind,complete,error);
}

int ssx3_mountain_goal(struct ssx3_game_services_owner *services,const struct ssx3_frontend_map_catalog *catalog,
 unsigned player,unsigned peak,unsigned kind,unsigned row,unsigned *count,int32_t *medal,int *error)
{
 if(!error||!count||!medal)return 0;*error=0;*count=0;*medal=-1;
 if(!services||!catalog||player>=2||peak>=3||kind>=4||row>=5){*error=EINVAL;return 0;}
 struct ssx3_character_process *characters=NULL;struct ssx3_native_gameplay_state *gameplay=NULL;unsigned character=0;
 if(!ssx3_game_services_peak_room_inputs(services,player,&characters,&character,&gameplay,error))return 0;
 while(*count<5&&catalog->score_requirements[peak][kind][*count][0]>=0)++*count;
 if(row>=*count){*error=EINVAL;return 0;}
 struct ssx3_character_settings *settings=&characters->profiles[player][character];
 if(kind<2){
  int event=catalog->score_requirements[peak][kind][row][0];
  int variant=catalog->score_requirements[peak][kind][row][1];
  struct ssx3_character_score *score=ssx3_character_score_for_event(settings,variant,event);
  if(score)*medal=score->selection;return 1;
 }
 if(kind==2){
  int32_t value=0;
  if(gameplay){
   uint32_t current,total;
   if(!ssx3_mountain_goal_value(services,catalog,player,peak,kind,row,&current,&total,error))return 0;
   value=(int32_t)current;
  }else if(row==0){uint32_t groups=0;if(!ssx3_character_local_group_count(characters,player,character,(int32_t)peak,&groups)){*error=EINVAL;return 0;}value=(int32_t)groups;}
  else {for(unsigned i=0;i<88;i++)if(catalog->descriptor_groups[i]==(int32_t)peak&&(settings->descriptors[i]&8u))++value;}
  const int32_t *thresholds=row==0?catalog->group_thresholds[peak]:catalog->marked_thresholds[peak];
  for(unsigned i=0;i<4;i++)if(value>=thresholds[i]){*medal=(int32_t)i;break;}
  return 1;
 }
 if(settings->progress[1]>=(uint32_t)catalog->progress_thresholds[peak])*medal=1;
 return 1;
}

int ssx3_mountain_pass_reward(struct ssx3_game_services_owner *services,unsigned player,
 unsigned *character,unsigned *peak,const struct ssx3_character_reward **reward,int32_t *level,int *error)
{
 if(!error||!character||!peak||!reward||!level)return 0;*error=0;*reward=NULL;*peak=0;
 struct ssx3_character_process *characters=NULL;struct ssx3_native_gameplay_state *gameplay=NULL;
 if(!ssx3_game_services_peak_room_inputs(services,player,&characters,character,&gameplay,error))return 0;
 for(unsigned i=0;i<3;i++){int locked=0;if(!ssx3_game_services_peak_available(services,player,*character,(int32_t)i,&locked,error))return 0;if(!locked)*peak=i;}
 if(!ssx3_game_services_mountain_rider_level(services,player,level,error))return 0;
 size_t index=*peak+3u * (*character);if(index>=characters->rewards.categories[2].count){*error=EINVAL;return 0;}
 *reward=&characters->rewards.categories[2].items[index];return 1;
}

int ssx3_mountain_goal_value(struct ssx3_game_services_owner *services,const struct ssx3_frontend_map_catalog *catalog,
 unsigned player,unsigned peak,unsigned kind,unsigned row,uint32_t *value,uint32_t *total,int *error)
{
 if(!error||!value||!total)return 0;*error=0;*value=*total=0;
 if(!services||!catalog||player>=2||peak>=3||kind>=4||row>=5){*error=EINVAL;return 0;}
 struct ssx3_character_process *characters=NULL;struct ssx3_native_gameplay_state *gameplay=NULL;unsigned character=0;
 if(!ssx3_game_services_peak_room_inputs(services,player,&characters,&character,&gameplay,error))return 0;
 unsigned count=0;while(count<5&&catalog->score_requirements[peak][kind][count][0]>=0)++count;
 if(row>=count){*error=EINVAL;return 0;}
 struct ssx3_character_settings *settings=&characters->profiles[player][character];
 if(kind<2){int event=catalog->score_requirements[peak][kind][row][0],variant=catalog->score_requirements[peak][kind][row][1];
  struct ssx3_character_score *score=ssx3_character_score_for_event(settings,variant,event);if(score)*value=score->value;return 1;}
 if(kind==2){
  const struct ssx3_character_settings *mapped=settings,*raw=settings;
  if(gameplay&&(*error=ssx3_frontend_map_world_profiles(characters,player,&mapped,&raw)))return 0;
  int32_t found,possible,marked,all;
  *error=ssx3_frontend_map_career_group(catalog,mapped,raw,(int32_t)peak,&found,&possible,&marked,&all);
  if(*error)return 0;
  *value=(uint32_t)(row?marked:found);*total=(uint32_t)(row?all:possible);return 1;
 }
 *value=settings->progress[1];return 1;
}
