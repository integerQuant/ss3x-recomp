#include "gameplay/game_view_target.h"
#include "player/player_owner.h"
#include <errno.h>
#include <limits.h>
int ssx3_game_view_target_bind(struct ssx3_game_view_target *target,struct ssx3_player *player)
{
 if(!target||!player||target->player)return EINVAL;
 if(player->camera_borrowers==UINT_MAX)return EOVERFLOW;
 ++player->camera_borrowers;target->player=player;return 0;
}
int ssx3_game_view_target_close(struct ssx3_game_view_target *target)
{
 if(!target)return EINVAL;if(!target->player)return 0;
 if(!target->player->camera_borrowers)return EINVAL;
 --target->player->camera_borrowers;target->player=NULL;return 0;
}
const float *ssx3_game_view_target_velocity(const struct ssx3_game_view_target *target)
{return target->player->velocity;}
const float *ssx3_game_view_target_direction(const struct ssx3_game_view_target *target)
{return target->player->transform+4;}
int32_t ssx3_game_view_target_identity(const struct ssx3_game_view_target *target)
{return target->player->selection_index;}

int ssx3_game_view_target_replace(struct ssx3_game_view_target *target,struct ssx3_player *player)
{
 if(!target||!player)return EINVAL;if(target->player==player)return 0;
 if(player->camera_borrowers==UINT_MAX)return EOVERFLOW;
 if(target->player&&!target->player->camera_borrowers)return EINVAL;
 ++player->camera_borrowers;if(target->player)--target->player->camera_borrowers;target->player=player;return 0;
}
