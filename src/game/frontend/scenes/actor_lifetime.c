#include "frontend/scenes/actor.h"
#include "rendering/textures/texture_table.h"

int ssx3_menu_actor_destroy_fields(struct ssx3_menu_actor *actor,struct ssx3_renderer *renderer)
{
 if(!actor||!renderer||!ssx3_menu_actor_stop(actor,renderer))return 0;
 /* Keep Source operation admission across real MAIN resource destruction.
  * Actual actor start/stop refuse this same busy owner on reentry. */
 actor->stop_busy=1;
 for(unsigned i=0;i<256;i++) {
  int32_t selector=actor->saved_textures[i].selector;
  if(selector>=0&&!ssx3_renderer_texture_remove(renderer,(unsigned)selector)) {
   actor->stop_busy=0;return 0;
  }
  actor->saved_textures[i].selector=-1;
  actor->saved_textures[i].name[0]=0;
 }
 actor->stop_busy=0;return 1;
}

int ssx3_menu_actor_pair_construct(struct ssx3_menu_actor actors[2],const float identity[8])
{
 if(!actors||!identity)return 0;
 for(unsigned i=0;i<2;i++)if(!ssx3_menu_actor_construct(&actors[i],identity))return 0;
 return 1;
}
int ssx3_menu_actor_pair_stop(struct ssx3_menu_actor actors[2],struct ssx3_renderer *renderer)
{
 if(!actors||!renderer)return 0;
 for(unsigned i=0;i<2;i++)if(!ssx3_menu_actor_stop(&actors[i],renderer))return 0;
 return 1;
}
int ssx3_menu_actor_pair_destroy_fields(struct ssx3_menu_actor actors[2],struct ssx3_renderer *renderer)
{
 if(!ssx3_menu_actor_pair_stop(actors,renderer))return 0;
 for(unsigned i=2;i;i--)if(!ssx3_menu_actor_destroy_fields(&actors[i-1],renderer))return 0;
 return 1;
}
