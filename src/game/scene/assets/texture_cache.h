#ifndef SSX3_NATIVE_SCENE_TEXTURE_CACHE_H
#define SSX3_NATIVE_SCENE_TEXTURE_CACHE_H
#include "rendering/textures/texture_registry.h"
/* Actual 00081000 game-object cache. It is separate from the renderer copy
 * restored by 00081630, and lives with the scene asset owner. */
struct ssx3_scene_texture_cache {
 struct ssx3_texture_registry_entry entries[256];
 size_t count;
};
/* The supplied decoded collection and its backing remain live until each
 * load/update operation has finished capturing the real native data. */
int ssx3_scene_texture_cache_ingest(struct ssx3_renderer *,
 struct ssx3_scene_texture_cache *,const struct ssx3_texture_asset_collection *,uint8_t allow_update,
 struct ssx3_texture_load_outcome *,int32_t *partial_texture);
#endif
