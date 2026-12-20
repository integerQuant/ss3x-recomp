#include <stdlib.h>
#include "frontend/mountain/map.h"
#include "frontend/riders/character_process.h"
#include "services/modes/mode_rank_award.h"

static int check_peak_unlocks(const struct ssx3_frontend_map_catalog *catalog,
 const struct ssx3_character_process *characters)
{
 for(uint32_t i=0;i<24;i++){
  uint32_t course=i==23?UINT32_MAX:i;
  struct ssx3_character_settings detached={.return_station=course},expected;
  memcpy(&expected,&detached,sizeof expected);
  expected.return_station=course>=17&&course<=21?course:17;
  for(unsigned pass=0;pass<2;pass++){
   ssx3_mode_restore_career(catalog,&detached);
   if(memcmp(&detached,&expected,sizeof detached))return EIO;
  }
 }
 for(unsigned row=0;row<2;row++)for(unsigned peak=0;peak<3;peak++){
  const struct ssx3_frontend_map_event *events=row?catalog->second+peak*5:catalog->first+peak*4;
  int rival=row?3:peak==2?1:2;
  uint32_t rival_lock=UINT32_C(1)<<(6+row*3+peak),peak_lock=UINT32_C(1)<<(14+row*3+peak);
  for(int skip=-1;skip<=rival;skip++)for(int grade=0;grade<4;grade++)for(int locked=0;locked<2;locked++){
   struct ssx3_character_settings detached={0},expected;
   detached.return_station=21;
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
    ssx3_mode_restore_career(catalog,&detached);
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

static int check_live_peak_profiles(void)
{
 struct ssx3_character_process *c=calloc(1,sizeof *c);
 if(!c)return ENOMEM;
 ssx3_character_process_construct(c);
 for(unsigned i=0;i<6;i++)c->active_selections[i]=i;
 const struct ssx3_character_settings *mapped=NULL,*raw=NULL;
 int e=EIO;
 c->active_selections[0]=3;c->active_selections[3]=0;
 c->selections[3].character=7;c->selections[3].identity=0;c->selections[3].flags=0;
 c->selections[1].character=5;c->selections[1].identity=1;c->selections[1].flags=1;
 if(ssx3_frontend_map_world_profiles(c,0,&mapped,&raw)||mapped!=&c->profiles[0][7]||raw!=mapped)goto done;
 if(ssx3_frontend_map_world_profiles(c,1,&mapped,&raw)||mapped!=&c->profiles[1][5]||raw!=&c->profiles[0][7])goto done;
 c->selections[3].identity=-1;
 if(ssx3_frontend_map_world_profiles(c,0,&mapped,&raw)||mapped!=&c->profiles[2][7]||raw!=&c->profiles[0][7])goto done;
 c->selections[3].character=-1;
 if(ssx3_frontend_map_world_profiles(c,1,&mapped,&raw)!=ERANGE)goto done;
 c->active_selections[0]=6;
 if(!ssx3_frontend_map_world_profiles(c,0,&mapped,&raw))goto done;
 e=0;
done:
 free(c);return e;
}
