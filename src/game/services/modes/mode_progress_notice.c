#include "services/modes/mode_progress_notice.h"
#include "services/modes/mode_notice.h"
#include "gameplay/awards/apply.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_services.h"
#include "services/game/game_services_data.h"
#include "gameplay/session/ordering.h"
#include "services/numeric/game_random.h"
#include "replay/replay_owner.h"
#include <errno.h>
static int kind1(struct ssx3_rider_award_services *s){int present;return ssx3_game_services_kind_access(s->services,1,&present);}
int ssx3_mode_next_rival_invitation(const struct ssx3_character_settings *mapped,
 struct ssx3_character_settings *scores,const struct ssx3_character_settings *inbox,unsigned discipline)
{
 if(!mapped||!scores||!inbox||discipline>1)return -1;
 for(unsigned stage=0;stage<3;stage++){
  unsigned offset=3*discipline+stage;
  if(inbox->result_flags[0]&(UINT32_C(1)<<(1+offset)))continue;
  /* A20C0 checks invitations before the medal unlocks a rival. Taking
   * that challenge immediately can leave the invitation bit clear forever.
   * A completed rival must not hold up the next peak's invitation. */
  /* Peaks can also be reached via earnings, exploration or the other
   * discipline, so only this stage's lock determines its eligibility. */
  if(mapped->selection_flags&(UINT32_C(1)<<(6+offset)))continue;
  const struct ssx3_character_score *score=ssx3_character_score_for_event(scores,14+(int)stage,4+(int)discipline);
  if(score&&!score->state)return (int)stage;
 }
 return -1;
}
int ssx3_mode_result_progress_notices(struct ssx3_rider_award_services *s,const struct ssx3_game_services_data *data,const struct ssx3_native_replay *replay)
{
 if(!s||!s->services||!s->characters||!data||!replay)return EINVAL;
 if(replay->state!=0&&replay->state<10)return 0;
 int e=kind1(s);if(e)return e;int32_t selected;
 e=ssx3_gameplay_ordering_first_selected(s->characters,data,&selected);if(e)return e;
 if(selected<0||selected>=19||s->characters->active_selections[selected]>=6)return ERANGE;
 int character=data->current_selections[s->characters->active_selections[selected]].character;
 int32_t profile;if(character<0||character>=10||!ssx3_character_selected_category(s->characters,0,&profile)||profile<0||profile>=3)return ERANGE;
 const struct ssx3_character_settings *mapped=&s->characters->profiles[profile][character];
 static const int8_t rival[3]={3,7,8};
 unsigned zero=s->characters->active_selections[0];if(zero>=6)return ERANGE;
 int score_character=data->current_selections[zero].character;if(score_character<0||score_character>=10)return ERANGE;
 struct ssx3_character_settings *scores=&s->characters->profiles[profile][score_character];
 for(unsigned discipline=0;discipline<2;discipline++){
  struct ssx3_character_settings *inbox;
  e=ssx3_game_services_finish_notice_profile(s->services,&inbox);if(e)return e;
  int stage=ssx3_mode_next_rival_invitation(mapped,scores,inbox,discipline);
  if(stage<0)continue;
  if(!s->random)return ENODATA;
  unsigned offset=3*discipline+(unsigned)stage;
  unsigned id=6*offset+(character==rival[stage]?3u:0u)+(ssx3_game_random_next(s->random)%3);
  e=ssx3_mode_notice_enqueue(inbox,s->random,s->ui,id,0);if(e)return e;
  inbox->result_flags[0]|=UINT32_C(1)<<(1+offset);
 }
 return 0;
}

/* A2390: choose an unqueued authored peak notice that excludes the rider.
 * 9FE40 resolves the six original group starts to 139,155,...,219. */
int ssx3_mode_result_peak_notice(struct ssx3_rider_award_services *s,const struct ssx3_game_services_data *data,const struct ssx3_native_replay *replay,unsigned peak)
{
 static const uint8_t excluded[6][8]={{4,9,8,7,0,1,6,2},{2,6,1,0,7,8,9,4},{2,6,5,1,3,0,8,9},{2,6,5,1,3,0,8,9},{2,5,1,3,0,7,9,4},{2,5,1,3,0,7,9,4}};
 static const uint8_t rival[3]={3,7,8};
 if(!s||!s->services||!s->characters||!data||!replay)return EINVAL;
 if(replay->state!=0&&replay->state<10)return 0;
 int e=kind1(s);if(e)return e;int32_t selected;
 e=ssx3_gameplay_ordering_first_selected(s->characters,data,&selected);if(e)return e;
 if(selected<0||selected>=19||s->characters->active_selections[selected]>=6)return ERANGE;
 int character=data->current_selections[s->characters->active_selections[selected]].character;
 if(peak>=3)return 0;
 for(unsigned bit=28+2*peak;bit<=29+2*peak;bit++){struct ssx3_character_settings *flags;e=ssx3_game_services_finish_notice_profile(s->services,&flags);if(e)return e;if(flags->result_flags[bit/32]&(UINT32_C(1)<<(bit%32)))return 0;}
 unsigned group=2*peak+(character==rival[peak]);unsigned candidates[16],count=0,base=139+16*group;
 for(unsigned i=0;i<16;i++){
  if(excluded[group][i/2]==character)continue;
  struct ssx3_character_settings *notices;e=ssx3_game_services_finish_notice_profile(s->services,&notices);if(e)return e;
  if(notices->result_enabled>SSX3_INBOX_CAPACITY)return ENODATA;
  unsigned id=base+i,j;for(j=0;j<notices->result_enabled;j++)if(notices->challenges[j].value==id)break;
  if(j==notices->result_enabled)candidates[count++]=id;
 }
 if(!count)return 0;
 if(!s->random)return ENODATA;unsigned id=candidates[ssx3_game_random_next(s->random)%count];
 struct ssx3_character_settings *notices;e=ssx3_game_services_finish_notice_profile(s->services,&notices);if(e)return e;
 return ssx3_mode_notice_enqueue(notices,s->random,s->ui,id,0);
}
