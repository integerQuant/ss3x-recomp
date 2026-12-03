#include "native_scene_texture_consumer.h"
#include <errno.h>
int ssx3_scene_ingest_texture_asset(struct ssx3_scene_asset_manager *manager,
 unsigned group,unsigned index,struct ssx3_renderer *renderer,struct ssx3_scene_texture_cache *cache,uint8_t allow_update,
 struct ssx3_texture_load_outcome *outcome,int32_t *partial_texture)
{
 if(!manager || !renderer || !cache || group>=10 || index>=256)return 0;
 struct ssx3_scene_asset_entry *entry=&manager->groups[group][index];
 /* 721F0 exposes data only for state 1. The existing real use marker keeps
  * this allocation ineligible for source eviction during this operation. */
 if(entry->state!=1 || !entry->bytes || !entry->use_marker)return 0;
 struct ssx3_owned_texture_collection collection={0};
 enum ssx3_texture_collection_status status=ssx3_texture_collection_decode(&collection,entry->bytes,entry->allocation_size);
 if(status!=SSX3_TEXTURE_COLLECTION_OK) {
  manager->last_failure=(struct ssx3_native_file_result){
   .status=status==SSX3_TEXTURE_COLLECTION_NOMEM?SSX3_NATIVE_FILE_RESOURCE:SSX3_NATIVE_FILE_INVALID,
   .native_error=status==SSX3_TEXTURE_COLLECTION_NOMEM?ENOMEM:0};
  return 0;
 }
 int ok=ssx3_scene_texture_cache_ingest(renderer,cache,&collection.collection,allow_update,outcome,partial_texture);
 ssx3_texture_collection_close(&collection);
 return ok;
}
