#include "gameplay/rider_award_notice_threshold.h"
#include "gameplay/rider_award_notices.h"
#include "frontend/character_settings.h"
#include "frontend/frontend_map.h"
#include "gameplay/rider_award_world.h"
#include <errno.h>
int ssx3_rider_award_notice_threshold(int32_t identity,uint32_t amount,
 struct ssx3_character_settings *mapped,struct ssx3_character_settings *flags,
 const struct ssx3_frontend_map_catalog *catalog,struct ssx3_character_settings *notices,
 struct ssx3_game_random *rng,struct ssx3_ui_engine *ui){
 if(identity!=0)return 0;
 if(!mapped||!flags||!catalog||!notices||!rng)return EINVAL;
 for(unsigned i=0;i<2;i++){
  uint32_t gate=UINT32_C(1)<<(12+i),bit=UINT32_C(1)<<(20+i);
  if((mapped->selection_flags&gate) && mapped->progress[1]+amount >= (uint32_t)catalog->progress_thresholds[i] && !(flags->result_flags[1]&bit)){
   flags->result_flags[1]|=bit;
   int e=ssx3_rider_award_notice_enqueue(notices,rng,ui,0xf7+i);if(e)return e;
  }
 }
 return 0;
}
int ssx3_rider_award_completion_notice(unsigned id,int32_t phase,struct ssx3_character_settings *flags,struct ssx3_character_settings *notices,struct ssx3_game_random *rng,struct ssx3_ui_engine *ui){
 if(id>4||!flags||!notices||!rng)return EINVAL;
 if(phase!=0&&phase<10)return 0;
 static const uint8_t tested[]={56,60,57,58,59},set[]={56,60,57,57,59};
 static const uint8_t notice[]={0xfb,0xff,0xfc,0xfd,0xfe};
 uint32_t mask=UINT32_C(1)<<(tested[id]-32u);
 if(flags->result_flags[1]&mask)return 0;
 flags->result_flags[1]|=UINT32_C(1)<<(set[id]-32u);
 return ssx3_rider_award_notice_enqueue(notices,rng,ui,notice[id]);
}

int ssx3_rider_award_world_notices(int32_t profile,const struct ssx3_frontend_map_catalog *cat,struct ssx3_character_settings *gate_profile,struct ssx3_character_settings *mapped,struct ssx3_character_settings *raw,struct ssx3_character_settings *flags,struct ssx3_character_settings *notices,struct ssx3_game_random *rng,struct ssx3_ui_engine *ui){
 if(profile!=0)return 0;if(!cat||!gate_profile||!mapped||!raw||!flags||!notices||!rng)return EINVAL;
 for(unsigned peak=0;peak<2;peak++){
  if(!(gate_profile->selection_flags&(UINT32_C(1)<<(12+peak))))continue;
  int complete,e=ssx3_rider_award_world_score_complete(cat,mapped,raw,(int32_t)peak,&complete);if(e)return e;
  uint32_t bit=UINT32_C(1)<<(22+peak);
  if(complete&&!(flags->result_flags[1]&bit)){flags->result_flags[1]|=bit;e=ssx3_rider_award_notice_enqueue(notices,rng,ui,0xf9+peak);if(e)return e;}
 }
 return 0;
}
