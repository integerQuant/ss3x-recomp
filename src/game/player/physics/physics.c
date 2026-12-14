#include "player/physics/physics.h"
#include "player/state/owner.h"
#include "physics/contacts/collision.h"
#include <errno.h>

int ssx3_player_physics_construct(struct ssx3_player *player,struct ssx3_renderer *renderer,
 const struct ssx3_player_effects_process *effects)
{
 if(!player||!renderer||!effects)return EINVAL;
 struct ssx3_player_physics *owner=&player->physics;
 if(owner->construction_started)return EBUSY;
 owner->construction_started=1;
 /*429C0's two actual time words and adjusted Player scalar.49200's
  * collision pointer belongs to the same fresh zeroed native allocation. */
 owner->ground.previous_tick=0;owner->ground.entered_tick=0;
 player->pose_twist_lift_388=0.0f;
 ssx3_player_physics_begin_construct(owner);
 int error=ssx3_player_effects_construct(player,renderer,effects);if(error)return error;
 ssx3_player_physics_finish_construct(owner);owner->constructed=1;return 0;
}
int ssx3_player_physics_close(struct ssx3_player *player)
{
 if(!player)return EINVAL;
 struct ssx3_player_physics *owner=&player->physics;
 if(!owner->construction_started)return 0;
 int error=ssx3_player_effects_close(player);if(error)return error;
 /*Authentic19510 tail-jumps485B0 after the eleven reverse effect dtors. */
 ssx3_player_board_collision_close(&player->motion);
 owner->constructed=0;owner->construction_started=0;return 0;
}
int32_t ssx3_player_physics_mode(const struct ssx3_player_physics *owner)
{return owner->mode;}
/* 31130 writes the mode-six animation subowner's initial selector before
 * constructing the later embedded effects. */
void ssx3_player_physics_begin_construct(struct ssx3_player_physics *owner)
{owner->animation_state.selection_state=0;}
/* 317D3 joins the embedded Physics to its enclosing Player; native
 * containment supplies that identity directly. The two stores follow. */
void ssx3_player_physics_finish_construct(struct ssx3_player_physics *owner)
{owner->mode=6;owner->submode=14;}
