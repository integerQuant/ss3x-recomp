#ifndef SSX3_NATIVE_SCENE_ASSET_START_H
#define SSX3_NATIVE_SCENE_ASSET_START_H
#include "native_scene_asset_owner.h"
/* 71EA0 obtains its allocation size from the actual 179800 provider-entry
 * query, then follows this entry's live synchronous/asynchronous choice. */
int ssx3_scene_asset_start(struct ssx3_scene_asset_manager *,
 struct ssx3_native_file_channel *,struct ssx3_native_file_worker *,
 unsigned group,unsigned index,const int32_t *live_process_priority);
#endif
