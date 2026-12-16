#include "scene/assets/start.h"
#include <string.h>
#include <stdio.h>
int ssx3_scene_asset_start(struct ssx3_scene_asset_manager *manager,
 struct ssx3_native_file_channel *channel,struct ssx3_native_file_worker *worker,
 unsigned group,unsigned index,const int32_t *live_process_priority)
{
 if(!manager || !channel || group>=10 || index>=256)return 0;
 struct ssx3_scene_asset_entry *entry=&manager->groups[group][index];
 if(!entry->path[0] || !memchr(entry->path,0,sizeof entry->path))return 0;
 uint32_t size=0;struct ssx3_native_file_result result={0};
 if(!ssx3_native_file_path_info(channel,worker,entry->path,&size,&result)) {
  fprintf(stderr,"scene asset lookup failed: group=%u index=%u path=%s status=%d native=%d\n",group,index,entry->path,result.status,result.native_error);
  manager->last_failure=result;return 0;
 }
 return ssx3_scene_asset_start_admitted(manager,channel,group,index,size,live_process_priority);
}
