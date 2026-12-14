#include "player/speech/speech_identity.h"
#include "player/state/owner.h"
#include "services/game/game_services.h"
#include "services/game/game_services_data.h"
#include "frontend/riders/character_process.h"
#include <errno.h>
int32_t ssx3_player_speech_rank(const struct ssx3_player *p)
{return p->course_rank_164;}
int ssx3_player_speech_identity(struct ssx3_game_services_owner *services,const struct ssx3_game_services_data *data,const struct ssx3_player *player,int variant,int32_t *out)
{
 if(!services||!data||!player||!out)return EINVAL;
 if(player->selection_index<0||player->selection_index>=6)return ERANGE;
 struct ssx3_character_process *characters=NULL;int error=0;
 if(!ssx3_game_services_characters(services,&characters,&error))return error?error:EIO;
 if(!characters)return ENODATA;
 uint32_t mapped=characters->active_selections[player->selection_index];if(mapped>=6)return ERANGE;
 const struct ssx3_character_selection *selection=&data->current_selections[mapped];
 *out=variant?selection->variant:selection->character;return 0;
}
