#include "services/modes/mode_rival_notice.h"
#include "services/modes/mode_notice.h"
#include "gameplay/awards/apply.h"
#include "services/game/game_services.h"
#include "services/game/game_services_data.h"
#include "frontend/riders/character_process.h"
#include "gameplay/session/ordering.h"
#include "replay/replay_owner.h"
#include <errno.h>
int ssx3_mode_result_rival_notice(struct ssx3_rider_award_services *s,const struct ssx3_game_services_data *data,
 const struct ssx3_native_replay *replay,int32_t event,int32_t course,int32_t rank)
{
 if(!s||!s->services||!s->characters||!data||!replay)return EINVAL;
 if(replay->state!=0&&replay->state<10)return 0;
 if(event!=4&&event!=5)return 0;
 int present,e=ssx3_game_services_kind_access(s->services,1,&present);if(e)return e;
 int32_t selected;e=ssx3_gameplay_ordering_first_selected(s->characters,data,&selected);if(e)return e;
 if(selected<0||selected>=19||s->characters->active_selections[selected]>=6)return ERANGE;
 int character=data->current_selections[s->characters->active_selections[selected]].character;
 if(course<14||course>16)return 0;
 unsigned stage=(unsigned)(course-14),flag=(event==4?22u:25u)+stage;
 /* Each 51140/51F40 acquisition resolves the real kind-1 snapshot and
  * authoritative profile at the same call site as its Source consumer. */
 struct ssx3_character_settings *owner=NULL;
 e=ssx3_game_services_finish_notice_profile(s->services,&owner);if(e)return e;
 if(owner->result_flags[0]&(UINT32_C(1)<<flag))return 0;
 e=ssx3_game_services_finish_notice_profile(s->services,&owner);if(e)return e;
 e=ssx3_mode_notice_remove_group(owner,(event==4?1u:4u)+stage);if(e)return e;
 e=ssx3_game_services_finish_notice_profile(s->services,&owner);if(e)return e;
 e=ssx3_mode_notice_remove_group(owner,flag);if(e)return e;
 if(rank==0){e=ssx3_game_services_finish_notice_profile(s->services,&owner);if(e)return e;owner->result_flags[0]|=UINT32_C(1)<<flag;}
 static const int8_t rivals[3]={3,7,8};
 unsigned id=(event==4?0x73u:0x7fu)+4u*stage+(rank==0?1u:0u)+(character==rivals[stage]?2u:0u);
 e=ssx3_game_services_finish_notice_profile(s->services,&owner);if(e)return e;
 if(!s->random)return ENODATA;
 return ssx3_mode_notice_enqueue(owner,s->random,s->ui,id,0);
}
