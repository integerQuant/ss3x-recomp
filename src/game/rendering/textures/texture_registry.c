#include "rendering/textures/texture_registry.h"
#include <string.h>

void ssx3_texture_registry_set_collections(struct ssx3_texture_registry *registry,
 const struct ssx3_texture_asset_collection *const *collections,size_t count)
{
 registry->collections=collections;
 registry->collection_count=count;
 registry->count=0;
}

int ssx3_texture_registry_restore(struct ssx3_texture_registry *registry,
 const struct ssx3_texture_registry_entry *entries,size_t count)
{
 if(count>256 || (count && !entries))return 0;
 if(count)memmove(registry->cache,entries,count*sizeof *entries);
 registry->count=count;
 return 1;
}

int ssx3_texture_registry_resolve(struct ssx3_renderer *renderer,
 struct ssx3_texture_registry *registry,const char *name,int32_t *selector,
 struct ssx3_texture_load_outcome *outcome)
{
 char prefix[5];
 size_t n=0;
 while(n<4 && name[n]) { prefix[n]=name[n]; ++n; }
 prefix[n]='\0';
 for(size_t i=0;i<registry->count;++i) {
  if(memcmp(registry->cache[i].name,prefix,n)==0 &&
     registry->cache[i].name[n]==0) {
   *selector=registry->cache[i].selector;
   return 1;
  }
 }
 /* The source has 256 physical cache entries.  Admission establishes that
  * a new name fits; it must not overwrite the following renderer state. */
 if(registry->count>=256) { ssx3_renderer_native_fail(renderer); return 0; }
 struct ssx3_texture_registry_entry *entry=&registry->cache[registry->count];
 memcpy(entry->name,prefix,n+1);
 for(size_t i=0;i<registry->collection_count;++i) {
  const struct ssx3_texture_asset_collection *collection=registry->collections[i];
  for(size_t j=0;j<collection->count;++j) {
   const struct ssx3_named_texture_asset *asset=&collection->assets[j];
   if(strcmp(asset->name,prefix)!=0) continue;
   int32_t loaded=-1;
   if(!ssx3_renderer_texture_load_packed(renderer,-1,SSX3_TEXTURE_SOURCE_OWNED,asset->packed_image,
      asset->packed_bytes,&loaded,outcome)) {
    *selector=loaded; /* Partial table ownership remains available for cleanup. */
    return 0;
   }
   /* Original reloads the cache count after loading; loading is admitted under
    * the renderer actor so the entry cannot be concurrently replaced. */
   if(registry->count>=256) {
    *selector=loaded; /* The created texture remains owned by its table. */
    ssx3_renderer_native_fail(renderer);return 0;
   }
   entry=&registry->cache[registry->count];
   entry->selector=loaded;
   *selector=loaded;
   ++registry->count;
   return 1;
  }
 }
 entry->selector=-1;
 *selector=-1;
 ++registry->count;
 return 1;
}

/* 20A200 visits the collection's stored four-byte keys in collection order;
 * lookup still searches all installed collections, including earlier ones. */
int ssx3_texture_registry_preload(struct ssx3_renderer *renderer,
 struct ssx3_texture_registry *registry,
 const struct ssx3_texture_asset_collection *const *scene_collections,
 const size_t *scene_count,struct ssx3_texture_load_outcome *outcome,
 int32_t *partial_texture)
{
 if(partial_texture)*partial_texture=-1;
 for(size_t i=0;i<*scene_count;++i) {
  size_t count=scene_collections[i]->count;
  for(size_t j=0;j<count;++j) {
   const struct ssx3_texture_asset_collection *collection=scene_collections[i];
   int32_t selector=-1;
   const char *key=j<collection->count?collection->assets[j].preload_key:"";
   if(!ssx3_texture_registry_resolve(renderer,registry,key,&selector,outcome)) {
    if(partial_texture)*partial_texture=selector;
    return 0;
   }
  }
 }
 return 1;
}
