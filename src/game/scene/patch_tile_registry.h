#ifndef SSX3_NATIVE_PATCH_TILE_REGISTRY_H
#define SSX3_NATIVE_PATCH_TILE_REGISTRY_H
#include <stdint.h>
struct ssx3_renderer;
struct ssx3_patch_tile_asset;
struct ssx3_patch_tile;
struct ssx3_patch_tile_slot;
/* selector is the original meaningful packed resource key, not an address.
 * Different keys stay distinct even when they select the same backing slot. */
struct ssx3_patch_tile_key {
 uint32_t selector;
 struct ssx3_patch_tile_slot *slot;
 struct ssx3_patch_tile_key *next;
};
struct ssx3_patch_tile_registry {
 struct ssx3_patch_tile_slot *slots;
 struct ssx3_patch_tile_key *keys;
 struct ssx3_renderer *renderer; /* renderer-owned registry, NULL for standalone owners */
 int source_error;
};
/* The renderer actor owns this registry. It closes only after all command-bank
 * readers have executed or been discarded and real asset owners are detached. */
int ssx3_patch_tile_registry_open(struct ssx3_patch_tile_registry *);
int ssx3_patch_tile_registry_close(struct ssx3_patch_tile_registry *);
/* Admit a logical key once, including a key whose backing is never used.
 * The resulting native object retains the source key-equality semantics. */
struct ssx3_patch_tile_key *ssx3_patch_tile_key_admit(struct ssx3_patch_tile_registry *,uint32_t selector);
/* 1C3350/1C3390 publication and their paired detach run on the actual resource
 * actor. The section actor retains each asset while installed or being read. */
/* Reports committed mutation separately from rendezvous success. */
int ssx3_patch_tile_publish_attempt(struct ssx3_patch_tile_registry *,uint32_t,struct ssx3_patch_tile_asset *,int secondary,int *committed);
int ssx3_patch_tile_publish_primary(struct ssx3_patch_tile_registry *,uint32_t selector,struct ssx3_patch_tile_asset *);
int ssx3_patch_tile_publish_secondary(struct ssx3_patch_tile_registry *,uint32_t selector,struct ssx3_patch_tile_asset *);
/* Resolve backing at actual draw admission, after source key-cache selection. */
struct ssx3_patch_tile_asset *ssx3_patch_tile_acquire_primary(const struct ssx3_patch_tile_key *);
struct ssx3_patch_tile_asset *ssx3_patch_tile_acquire_secondary(const struct ssx3_patch_tile_key *);
/* Bank-owned readers keep the actual slot stable until the serialized
 * command consumer begins or the real root is discarded. The consumer then
 * acquires its own selected-asset leases and retains live key-change behavior. */
int ssx3_patch_tile_hold_reader(const struct ssx3_patch_tile_key *,int secondary);
void ssx3_patch_tile_release_reader(const struct ssx3_patch_tile_key *,int secondary);
#endif
