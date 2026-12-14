#include "player/manager/selection.h"
#include "services/game/game_services_data.h"
#include "services/modes/game_mode_selection.h"
#include "frontend/riders/character_process.h"
#include <errno.h>
#include <string.h>
static int current(const struct ssx3_character_process *characters,const struct ssx3_game_services_data *data,
 unsigned player,const struct ssx3_character_selection **out)
{
 if(!characters||!data||!out||player>=6)return EINVAL;
 uint32_t slot=characters->active_selections[player];if(slot>=6)return ERANGE;
 *out=&data->current_selections[slot];return 0;
}
int ssx3_player_manager_controller(const struct ssx3_character_process *c,const struct ssx3_game_services_data *d,unsigned p,int32_t *out)
{const struct ssx3_character_selection *s;if(!out)return EINVAL;int e=current(c,d,p,&s);if(e)return e;*out=s->identity;return 0;}
int ssx3_player_manager_selection_value(const struct ssx3_character_process *c,const struct ssx3_game_services_data *d,unsigned p,int32_t *out)
{const struct ssx3_character_selection *s;if(!out)return EINVAL;int e=current(c,d,p,&s);if(e)return e;int8_t value;memcpy(&value,&s->values[0],1);*out=value;return 0;}
int ssx3_player_manager_character(const struct ssx3_character_process *c,const struct ssx3_game_services_data *d,unsigned p,int32_t *out)
{const struct ssx3_character_selection *s;if(!out)return EINVAL;int e=current(c,d,p,&s);if(e)return e;*out=s->character;return 0;}
int ssx3_player_manager_computer_selection(struct ssx3_character_process *c,struct ssx3_game_services_data *d,unsigned p,int32_t character)
{
 if(!c||!d||p>=6)return EINVAL;uint32_t slot=c->active_selections[p];if(slot>=6)return ERANGE;
 struct ssx3_character_selection *s=&d->current_selections[slot];s->identity=-1;
 /* Source 51D20 substitutes selection 0 when bit 2 is set. */
 if(s->flags&4u)s->character=d->current_selections[0].character;
 else {uint8_t byte=(uint8_t)character;memcpy(&s->character,&byte,1);}
 return 0;
}
int ssx3_player_manager_set_variant(struct ssx3_character_process *c,struct ssx3_game_services_data *d,unsigned p,int32_t variant)
{
 if(!c||!d||p>=6)return EINVAL;uint32_t slot=c->active_selections[p];if(slot>=6)return ERANGE;
 uint8_t byte=(uint8_t)variant;memcpy(&d->current_selections[slot].variant,&byte,1);return 0;
}
int ssx3_player_manager_selection_order(struct ssx3_game_mode_selection *s,unsigned index,unsigned value)
{if(!s||index>=6||value>=6)return EINVAL;s->order[index]=(int32_t)value;s->inverse_order[value]=(int32_t)index;return 0;}

int ssx3_player_manager_set_computer_values(const struct ssx3_character_process *c,struct ssx3_game_services_data *d,unsigned selection,int32_t level)
{
 if(!c||!d||selection>=6)return EINVAL;
 uint32_t slot=c->active_selections[selection];if(slot>=6)return ERANGE;
 const struct ssx3_character_selection *s=&c->selections[slot];
 int32_t profile=s->identity==-1?2:(int32_t)(s->flags&1u);
 int32_t character=s->character;if(character<0||character>=10)return ERANGE;
 uint8_t value=(uint8_t)((uint32_t)level*5u);
 for(unsigned i=0;i<7;i++)d->current_values[profile][character][i]=value;
 return 0;
}
