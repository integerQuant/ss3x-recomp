#include "native_scene_texture_cache.h"
#include <string.h>

int ssx3_scene_texture_cache_ingest(struct ssx3_renderer *renderer,
 struct ssx3_scene_texture_cache *cache,const struct ssx3_texture_asset_collection *collection,uint8_t allow_update,
 struct ssx3_texture_load_outcome *outcome,int32_t *partial_texture)
{
 if(partial_texture)*partial_texture=-1;
 /* 00081000 snapshots the collection's count before its loop. */
 size_t count=collection->count;
 for(size_t i=0;i<count;++i) {
  const struct ssx3_named_texture_asset *asset=&collection->assets[i];
  const char *key=asset->preload_key;
  size_t n=0;
  while(n<4 && key[n])++n;
  size_t found=0;
  /* 00080F80 snapshots the cache count on each lookup. */
  size_t cached=cache->count;
  if(cached>256) {ssx3_renderer_native_fail(renderer);return 0;}
  for(;found<cached;++found) {
   const struct ssx3_texture_registry_entry *entry=&cache->entries[found];
   if(!memcmp(entry->name,key,n) && !entry->name[n])break;
  }
  if(found<cached) {
   int32_t selector=cache->entries[found].selector;
   if(selector>=0) {
    if(allow_update && !ssx3_renderer_texture_update_packed(renderer,(unsigned)selector,
         asset->packed_image,asset->packed_bytes,outcome)) {
     if(partial_texture)*partial_texture=selector;
     return 0;
    }
    continue;
   }
  }
  if(cache->count>=256) {ssx3_renderer_native_fail(renderer);return 0;}
  struct ssx3_texture_registry_entry *entry=&cache->entries[cache->count];
  memcpy(entry->name,key,n);entry->name[n]=0;
  int32_t selector=-1;
  if(!ssx3_renderer_texture_load_packed(renderer,-1,SSX3_TEXTURE_SOURCE_OWNED,asset->packed_image,
      asset->packed_bytes,&selector,outcome)) {
   if(partial_texture)*partial_texture=selector;
   return 0;
  }
  /* The source reloads the game cache count after the actual load. */
  if(cache->count>=256) {
   if(partial_texture)*partial_texture=selector;
   ssx3_renderer_native_fail(renderer);return 0;
  }
  cache->entries[cache->count].selector=selector;
  ++cache->count;
 }
 return 1;
}
