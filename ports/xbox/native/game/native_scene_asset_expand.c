#include "native_scene_asset_expand.h"
#include "native_scene_refpack.h"
#include <errno.h>
#include <stdlib.h>

int ssx3_scene_asset_expand(struct ssx3_scene_asset_manager *manager,unsigned group,unsigned index)
{
 if(!manager || group>=10 || index>=256)return 0;
 struct ssx3_scene_asset_entry *entry=&manager->groups[group][index];
 /* Both authenticated 726A0 callers enter with state 2, keeping this
  * backing ineligible for the eviction pass during decompression. */
 if(entry->state!=2)return 0;
 if(!entry->bytes)return 1;
 size_t size=0;
 enum ssx3_scene_expand_status status=ssx3_scene_refpack_allocation(entry->bytes,entry->allocation_size,&size);
 if(status==SSX3_SCENE_EXPAND_RAW)return 1;
 if(status!=SSX3_SCENE_EXPAND_OK || !size || size>UINT32_MAX) {
  manager->last_failure=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_INVALID};return 0;
 }
 if(!ssx3_scene_asset_evict_for_allocation(manager,group,(uint32_t)size))return 0;
 struct ssx3_scene_backing *backing=ssx3_scene_backing_create(size);
 while(!backing) {
  uint32_t before=manager->allocation_bytes;
  if(!ssx3_scene_asset_force_evict(manager,group,(uint32_t)size))return 0;
  if(before==manager->allocation_bytes) {
   manager->last_failure=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=ENOMEM};return 0;
  }
  backing=ssx3_scene_backing_create(size);
 }
 unsigned char *decoded=ssx3_scene_backing_data(backing);
 size_t written=0;
 status=ssx3_scene_refpack_decode(entry->bytes,entry->allocation_size,decoded,size,&written);
 /* Publishing bytes that the source decompressor did not write would invent
  * a payload. Keep the original backing on malformed/short data. */
 if(status!=SSX3_SCENE_EXPAND_OK || written!=size) {
  ssx3_scene_backing_release(&backing);manager->last_failure=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_INVALID};return 0;
 }
 uint32_t old_size=entry->allocation_size;
 ssx3_scene_backing_release(&entry->backing);entry->backing=backing;entry->bytes=decoded;entry->allocation_size=(uint32_t)size;
 manager->allocation_bytes+=(uint32_t)size-old_size;
 return 1;
}
