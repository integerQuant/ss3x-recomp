#include "native_scene_asset_poll.h"
#include "native_scene_asset_complete.h"
#include "native_scene_asset_schedule.h"
#include "native_scene_asset_start.h"
#include <string.h>

static int no_active_loads(uint32_t count)
{int32_t value;memcpy(&value,&count,sizeof value);return value<1;}
int ssx3_scene_asset_poll(struct ssx3_scene_asset_manager *manager,
 struct ssx3_native_file_channel *channel,struct ssx3_native_file_worker *worker,
 const int32_t *live_process_priority)
{
 if(!manager || !channel || !live_process_priority)return 0;
 for(unsigned group=0;group<10;++group)for(unsigned index=0;index<256;++index) {
  struct ssx3_scene_asset_entry *entry=&manager->groups[group][index];
  if(entry->async_active && entry->state==2) {
   enum ssx3_scene_completion completion=ssx3_scene_asset_complete(manager,group,index);
   if(completion==SSX3_SCENE_COMPLETION_ERROR)return 0;
   if(completion==SSX3_SCENE_COMPLETION_SCHEDULE) {
    struct ssx3_scene_asset_selection selected;
    if(ssx3_scene_asset_select_queued(manager,group,&selected) &&
       !ssx3_scene_asset_start(manager,channel,worker,selected.group,selected.index,live_process_priority))return 0;
   }
  } else if(no_active_loads(manager->async_load_count) && entry->state==3) {
   if(!ssx3_scene_asset_start(manager,channel,worker,group,index,live_process_priority))return 0;
  }
 }
 return 1;
}
