#include "native_scene_asset_release.h"
#include "native_scene_asset_expand.h"
#include <string.h>

enum ssx3_scene_release ssx3_scene_asset_release(struct ssx3_scene_asset_manager *manager,
 unsigned group,unsigned index)
{
 if(!manager || group>=10 || index>=256)return SSX3_SCENE_RELEASE_ERROR;
 struct ssx3_scene_asset_entry *entry=&manager->groups[group][index];
 uint32_t bits=--entry->use_marker;int32_t signed_use;
 memcpy(&signed_use,&bits,sizeof signed_use);
 if(signed_use>0)return SSX3_SCENE_RELEASE_USED;
 if(entry->state==2) {
  if(!entry->operation)return SSX3_SCENE_RELEASE_ERROR;
  if(!ssx3_native_async_file_is_done(entry->operation))return SSX3_SCENE_RELEASE_PENDING;
  size_t transferred=0;struct ssx3_native_file_result result={0};
  int joined=ssx3_native_async_file_join(entry->operation,&transferred,&result);
  if(!joined)manager->last_failure=result;
  struct ssx3_native_file_result closed={0};
  int close_ok=ssx3_native_async_file_close(&entry->operation,&closed);
  if(!close_ok && joined)manager->last_failure=closed;
  if(entry->operation)return SSX3_SCENE_RELEASE_ERROR;
  if(!joined || !close_ok || transferred!=entry->allocation_size) {
   if(joined && close_ok)manager->last_failure=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_IO,.transferred=transferred};
   entry->async_active=0;entry->state=0;--manager->async_load_count;
   return SSX3_SCENE_RELEASE_ERROR;
  }
  if(!ssx3_scene_asset_expand(manager,group,index)) {
   entry->async_active=0;entry->state=0;--manager->async_load_count;
   return SSX3_SCENE_RELEASE_ERROR;
  }
  entry->async_active=0;entry->state=0;--manager->async_load_count;
 }
 if(entry->bytes) {entry->state=0;return SSX3_SCENE_RELEASED;}
 if(!ssx3_scene_asset_evict(manager,group,index))return SSX3_SCENE_RELEASE_ERROR;
 return SSX3_SCENE_RELEASED;
}
