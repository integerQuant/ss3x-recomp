#include "services/modes/mode_pending_notice.h"
#include "services/modes/mode_notice.h"
#include "gameplay/awards/apply.h"
#include "services/game/game_services.h"
#include "frontend/riders/character_settings.h"
#include "replay/replay_owner.h"
#include <errno.h>
static int flag_get(struct ssx3_rider_award_services *s,unsigned bit,int *set)
{struct ssx3_character_settings *flags;int e=ssx3_game_services_finish_notice_profile(s->services,&flags);if(e)return e;*set=!!(flags->result_flags[bit/32]&(UINT32_C(1)<<(bit%32)));return 0;}
static int flag_set(struct ssx3_rider_award_services *s,unsigned bit,int value)
{struct ssx3_character_settings *flags;int e=ssx3_game_services_finish_notice_profile(s->services,&flags);if(e)return e;uint32_t mask=UINT32_C(1)<<(bit%32);if(value)flags->result_flags[bit/32]|=mask;else flags->result_flags[bit/32]&=~mask;return 0;}
static int process_one(struct ssx3_rider_award_services *s,unsigned stage,int alternate,unsigned choice)
{
 unsigned gate=(alternate?35u:34u)+2u*stage;int set,e=flag_get(s,gate,&set);if(e||set)return e;
 if(choice){e=flag_set(s,gate,1);if(e)return e;}
 /* A2490/A25C0 group starts, computed by the source 9FE40 initializer. */
 unsigned id=(alternate?237u:235u)+4u*stage+choice;
 struct ssx3_character_settings *notices;e=ssx3_game_services_finish_notice_profile(s->services,&notices);if(e)return e;
 return ssx3_mode_notice_enqueue(notices,s->random,s->ui,id,0);
}
int ssx3_mode_result_flush_pending_notices(struct ssx3_rider_award_services *s,const struct ssx3_native_replay *replay)
{
 if(!s||!s->services||!replay)return EINVAL;
 if(replay->state!=0&&replay->state<10)return 0;
 for(unsigned alternate=0;alternate<2;alternate++)for(unsigned stage=0;stage<3;stage++){
  unsigned first=(alternate?42u:40u)+4u*stage;int set,e=flag_get(s,first,&set);if(e)return e;
  unsigned choice=0,selected=first;
  if(!set){selected=first+1;choice=1;e=flag_get(s,selected,&set);if(e)return e;}
  if(set){e=process_one(s,stage,(int)alternate,choice);if(e)return e;e=flag_set(s,selected,0);if(e)return e;}
 }
 return 0;
}

/* A0530: gate and defer one result notice; the first source argument is
 * unused. Each flag operation goes through the actual kind-1 accessor. */
int ssx3_mode_result_defer_notice(struct ssx3_rider_award_services *s,const struct ssx3_native_replay *replay,unsigned event,int choice)
{
 if(!s||!s->services||!replay)return EINVAL;
 if(replay->state!=0&&replay->state<10)return 0;
 if(event<6||event>11)return 0;
 unsigned n=event-6,stage=n%3,alternate=n/3,gate=34+2*stage+alternate,bit=40+4*stage+2*alternate+(choice!=0);
 int set,e=flag_get(s,gate,&set);if(e||set)return e;
 return flag_set(s,bit,1);
}
/* A0610: the paired peak flags have two distinct kind-1 accesses. */
int ssx3_mode_result_mark_peak_notice(struct ssx3_rider_award_services *s,const struct ssx3_native_replay *replay,unsigned peak)
{
 if(!s||!s->services||!replay)return EINVAL;
 if(replay->state!=0&&replay->state<10)return 0;
 if(peak>=3)return 0;
 int e=flag_set(s,28+2*peak,1);if(e)return e;
 return flag_set(s,29+2*peak,1);
}
