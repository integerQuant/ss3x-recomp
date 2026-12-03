#ifndef SSX3_NATIVE_SCENE_TEXTURE_CONSUMER_H
#define SSX3_NATIVE_SCENE_TEXTURE_CONSUMER_H
#include "native_scene_asset_owner.h"
#include "native_scene_texture_cache.h"
/* 81E10 → 721F0 → 81000: the manager's genuine use marker owns the ready
 * scene backing throughout all decoded-name and texture operations. The
 * caller performs the original later 72A30 release; this function does not
 * synthesize a game-visible retain or release. */
int ssx3_scene_ingest_texture_asset(struct ssx3_scene_asset_manager *,
 unsigned group,unsigned index,struct ssx3_renderer *,struct ssx3_scene_texture_cache *,uint8_t allow_update,
 struct ssx3_texture_load_outcome *,int32_t *partial_texture);
#endif
