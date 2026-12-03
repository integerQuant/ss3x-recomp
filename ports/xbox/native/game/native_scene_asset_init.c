#include "native_scene_asset_owner.h"
#include <string.h>
void ssx3_scene_asset_manager_initialize(struct ssx3_scene_asset_manager *manager)
{
 /* Zeroing native storage also initializes fields whose original values are
  * not semantically used until their entry producer writes them. */
 memset(manager,0,sizeof *manager);
 for(unsigned group=0;group<10;++group) {
  manager->group_sequence[group]=1;
  for(unsigned index=0;index<256;++index)
   manager->groups[group][index].related_index=-1;
 }
}
