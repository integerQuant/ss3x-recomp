#include "frontend/scenes/particles.h"
#include "frontend/scenes/scene_lifetime.h"
#include <stdlib.h>
#include <errno.h>
/* 134AF0 -> 1346B0. The shared game instance count changes before any
 * effect destruction. Native failure retains the current partial owner. */
static int destroy_collection(struct ssx3_menu_auxiliary **base)
{
 if(!base||!*base)return 1;
 struct ssx3_menu_particle_collection *collection=(void *)*base;
 struct ssx3_menu_particle_shared *shared=collection->shared;
 if(!shared||collection->close_busy)return 0;
 collection->close_busy=1;
 if(collection->close_phase==0) {
  --shared->collection_count;
  collection->close_phase=shared->collection_count==0?1:2;
  if(collection->close_phase==1)shared->manager_closing=1;
 }
 if(collection->close_phase==1) {
  if(!ssx3_menu_particle_manager_close(shared)||shared->manager)goto failed;
  shared->manager_closing=0;
  collection->close_phase=2;
 }
 while(collection->close_index<10) {
  struct ssx3_menu_particle_effect **slot=&collection->effect[collection->close_index];
  if(*slot) {
   if(!(*slot)->ops||!(*slot)->ops->destroy)goto failed;
   if(!(*slot)->ops->destroy(slot))goto failed;
   if(*slot)goto failed;
  }
  ++collection->close_index;
 }
 ssx3_menu_scene_lifetime_release(&collection->mesh_owner);
 free(collection);*base=NULL;return 1;
failed:
 collection->close_busy=0;return 0;
}
static const struct ssx3_menu_auxiliary_ops collection_ops={destroy_collection};
int ssx3_menu_particle_collection_create(struct ssx3_menu_particle_collection **out,
 struct ssx3_menu_particle_shared *shared,struct ssx3_menu_actor *actor)
{
 if(!out||*out||!shared||shared->manager_closing||
    (shared->collection_count ? !shared->manager : shared->manager != NULL))return 0;
 struct ssx3_menu_particle_collection *made=calloc(1,sizeof *made);
 if(!made)return 0;
 if(!shared->collection_count &&
    (!ssx3_menu_particle_manager_open(shared)||!shared->manager)) {
  free(made);return 0;
 }
 ++shared->collection_count;
 made->base.ops=&collection_ops;made->shared=shared;made->actor=actor;
 *out=made;return 1;
}

/* Player 134AC0 uses the same process and ten effect slots as 134B10,
 * but keeps its own actual Player rather than a frontend actor. */
int ssx3_player_particle_collection_create(struct ssx3_menu_particle_collection **out,
 struct ssx3_menu_particle_shared *shared,struct ssx3_player *player)
{
 if(!out||*out||!shared||!player||shared->manager_closing||
    (shared->collection_count ? !shared->manager : shared->manager != NULL))return EINVAL;
 struct ssx3_menu_particle_collection *made=calloc(1,sizeof *made);
 if(!made)return ENOMEM;
 if(!shared->collection_count&&!ssx3_menu_particle_manager_open(shared)) {
  free(made);return ENOMEM;
 }
 ++shared->collection_count;
 made->base.ops=&collection_ops;made->shared=shared;made->player=player;
 *out=made;return 0;
}
int ssx3_particle_collection_close(struct ssx3_menu_particle_collection **slot)
{
 if(!slot)return 0;
 if(!*slot)return 1;
 struct ssx3_menu_auxiliary *base=&(*slot)->base;
 int ok=destroy_collection(&base);
 if(ok)*slot=NULL;
 return ok;
}
/* 134720 only consumes the requested effect after its real destruction. */
int ssx3_particle_collection_remove(struct ssx3_menu_particle_collection *list,unsigned index)
{
 if(!list||index>=10)return 0;
 struct ssx3_menu_particle_effect **slot=&list->effect[index];
 if(!*slot)return 1;
 return (*slot)->ops&&(*slot)->ops->destroy&&(*slot)->ops->destroy(slot)&&!*slot;
}
