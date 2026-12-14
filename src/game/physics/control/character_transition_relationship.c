#include "physics/control/character_transition_relationship.h"
#include "frontend/riders/character_process.h"
#include "player/state/reset.h"
#include "services/game/game_services_data.h"
#include <errno.h>
#include <string.h>
static int signed_byte(uint8_t value){int8_t v;memcpy(&v,&value,1);return v;}
int ssx3_character_transition_relationship_update(struct ssx3_character_transition_relationship *op,
 struct ssx3_game_services_owner *services,struct ssx3_character_process *c,const struct ssx3_player_reset_services *s)
{
 if(!op||!services||!c||!s||s->characters!=c||!s->service_data||s->service_data->owner!=services)return EINVAL;
 if(op->error)return op->error;
 int32_t count;memcpy(&count,&c->active_selections[12],sizeof count);
 if(count>19)return op->error=ERANGE;
 while((int32_t)op->player<count){
  if(c->active_selections[op->player]>=6)return op->error=ERANGE;
  int32_t profile;
  if(!ssx3_character_selected_category(c,op->player,&profile)||profile<0||profile>=3)return op->error=ERANGE;
  int character=c->selections[c->active_selections[op->player]].character;
  if(character<0||character>=10)return op->error=ERANGE;
  while(op->peer<10){
   struct ssx3_character_mode_slot *row=&c->profiles[profile][character].mode_slots[op->peer];
   int points=signed_byte(row->flags)-3;if(points<0)points=0;
   int kind=signed_byte(row->kind),level=points/5;
   if(!((c->active_selections[18]>>8)&255u)){
    int e=ssx3_character_relationship_peer_notice(services,c,s,(int)op->peer,points);if(e)return op->error=e;
   }
   if(kind==0&&level>2){level=2;points=10;}
   else if(kind==1&&level>=4){kind=3;level=2;points=10;}
   else if(kind==2){if(level<1)level=1;else if(level>3){level=3;points=15;}}
   else if(kind==3){if(!level){kind=1;level=3;points=15;}else if(level>4){level=4;points=20;}}
   row->kind=(uint8_t)kind;row->selection=(uint8_t)level;row->flags=(uint8_t)points;
   ++op->peer;
  }
  op->peer=0;++op->player;
 }
 op->player=0;return 0;
}
