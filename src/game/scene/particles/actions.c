#include "scene/particles/actions.h"
#include "frontend/scenes/particles.h"
#include <stdlib.h>
/* 13F6B0 deletes each still-live collection effect before destroying this
 * owner; partial real cleanup retains the exact current slot for retry. */
static int close_actions(struct ssx3_menu_auxiliary **base)
{
 if(!base||!*base)return 1;
 struct ssx3_menu_particle_actions *owner=(void *)*base;
 if(!owner->collection)return 0;
 while(owner->closing_index<15) {
  struct ssx3_menu_particle_action *action=&owner->slot[owner->closing_index];
  if(action->effect_index!=-1) {
   if((unsigned)action->effect_index>=10)return 0;
   struct ssx3_menu_particle_effect **effect=&owner->collection->effect[action->effect_index];
   if(*effect) {
    if(!(*effect)->ops||!(*effect)->ops->destroy||!(*effect)->ops->destroy(effect)||*effect)return 0;
   }
   action->effect_index=-1;
  }
  ++owner->closing_index;
 }
 free(owner);*base=NULL;return 1;
}
static const struct ssx3_menu_auxiliary_ops actions_ops={close_actions};
int ssx3_menu_particle_actions_create(struct ssx3_menu_particle_actions **out,
 struct ssx3_menu_actor *actor,struct ssx3_menu_particle_collection *collection)
{
 if(!out||*out||!actor||!collection)return 0;
 struct ssx3_menu_particle_actions *owner=malloc(sizeof *owner);
 if(!owner)return 0;
 owner->base.ops=&actions_ops;owner->actor=actor;owner->collection=collection;
 owner->enabled=1;owner->state=0;owner->closing_index=0;
 for(unsigned i=0;i<15;i++)owner->slot[i].effect_index=-1;
 *out=owner;return 1;
}
