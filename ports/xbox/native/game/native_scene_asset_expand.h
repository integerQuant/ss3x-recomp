#ifndef SSX3_NATIVE_SCENE_ASSET_EXPAND_H
#define SSX3_NATIVE_SCENE_ASSET_EXPAND_H
#include "native_scene_asset_owner.h"
/* 726A0's actual post-read decompression and ownership transfer. The caller
 * keeps the loading entry non-evictable until this returns. */
int ssx3_scene_asset_expand(struct ssx3_scene_asset_manager *,unsigned group,unsigned index);
#endif
