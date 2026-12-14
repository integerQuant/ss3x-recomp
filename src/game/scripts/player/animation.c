#include "scripts/player/player_script.h"
#include "player/state/owner.h"
#include "player/animation/initial_animation.h"
#include "frontend/animation/owner.h"
#include "player/state/reset.h"
#include <errno.h>

/* 22F70's actual 1F100(13), 1F0E0(3), 20D750 and 20E0B0(5). */
int ssx3_player_script_enter_animation(struct ssx3_player *p,struct ssx3_animation_process *process,
 const struct ssx3_menu_animation_catalog *catalog,struct ssx3_game_random *random,const float identity[8],
 const struct ssx3_player_reset_services *reset)
{
 if(!p||!process||!catalog||!random||!identity||!reset||!p->load_prefix.animation.animation)return EINVAL;
 int error=ssx3_player_enter_script_physics(p,reset);if(error)return error;
 ssx3_menu_animation_owner_reset(p->load_prefix.animation.animation,identity);
 return ssx3_player_initial_animation_select(&p->load_prefix.animation,process,catalog,random,
  p->load_prefix.character_mask,5,identity);
}

/* 25307..25327: when the first event list becomes empty, the actual
 * RiderAnim channel returns to selection 5. Caller has already established
 * changed bit 2, absent bit 1, and the real zero event count. */
int ssx3_player_script_empty_animation(struct ssx3_player *p,struct ssx3_animation_process *process,
 const struct ssx3_menu_animation_catalog *catalog,struct ssx3_game_random *random,const float identity[8])
{
 if(!p||!process||!catalog||!random||!identity||!p->load_prefix.animation.animation)return EINVAL;
 return ssx3_player_initial_animation_select(&p->load_prefix.animation,process,catalog,random,
  p->load_prefix.character_mask,5,identity);
}
