#include "gameplay/rider_award_special.h"
#include "gameplay/rider_award_apply.h"
#include "gameplay/rider_award_notice_threshold.h"
#include "gameplay/rider_metrics.h"
#include "gameplay/rider_metrics_hud_number.h"
#include <errno.h>
int ssx3_rider_award_special(struct ssx3_rider_award_services *s,struct ssx3_rider_metrics *m,int32_t kind,int32_t amount){
 if(!s||!m||!m->player||!s->live_phase)return EINVAL;
 int32_t phase=*s->live_phase;if(!amount||(phase!=0&&phase<10))return 0;
 int32_t identity,profile,character;int e=ssx3_rider_award_acquire_kind13(s);if(e)return e;
 e=ssx3_rider_award_player_identity(m->player,&identity);if(e)return e;
 e=ssx3_rider_award_notice_threshold(identity,(uint32_t)amount,s->notice_profile,s->flag_settings,s->catalog,s->notices,s->random,s->ui);if(e)return e;
 e=ssx3_rider_award_player_identity(m->player,&identity);if(e)return e;
 e=ssx3_rider_award_resolve_profile(s,identity,&profile,&character);if(e)return e;
 e=ssx3_rider_award_apply(s,profile,character,(uint32_t)amount);if(e)return e;
 int32_t slot;e=ssx3_rider_metrics_hud_number(m,24,amount,0.7f,0,&slot);if(e)return e;
 if((uint32_t)kind>=4u)return 0;
 static const int32_t kinds[4]={47,46,48,49};
 int32_t subject=kind==2?(int32_t)m->chain_count:kind==3?amount:0;
 return ssx3_rider_metrics_hud_number(m,kinds[kind],amount,kind==3?1.5f:2.5f,subject,&slot);
}
