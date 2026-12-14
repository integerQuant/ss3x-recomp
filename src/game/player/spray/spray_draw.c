#include "player/spray/spray.h"
#include "player/state/owner.h"
#include "frontend/scenes/particles.h"
#include "rendering/renderer/internal.h"
#include <errno.h>
int ssx3_player_spray_draw(struct ssx3_player_spray *spray,const struct ssx3_player *player,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_menu_particle_modes *modes)
{
 if(!spray||!player||!r||!banks)return EINVAL;
 if(!player->effect_draw_visible)return 0;
 for(unsigned i=0;i<10;i++){
  struct ssx3_game_derived_particle *entry=&spray->emitter[i];
  if(!entry->base)return ENODATA;
  if(entry->base->enabled&&entry->base->active_entries>0){int e=ssx3_game_derived_particle_draw(entry,7,r,banks,modes);if(e)return e;}
 }
 return 0;
}
