#include "native_scene_asset_complete.h"
#include "native_scene_asset_expand.h"
#include <string.h>

static enum ssx3_scene_completion failed_completed(struct ssx3_scene_asset_manager *manager,
 struct ssx3_scene_asset_entry *entry)
{
 /* The real operation has already closed. Keep the allocation for normal
  * 71A90 cleanup, but do not publish an unsuccessful payload as ready. */
 entry->async_active=0;entry->state=0;--manager->async_load_count;
 return SSX3_SCENE_COMPLETION_ERROR;
}
enum ssx3_scene_completion ssx3_scene_asset_complete(struct ssx3_scene_asset_manager *manager,
 unsigned group,unsigned index)
{
 if(!manager || group>=10 || index>=256)return SSX3_SCENE_COMPLETION_ERROR;
 struct ssx3_scene_asset_entry *entry=&manager->groups[group][index];
 if(!entry->async_active || entry->state!=2)return SSX3_SCENE_COMPLETION_UNCHANGED;
 if(!entry->operation)return SSX3_SCENE_COMPLETION_ERROR;
 if(!ssx3_native_async_file_is_done(entry->operation))return SSX3_SCENE_COMPLETION_PENDING;
 size_t transferred=0;struct ssx3_native_file_result result={0};
 int joined=ssx3_native_async_file_join(entry->operation,&transferred,&result);
 if(!joined)manager->last_failure=result;
 struct ssx3_native_file_result closed={0};
 int close_ok=ssx3_native_async_file_close(&entry->operation,&closed);
 if(!close_ok && joined)manager->last_failure=closed;
 if(entry->operation)return SSX3_SCENE_COMPLETION_ERROR;
 if(!joined || !close_ok || transferred!=entry->allocation_size) {
  if(joined && close_ok)manager->last_failure=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_IO,.transferred=transferred};
  return failed_completed(manager,entry);
 }
 if(!ssx3_scene_asset_expand(manager,group,index))return failed_completed(manager,entry);
 entry->async_active=0;entry->state=entry->use_marker!=0;
 uint32_t count=--manager->async_load_count;int32_t signed_count;
 memcpy(&signed_count,&count,sizeof signed_count);
 return signed_count<1?SSX3_SCENE_COMPLETION_SCHEDULE:SSX3_SCENE_COMPLETION_DONE;
}
