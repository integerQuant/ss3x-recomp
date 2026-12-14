#include "player/player_manager_rules.h"
#include "player/player_owner.h"
#include "frontend/frontend_rules.h"
#include "player/player_manager.h"
#include "player/player_manager_selection.h"
#include "gameplay/gameplay_owner.h"
#include "services/game_process_context.h"
#include "services/game_services.h"
#include "gameplay/rider_metrics.h"
#include <stdint.h>
#include <string.h>
#include <errno.h>
int ssx3_player_manager_apply_rules(struct ssx3_player *p,const struct ssx3_frontend_rules *rules)
{
 if(!p||!rules)return EINVAL;
 uint32_t flags=rules->flags,first=rules->player[0].flags;
 p->effect_value_370=(flags&8u)?3u:(flags&1u)?0u:(first&32u)?2u:1u;
 p->effect_scalar_364=p->reset.scalar_acc;
 if(p->effect_value_370==3)p->effect_scalar_364=0.0f;
 else if(p->effect_value_370==0)p->effect_scalar_364=1.0f;
 if(first&8u)p->reset.scalar_acc=1.0f;
 if(flags&16u)p->effect_value_ad0=2;
 if(flags&2u)p->effect_value_ad4=1;
 int32_t a,b,c;memcpy(&a,&rules->value,4);memcpy(&b,&rules->player[0].word8,4);memcpy(&c,&rules->player[1].word8,4);
 int32_t maximum=a;if(b>maximum)maximum=b;if(c>maximum)maximum=c;
 uint32_t result=(uint32_t)maximum-(uint32_t)a;memcpy(&p->start_delay_ad8,&result,4);
 return 0;
}

int ssx3_player_manager_apply_human_rules(struct ssx3_player *p,const struct ssx3_frontend_rules *r,unsigned i)
{
 if(!p||!r||i>=2||!p->metrics)return EINVAL;
 uint32_t flags=r->flags, player=r->player[i].flags;
 p->effect_value_370=(flags&8u)?3u:(flags&1u)?0u:(player&32u)?2u:1u;
 p->effect_scalar_364=p->reset.scalar_acc;
 if(p->effect_value_370==3)p->effect_scalar_364=0.0f;
 else if(!p->effect_value_370)p->effect_scalar_364=1.0f;
 if(player&8u)p->reset.scalar_acc=1.0f;
 if(flags&16u)p->effect_value_ad0=2;
 if(player&16u){p->effect_value_ad4=0;p->effect_mode_360=0;p->effect_intensity_35c=0.0f;}
 else if(flags&2u)p->effect_value_ad4=1;
 if(player&1u)p->effect_value_ac8=2;
 int32_t a,b,c,own;memcpy(&a,&r->value,4);memcpy(&b,&r->player[0].word8,4);
 memcpy(&c,&r->player[1].word8,4);memcpy(&own,&r->player[i].word8,4);
 int32_t maximum=a;if(b>maximum)maximum=b;if(c>maximum)maximum=c;
 uint32_t delta=(uint32_t)maximum-(uint32_t)own;memcpy(&p->start_delay_ad8,&delta,4);
 if(player&2u)p->speed_stat_override_adc=1;
 if(player&4u)p->metrics->score_scale=0.5f;
 int32_t score;memcpy(&score,&r->player[i].word4,4);ssx3_rider_metrics_set_score(p->metrics,score);
 return 0;
}

int ssx3_player_manager_prepare_computer_values(struct ssx3_player_manager *m,struct ssx3_player *p,struct ssx3_game_services_owner *services)
{
 if(!m||!p||!services||!m->constructed||!m->gameplay||!m->gameplay->process)return EINVAL;
 int present=0,e=ssx3_game_services_kind_access(services,3,&present);if(e)return e;if(!present)return ENODATA;
 e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;if(!present)return ENODATA;
 struct ssx3_game_mode_process *mode=&m->gameplay->process->game_mode;
 int32_t course=mode->selection.course;if(!mode->prepared||course<0||course>=23)return ENODATA;
 int32_t type=mode->map_catalog.course_peak[course];int32_t level=type==2?7:type==1?4:1;
 if(p->selection_index<0||p->selection_index>=6)return ERANGE;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
 return ssx3_player_manager_set_computer_values(characters,data,(unsigned)p->selection_index,level);
}
