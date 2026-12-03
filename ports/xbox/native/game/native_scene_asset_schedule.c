#include "native_scene_asset_schedule.h"

static int select_group(const struct ssx3_scene_asset_manager *manager,unsigned group,
 struct ssx3_scene_asset_selection *selection)
{
 unsigned found=256;uint32_t stamp=0;
 for(unsigned i=0;i<256;++i) {
  const struct ssx3_scene_asset_entry *entry=&manager->groups[group][i];
  /* The source uses zero as the running sentinel, including after a real
   * zero-stamp candidate, so a later candidate can replace that candidate. */
  if(entry->state==3 && (!stamp || entry->last_use<stamp)) {
   stamp=entry->last_use;found=i;
  }
 }
 if(found==256)return 0;
 selection->group=group;selection->index=found;return 1;
}
int ssx3_scene_asset_select_queued(const struct ssx3_scene_asset_manager *manager,
 unsigned preferred_group,struct ssx3_scene_asset_selection *selection)
{
 if(!manager || !selection || preferred_group>=10)return 0;
 if(select_group(manager,preferred_group,selection))return 1;
 for(unsigned group=0;group<10;++group)
  if(group!=preferred_group && select_group(manager,group,selection))return 1;
 return 0;
}
