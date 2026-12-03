#ifndef SSX3_NATIVE_SCENE_ASSET_SCHEDULE_H
#define SSX3_NATIVE_SCENE_ASSET_SCHEDULE_H
#include "native_scene_asset_owner.h"
struct ssx3_scene_asset_selection {unsigned group,index;};
/* 72790: select the real queued entry; caller obtains actual path info and
 * invokes 71EA0. A false return means that no entry has state 3. */
int ssx3_scene_asset_select_queued(const struct ssx3_scene_asset_manager *,
 unsigned preferred_group,struct ssx3_scene_asset_selection *);
#endif
