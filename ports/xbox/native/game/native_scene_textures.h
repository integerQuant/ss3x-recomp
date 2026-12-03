#ifndef SSX3_NATIVE_SCENE_TEXTURES_H
#define SSX3_NATIVE_SCENE_TEXTURES_H
#include "native_texture_registry.h"
/* The scene retains this pointer array, each collection, and its file backing
 * until the renderer stops using the installed list. */
struct ssx3_scene_texture_collections {
 const struct ssx3_texture_asset_collection *const *items;
 size_t count;
};
/* 00081630 clears the current collection list then restores its game-owned
 * cache snapshot before the scene installs its own collection list. */
int ssx3_scene_restore_texture_cache(struct ssx3_renderer *,
 const struct ssx3_texture_registry_entry *,size_t);
/* 20A200 installs only a nonempty collection list.  preload is the actual
 * caller-supplied branch; missing names remain cached -1. */
int ssx3_scene_install_texture_collections(struct ssx3_renderer *,
 const struct ssx3_scene_texture_collections *,int preload,
 struct ssx3_texture_load_outcome *,int32_t *partial_texture);
#endif
