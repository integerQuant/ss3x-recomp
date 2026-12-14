#include "services/modes/mode_result_service.h"
#include "services/modes/mode_result_records.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_services.h"
#include "services/game/game_services_data.h"
#include "services/modes/game_mode_selection.h"
#include "frontend/menus/rules.h"
#include "frontend/mountain/map.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdio.h>
static int result_publish_error(int line,int error)
{fprintf(stderr,"RESULT_PUBLISH_FAILURE line=%d error=%d\n",line,error);return error;}
#include <string.h>
static int result_index(int course,int event)
{
 static const int8_t map[17][4]={{0,12,14,26},{0,13,14,26},{0,14,14,26},{0,15,14,26},{0,16,14,26},
 {1,17,14,26},{1,18,14,26},{1,19,14,26},{3,20,14,26},{3,21,14,26},{3,22,14,26},
 {2,23,14,26},{2,24,14,26},{2,25,14,26},{4,6,5,7},{4,8,5,9},{4,10,5,11}};
 if(course<0||course>=17)return 26;
 if(event>=6&&event<=11)return event-6;
 for(unsigned i=0;i<2;i++)if(map[course][2*i]==event)return map[course][2*i+1];
 return 26;
}
static int any_rules(const struct ssx3_frontend_rules *r)
{return r->player[0].flags||r->player[0].word4||r->player[0].word8||r->flags||r->value;}
int ssx3_mode_result_submit(struct ssx3_game_services_owner *services,struct ssx3_game_services_data *data,
 struct ssx3_character_process *characters,struct ssx3_game_score_entry scores[26][5],
 const struct ssx3_game_mode_selection *live,const struct ssx3_frontend_map_catalog *catalog,const struct ssx3_frontend_rules *rules,struct ssx3_ui_locale *locale,
 unsigned player,const struct ssx3_game_result *stats,uint32_t score)
{
 if(!services||!data||!characters||!scores||!live||!catalog||!rules||!stats||player>=19)return EINVAL;
 int32_t profile;if(!ssx3_character_selected_category(characters,player,&profile))return EINVAL;
 if(profile>=2)return 0;if(profile<0)return ERANGE;if(player>=6)return ERANGE;
 data->results.slots[profile].value=*stats;data->results.slots[profile].ranking=-1;
 int e=ssx3_mode_result_update_records(characters,catalog,player,stats,-1,-1);if(e)return e;
 int present;e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
 unsigned active=characters->active_selections[player];if(active>=6)return ERANGE;
 int character=characters->selections[active].character;if(character<0||character>=10)return ERANGE;
 struct ssx3_game_mode_selection saved={0};ssx3_game_mode_selection_capture(&saved,characters);
 if(saved.course<0||saved.course>22)return ERANGE;int course=catalog->course_id[saved.course];if(course==22)course=0;
 struct ssx3_character_settings *settings=&characters->profiles[profile][character];
 data->results.new_highscore[profile]=0;data->results.leaderboard_rank[profile]=-1;
 int timed=saved.category==0||saved.category==5;
 if(timed){float value=ssx3_native_original_u32_f32(score);score=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(value,0.01666666753590107f));}
 if(!any_rules(rules)){
  e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
  int index=result_index(course,live->event);
  if(index<26){
   for(unsigned i=0;i<5;i++){
    uint32_t old;memcpy(&old,&scores[index][i].score,4);
    if(timed?score>old:score<old)continue;
    for(unsigned j=4;j>i;j--)scores[index][j]=scores[index][j-1];
    memcpy(&scores[index][i].score,&score,4);scores[index][i].character=character;
    e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;
    char *name=data->current_selections[player].name;
    if(!name[0]){int native_error=0;const char *resolved=NULL;if(!locale||!ssx3_game_services_profile_name(services,locale,player,&resolved,&native_error))return native_error?native_error:ENODATA;if(resolved!=name)return EFAULT;}
    unsigned name_length=0;while(name_length<12&&name[name_length])++name_length;
    if(name_length==12)return ERANGE;
    memcpy(scores[index][i].name,name,name_length+1);
    data->results.leaderboard_rank[profile]=(int32_t)i;
    if(live->base>1){unsigned other=1u-(unsigned)profile;int32_t rank=data->results.leaderboard_rank[other];
     if(rank>=(int32_t)i){++rank;data->results.leaderboard_rank[other]=rank<5?rank:-1;}}
    break;
   }
  }
 }
 int32_t signed_score;memcpy(&signed_score,&score,4);
 e=ssx3_mode_result_update_records(characters,catalog,player,NULL,timed?-1:signed_score,timed?signed_score:-1);if(e)return e;
 if(saved.session==0)data->results.new_highscore[profile]=(uint8_t)ssx3_character_score_update_value(settings,course,live->event,score);
 return 0;
}

#include "services/modes/mode_rank_award.h"
#include "services/modes/mode_rival_notice.h"
#include "services/modes/mode_pending_notice.h"
#include "services/modes/mode_progress_notice.h"
#include "gameplay/awards/apply.h"
#include "replay/replay_owner.h"
/* 50110, exact authored 2F3B7A signed words; -1 is source no-threshold. */
static int32_t award_threshold(const struct ssx3_frontend_map_catalog *catalog,int course,int event)
{
 const int16_t *values=catalog->lodge_targets;
 if(event>=6&&event<=11)return -1;
 if(course<0||course>16)return -1;
 if(course<14)return event==0?values[course]:(int32_t)values[course]*100;
 if(event==4)return values[course];if(event==5)return (int32_t)values[course+3]*100;
 return -1;
}
int ssx3_mode_result_publish_rank(struct ssx3_rider_award_services *s,struct ssx3_game_services_data *data,
 const struct ssx3_game_mode_selection *live,const struct ssx3_native_replay *replay,unsigned player,int32_t rank,int32_t score)
{
 if(!s||!s->services||!s->characters||!data||!live||!s->catalog||!replay||player>=19)return EINVAL;
 int32_t profile;if(!ssx3_character_selected_category(s->characters,player,&profile))return EINVAL;
 if(profile>=2)return 0;if(profile<0)return ERANGE;
 data->results.slots[profile].ranking=rank;
 int present,e=ssx3_game_services_kind_access(s->services,0,&present);if(e)return result_publish_error(__LINE__,e);
 unsigned active=s->characters->active_selections[player];if(active>=6)return ERANGE;
 int character=s->characters->selections[active].character;if(character<0||character>=10)return ERANGE;
 struct ssx3_game_mode_selection saved={0};ssx3_game_mode_selection_capture(&saved,s->characters);
 if(saved.course<0||saved.course>22)return ERANGE;int course=s->catalog->course_id[saved.course];if(course==22)course=0;
 int event=live->event,medal=rank>=0&&rank<=2?rank+1:-1;
 if(event==4||event==5)medal=rank==0?1:-1;
 if(saved.session==0){e=ssx3_mode_result_rival_notice(s,data,replay,event,course,rank);if(e)return result_publish_error(__LINE__,e);}
 if(medal==-1)return 0;
 if(saved.session==0){
  e=ssx3_mode_result_flush_pending_notices(s,replay);if(e)return result_publish_error(__LINE__,e);
  if(event!=4&&event!=5){e=ssx3_mode_result_progress_notices(s,data,replay);if(e)return result_publish_error(__LINE__,e);}
 }
 e=ssx3_game_services_kind_access(s->services,13,&present);if(e)return result_publish_error(__LINE__,e);
 if(saved.session!=0||saved.category==4)return 0;
 int32_t threshold=award_threshold(s->catalog,course,event);
 if(threshold!=-1){
  if(event==0||event==4){if(score<=threshold*60)medal=0;}
  else if(score>=threshold)medal=0;
 }
 return ssx3_mode_result_apply_rank_award(s,data,replay,profile,character,course,event,medal);
}
