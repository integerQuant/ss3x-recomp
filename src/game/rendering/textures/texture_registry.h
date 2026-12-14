#ifndef SSX3_NATIVE_TEXTURE_REGISTRY_H
#define SSX3_NATIVE_TEXTURE_REGISTRY_H
#include <stddef.h>
#include <stdint.h>
#include "rendering/textures/texture_table.h"

/* Names and packed image spans are decoded by the owning asset collection.
 * Their storage remains live while the registry refers to the collection. */
struct ssx3_named_texture_asset {
 const char *name;
 char preload_key[5]; /* Collection entry key used by scene preload. */
 const void *packed_image;
 size_t packed_bytes;
};
struct ssx3_texture_asset_collection {
 const struct ssx3_named_texture_asset *assets;
 size_t count;
};
struct ssx3_owned_texture_collection {
 struct ssx3_texture_asset_collection collection;
 struct ssx3_named_texture_asset *owned_assets;
};
/* Zero-initialize the owner; serialized bytes remain owned and live until the
 * collection closes and all table load operations have returned. */
enum ssx3_texture_collection_status { SSX3_TEXTURE_COLLECTION_OK,
 SSX3_TEXTURE_COLLECTION_INVALID, SSX3_TEXTURE_COLLECTION_NOMEM };
enum ssx3_texture_collection_status ssx3_texture_collection_decode(struct ssx3_owned_texture_collection *,
 const void *bytes,size_t size);
void ssx3_texture_collection_close(struct ssx3_owned_texture_collection *);
struct ssx3_texture_registry_entry {
 char name[8];
 int32_t selector;
};
struct ssx3_texture_registry {
 const struct ssx3_texture_asset_collection *const *collections;
 size_t collection_count;
 struct ssx3_texture_registry_entry cache[256];
 size_t count;
};
/* Replaces the live collection list and invalidates the name cache.  Existing
 * textures are still owned by the renderer texture table. The scene owner
 * admits the full pointer array and decoded backing for its live lifetime. */
void ssx3_texture_registry_set_collections(struct ssx3_texture_registry *,
 const struct ssx3_texture_asset_collection *const *,size_t);
/* 1B2A40 restores the actual cached selector/name entries from the game
 * owner. Count and the complete native entry array are admitted once. */
int ssx3_texture_registry_restore(struct ssx3_texture_registry *,
 const struct ssx3_texture_registry_entry *,size_t);
/* False is a real admission/load failure; a successful lookup can return -1
 * when no collection contains the requested name. */
int ssx3_texture_registry_preload(struct ssx3_renderer *,struct ssx3_texture_registry *,
 const struct ssx3_texture_asset_collection *const *scene_collections,
 const size_t *scene_count,struct ssx3_texture_load_outcome *,int32_t *partial_texture);
int ssx3_texture_registry_resolve(struct ssx3_renderer *,struct ssx3_texture_registry *,
 const char *,int32_t *,struct ssx3_texture_load_outcome *);
#endif
