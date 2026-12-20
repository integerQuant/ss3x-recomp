#include "services/errors/diagnostics.h"
#include "services/modes/mode_rank_award.h"
#include "services/modes/mode_trophy.h"
#include "services/modes/mode_pending_notice.h"
#include "services/modes/mode_progress_notice.h"
#include "gameplay/awards/apply.h"
#include "gameplay/awards/complete.h"
#include "frontend/riders/character_process.h"
#include "services/modes/game_mode_selection.h"
#include "services/game/game_score_defaults.h"
#include "services/game/game_services.h"
#include "frontend/mountain/map.h"
#include <errno.h>
#include <stdio.h>
static int rank_award_error(int line,int error)
{fprintf(stderr,"RANK_AWARD_FAILURE line=%d error=%d\n",line,error);return error;}
int ssx3_game_services_award_words_borrow_marshaled(struct ssx3_game_services_owner *,struct ssx3_mode_award_words **);
int ssx3_rider_award_grant_other(struct ssx3_rider_award_services *,int32_t,int32_t,unsigned);
static int kind(struct ssx3_rider_award_services*s,unsigned n){int present;return ssx3_game_services_kind_access(s->services,n,&present);}
static int grant(struct ssx3_rider_award_services*s,int p,int c,unsigned id)
{
 if(id<14)return ssx3_rider_award_grant_other(s,p,c,id);
 if(id<17)return ssx3_rider_award_grant_peak(s,p,c,(id-5)%3,(id-5)/3);
 return ssx3_mode_grant_trophy(s,p,c,id);
}
/* Authored 2F3298 and 2F3A22, including the source indexing. */
static uint32_t amount(const struct ssx3_frontend_map_catalog *catalog,int course,int event,int medal)
{
 if(medal<0||medal>3)return 0;
 if(event>=6&&event<=11){unsigned row=3u*(unsigned)(event-6)+(unsigned)(medal<=1?2:3-medal);return catalog->competition_events[row][9]*100u;}
 uint32_t result=0;for(unsigned i=0;i<17;i++)if(catalog->competition_awards[i][0]==(uint32_t)course)result=catalog->competition_awards[i][medal+1]*100u;return result;
}
struct challenge_progress {int rival_available,peak_available,notice;};

static struct challenge_progress challenge_progress(const struct ssx3_frontend_map_catalog *catalog,
 struct ssx3_character_settings *v,unsigned peak,unsigned row,int restoring)
{
 struct challenge_progress progress={0};
 for(unsigned i=0;i<5;i++){
  int event=catalog->score_requirements[peak][row][i][0];
  if(event==-1){progress.notice=1;break;}
  int course=catalog->score_requirements[peak][row][i][1];
  struct ssx3_character_score *entry=ssx3_character_score_for_event(v,course,event);
  int rival=event==4||event==5;
  if(rival)progress.rival_available=1;
  if(!entry||entry->selection==-1||
     (restoring&&(!entry->state||entry->selection<0||entry->selection>(rival?1:3)))){
   progress.notice=!progress.rival_available;
   break;
  }
  if(rival)progress.peak_available=1;
 }
 return progress;
}

void ssx3_mode_restore_career(const struct ssx3_frontend_map_catalog *catalog,struct ssx3_character_settings *v)
{
 if(v->return_station>=22||catalog->course_station[v->return_station]!=1)
  v->return_station=SSX3_GREEN_STATION;
 for(unsigned row=0;row<2;row++)for(unsigned peak=0;peak<3;peak++){
  uint32_t rival=UINT32_C(1)<<(6+3*row+peak),challenge=UINT32_C(1)<<(14+3*row+peak);
  if((v->selection_flags&(rival|challenge))!=challenge)continue;
  if(challenge_progress(catalog,v,peak,row,1).peak_available)v->selection_flags&=~challenge;
 }
}

int ssx3_mode_result_apply_rank_award(struct ssx3_rider_award_services *s,struct ssx3_game_services_data *data,const struct ssx3_native_replay *replay,int32_t profile,int32_t character,int32_t course,int32_t event,int32_t medal)
{
 if(!s||!s->characters||!s->catalog||!s->services||!data||!replay||profile<0||profile>=3||character<0||character>=10||course<0||course>=23)return EINVAL;
 ssx3_diagnostic("award profile=%d rider=%d course=%d event=%d medal=%d",profile,character,course,event,medal);
 int e=kind(s,11);if(e)return rank_award_error(__LINE__,e);
 struct ssx3_character_settings *v=&s->characters->profiles[profile][character];
 struct ssx3_character_score *score=ssx3_character_score_for_event(v,course,event);if(!score){fprintf(stderr,"RANK_AWARD_SCORE_MISSING profile=%d character=%d course=%d event=%d\n",profile,character,course,event);return rank_award_error(__LINE__,ENODATA);}
 int row=-1;for(unsigned p=0;p<3&&row<0;p++)for(unsigned r=0;r<4&&row<0;r++)for(unsigned i=0;i<5;i++){
  int ev=s->catalog->score_requirements[p][r][i][0],co=s->catalog->score_requirements[p][r][i][1];
  if(ev==event&&((event>=6&&event<=11)||co==course)){row=(int)r;break;}}
 int peak=event>=6&&event<=11?(event-6)%3:s->catalog->course_peak[course];
 if(peak<0||peak>=3||row<0)return ERANGE;
 int old=score->selection;e=kind(s,0);if(e)return rank_award_error(__LINE__,e);uint32_t award=amount(s->catalog,course,event,medal);
 int base=event<=3?17:event==4?20:event==5?23:event<=8?26:29;int id=base+peak;
 struct ssx3_game_mode_selection saved={0};ssx3_game_mode_selection_capture(&saved,s->characters);
 if((medal==0||medal==1)&&score->flags==0){if(id<0||id>=32)return ERANGE;e=grant(s,profile,character,(unsigned)id);if(e)return rank_award_error(__LINE__,e);}
 else if((medal==2||medal==3)&&event>=6&&event<=11&&saved.session==0){e=ssx3_mode_result_defer_notice(s,replay,(unsigned)event,medal==2);if(e)return rank_award_error(__LINE__,e);}
 int improved=medal!=-1&&(old==-1||medal<old),before=0,after=0;
 if(improved){
  e=ssx3_game_services_finish_completion(s->services,s->catalog,s->characters,profile,character,(unsigned)peak,(unsigned)row,&before);if(e)return rank_award_error(__LINE__,e);
  e=ssx3_rider_award_apply(s,profile,character,award);if(e)return rank_award_error(__LINE__,e);
  ssx3_character_score_update_rank(s->characters,v,course,event,medal);
  e=ssx3_game_services_finish_completion(s->services,s->catalog,s->characters,profile,character,(unsigned)peak,(unsigned)row,&after);if(e)return rank_award_error(__LINE__,e);
  if(after&&!before){e=ssx3_rider_award_grant_peak(s,profile,character,(unsigned)peak,(unsigned)row);if(e)return rank_award_error(__LINE__,e);}
 }else{
  ssx3_character_score_update_rank(s->characters,v,course,event,medal);award>>=1;
  e=ssx3_rider_award_apply(s,profile,character,award);if(e)return rank_award_error(__LINE__,e);
 }
 int perfect;e=ssx3_game_services_finish_all_perfect(s->services,s->catalog,s->characters,profile,character,&perfect);if(e)return rank_award_error(__LINE__,e);
 if(perfect&&!(v->summary&1)){e=grant(s,profile,character,0);if(e)return rank_award_error(__LINE__,e);}
 struct ssx3_mode_award_words *words=NULL;e=ssx3_game_services_award_words_borrow_marshaled(s->services,&words);if(e)return rank_award_error(__LINE__,e);if(!words)return ENODATA;
 words->amount=award;words->medal=medal;words->initialized=1;
 if(medal==-1)return 0;
 struct challenge_progress progress=challenge_progress(s->catalog,v,(unsigned)peak,(unsigned)row,0);
 ssx3_diagnostic("progress peak=%d group=%d rival=%d challenge=%d amount=%u",peak,row,progress.rival_available,progress.peak_available,award);
 if(progress.notice&&saved.session==0){
  e=ssx3_mode_result_peak_notice(s,data,replay,(unsigned)peak);if(e)return rank_award_error(__LINE__,e);
 }
 if(!progress.rival_available)return 0;
 v->selection_flags&=~(UINT32_C(1)<<((row==0?6:9)+peak));
 if(saved.session==0){e=ssx3_mode_result_mark_peak_notice(s,replay,(unsigned)peak);if(e)return rank_award_error(__LINE__,e);}
 if(progress.peak_available)v->selection_flags&=~(UINT32_C(1)<<((row==0?14:17)+peak));
 return 0;
}
