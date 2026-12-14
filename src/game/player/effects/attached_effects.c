#include "player/effects/attached_effects.h"
#include "frontend/scenes/particles.h"
#include "scene/particles/allocation.h"
#include <errno.h>

int ssx3_player_attached_construct(struct ssx3_player_attached_effects *owner,
 struct ssx3_player *player,struct ssx3_menu_particle_shared *shared)
{
 if(!owner||!player||!shared)return EINVAL;
 if(owner->player||owner->collection)return EBUSY;
 owner->player=player;
 return ssx3_player_particle_collection_create(&owner->collection,shared,player);
}
int ssx3_player_attached_close(struct ssx3_player_attached_effects *owner)
{
 if(!owner)return EINVAL;
 if(!ssx3_particle_collection_close(&owner->collection))return EIO;
 owner->player=NULL;return 0;
}
/* 13F690 deliberately only clears the fifteen handles, even if the caller
 * failed to destroy a previous attachment. */
void ssx3_player_bolt_on_reset(struct ssx3_player_bolt_on *owner)
{
 for(unsigned i=0;i<15;i++)owner->entries[i].slot=-1;
}
void ssx3_player_bolt_on_construct(struct ssx3_player_bolt_on *owner,
 struct ssx3_player *player,struct ssx3_player_attached_effects *attached)
{
 owner->enabled=1;owner->player=player;owner->attached=attached;
 ssx3_player_bolt_on_reset(owner);
}
int ssx3_player_bolt_on_close(struct ssx3_player_bolt_on *owner)
{
 if(!owner||!owner->attached||!owner->attached->collection)return EINVAL;
 for(unsigned i=0;i<15;i++) {
  int32_t slot=owner->entries[i].slot;
  if(slot!=-1) {
   if(slot<0||!ssx3_particle_collection_remove(owner->attached->collection,(unsigned)slot))return EIO;
   owner->entries[i].slot=-1;
  }
 }
 return 0;
}
/* 13F6F0 returns zero for a full BoltOn table, as the source does; the
 * 135300 full-collection result still consumes the selected table index. */
int ssx3_player_bolt_on_add(struct ssx3_player_bolt_on *owner,int32_t preset,
 int32_t attachment,const float matrix[16],const float zero[4],
 const struct ssx3_render_state *state,struct ssx3_game_random *random,int32_t *index)
{
 if(!owner||!owner->attached||!owner->attached->collection||!index||preset<0)return EINVAL;
 unsigned i=0;while(i<15&&owner->entries[i].slot!=-1)++i;
 if(i==15){*index=0;return 0;}
 int32_t slot;
 if(!ssx3_menu_particles_create_effect(owner->attached->collection,(unsigned)preset,
     attachment,matrix,zero,state,random,&slot))return EIO;
 owner->entries[i].slot=slot;owner->entries[i].attachment=attachment;
 owner->entries[i].preset=preset;*index=(int32_t)i;return 0;
}
