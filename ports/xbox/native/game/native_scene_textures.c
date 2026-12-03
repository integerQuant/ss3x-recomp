#include "native_scene_textures.h"
#include "native_renderer_owner.h"
int ssx3_scene_restore_texture_cache(struct ssx3_renderer *r,
 const struct ssx3_texture_registry_entry *entries,size_t count)
{
 struct ssx3_texture_registry *registry=&r->owner->texture_registry;
 ssx3_texture_registry_set_collections(registry,NULL,0);
 if(!ssx3_texture_registry_restore(registry,entries,count)) {
  ssx3_renderer_native_fail(r);return 0;
 }
 return 1;
}
int ssx3_scene_install_texture_collections(struct ssx3_renderer *r,
 const struct ssx3_scene_texture_collections *scene,int preload,
 struct ssx3_texture_load_outcome *outcome,int32_t *partial_texture)
{
 if(partial_texture)*partial_texture=-1;
 if(!scene->count)return 1;
 struct ssx3_texture_registry *registry=&r->owner->texture_registry;
 ssx3_texture_registry_set_collections(registry,scene->items,scene->count);
 if(!preload)return 1;
 return ssx3_texture_registry_preload(r,registry,scene->items,&scene->count,
                                      outcome,partial_texture);
}
