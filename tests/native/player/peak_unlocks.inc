#include "frontend/mountain/map.h"
#include "frontend/riders/character_process.h"
#include "services/modes/mode_rank_award.h"

static int check_peak_unlocks(const struct ssx3_frontend_map_catalog *catalog,
 const struct ssx3_character_process *characters)
{
 for(unsigned row=0;row<2;row++)for(unsigned peak=0;peak<3;peak++){
  const struct ssx3_frontend_map_event *events=row?catalog->second+peak*5:catalog->first+peak*4;
  int rival=row?3:peak==2?1:2;
  uint32_t rival_lock=UINT32_C(1)<<(6+row*3+peak),peak_lock=UINT32_C(1)<<(14+row*3+peak);
  for(int skip=-1;skip<=rival;skip++)for(int grade=0;grade<4;grade++)for(int locked=0;locked<2;locked++){
   struct ssx3_character_settings detached={0},expected;
   detached.selection_flags=UINT32_C(0xfffc0)&~(locked?0:rival_lock);
   for(unsigned i=0;i<26;i++)detached.scores[i].selection=-1;
   for(int i=0;i<=rival;i++)if(i!=skip){
    if(!ssx3_character_score_update_rank(characters,&detached,events[i].id,events[i].argument,
                                        i==rival?grade%2:grade))return EINVAL;
   }
   memcpy(&expected,&detached,sizeof expected);
   int earned=!locked&&skip==-1;
   if(earned)expected.selection_flags&=~peak_lock;
   for(int pass=0;pass<2;pass++){
    ssx3_mode_restore_peak_unlocks(catalog,&detached);
    int complete=0,blocked=0;
    if(memcmp(&detached,&expected,sizeof detached)||
       ssx3_frontend_map_event_completed(&detached,&detached,&events[rival],peak,&complete)||complete!=earned||
       ssx3_frontend_map_event_unlocked(&detached,4,events[rival+1].argument,peak,&blocked)||blocked==earned){
     fprintf(stderr,"Peak unlock row=%u peak=%u skip=%d grade=%d locked=%d pass=%d flags=%x expected=%x\n",
             row,peak,skip,grade,locked,pass,detached.selection_flags,expected.selection_flags);
     return EIO;
    }
   }
  }
 }
 return 0;
}
