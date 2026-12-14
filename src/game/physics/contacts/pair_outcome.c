#include "physics/contacts/pair_response.h"
#include "player/state/owner.h"
#include "player/state/reset.h"
#include "player/state/lifecycle.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_services.h"
#include "services/game/game_services_data.h"
#include "gameplay/session/ordering.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "replay/replay_owner.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/game_random.h"
#include "services/modes/mode_notice.h"
#include "gameplay/awards/apply.h"
#include "gameplay/metrics/metrics.h"
#include "gameplay/metrics/number.h"
#include "audio/gameplay/sound_player_special.h"
#include "physics/control/character_transition_relationship.h"
#include <errno.h>
#include <string.h>
/* The actual Sound operation is shared by all four pair outcomes. */
int ssx3_sound_player_pair(struct ssx3_player *,struct ssx3_player *,const struct ssx3_player_reset_services *,uint8_t,uint8_t);
static int signed_byte(uint8_t byte){int8_t value;memcpy(&value,&byte,1);return value;}
/* A2C50: update the live notice flag/queue and the real renderer RNG. */
int ssx3_character_relationship_peer_notice(struct ssx3_game_services_owner *services,struct ssx3_character_process *c,
 const struct ssx3_player_reset_services *s,int other_character,int points)
{
 if(!s->module||!s->module->replay)return ENODATA;
 int32_t state=s->module->replay->state;if(state!=0&&state<10)return 0;
 int present=0,e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;
 int32_t selected;e=ssx3_gameplay_ordering_first_selected(c,s->service_data,&selected);if(e)return e;
 if(selected<0||selected>=6||c->active_selections[selected]>=6)return ERANGE;
 int current=s->service_data->current_selections[c->active_selections[selected]].character;
 if(current==other_character)return 0;
 if(other_character<0||other_character>=10)return ERANGE;
 struct ssx3_rider_award_services owners={0};
 e=ssx3_game_services_rider_award_profiles_marshaled(services,&owners);if(e)return e;
 if(!owners.flag_settings||!owners.notices)return ENODATA;
 unsigned group=(unsigned)other_character+12u;uint32_t bit=UINT32_C(1)<<group;
 if(owners.flag_settings->result_flags[0]&bit){if(points<5)owners.flag_settings->result_flags[0]&=~bit;return 0;}
 if(!s->module->world||!s->module->world->render)return ENODATA;
 struct ssx3_game_random *random=&s->module->world->render->random;
 int threshold=(int)(ssx3_game_random_next(random)&7u)+15;
 if(points>threshold){
  uint32_t notice=85u+3u*(unsigned)other_character+ssx3_game_random_next(random)%3u;
  e=ssx3_mode_notice_enqueue(owners.notices,random,s->module->ui,notice,0);if(e)return e;
  owners.flag_settings->result_flags[0]|=bit;
 }
 return 0;
}
/* 4BFB0 operates on the saved profile row, not the current option snapshot. */
static int peer_profile(struct ssx3_player *p,struct ssx3_player *other,
 const struct ssx3_player_reset_services *s,unsigned outcome)
{
 if(!s->service_data||!s->service_data->owner)return ENODATA;
 struct ssx3_game_services_owner *services=s->service_data->owner;
 struct ssx3_character_process *c=NULL;int error=0;
 if(!ssx3_game_services_characters(services,&c,&error))return error?error:EIO;
 if(!c||p->selection_index<0||p->selection_index>=6||other->selection_index<0||other->selection_index>=6)return ERANGE;
 /* Source passes other virtual+18 first, then this Player's +18. */
 unsigned first=(unsigned)other->selection_index,second=(unsigned)p->selection_index;
 uint32_t a=c->active_selections[first],b=c->active_selections[second];if(a>=6||b>=6)return ERANGE;
 int32_t profile;if(!ssx3_character_selected_category(c,first,&profile)||profile<0||profile>=3)return ERANGE;
 int owner=c->selections[a].character,peer=c->selections[b].character;
 if(owner<0||owner>=10||peer<0||peer>=10||outcome>3)return ERANGE;
 struct ssx3_character_mode_slot *row=&c->profiles[profile][owner].mode_slots[peer];
 int kind=signed_byte(row->kind),old_level=signed_byte(row->selection),points=signed_byte(row->flags);
 static const int amounts[4]={1,2,4,6};points+=amounts[outcome];int level=points/5;
 if(level>old_level){
  /* Source tests byte 0x3176E9, inside current mapping word 18. */
  if(first==0&&((c->active_selections[18]>>8)&255u)==0){error=ssx3_character_relationship_peer_notice(services,c,s,peer,points);if(error)return error;}
  if(kind==0&&level>2){level=2;points=10;}
  else if(kind==1&&level>3){kind=3;level=2;points=10;}
  else if(kind==2||kind==3){
   if(level<=0){level=1;points=5;}
   else if(level>(kind==2?3:4)){level=kind==2?3:4;points=kind==2?15:20;}
  }
 }
 row->selection=(uint8_t)level;row->flags=(uint8_t)points;row->kind=(uint8_t)kind;return 0;
}
int ssx3_player_pair_outcome(struct ssx3_player *p,struct ssx3_player *other,
 const struct ssx3_player_reset_services *s,uint8_t special,uint8_t bailout)
{
 if(!p||!other||!s)return EINVAL;
 int e=ssx3_sound_player_pair(p,other,s,special,bailout);if(e)return e;
 e=peer_profile(p,other,s,special?(bailout?3u:2u):(bailout?1u:0u));if(e)return e;
 if(special&&bailout){
  if(!other->metrics)return ENODATA;
  ++other->metrics->statistics.knockdowns;
  int32_t slot;e=ssx3_rider_metrics_hud_number(other->metrics,0x2c,0,1.5f,0,&slot);if(e)return e;
  e=ssx3_player_apply_score_gain(other,1.0f,2);if(e)return e;
 }
 return 0;
}
