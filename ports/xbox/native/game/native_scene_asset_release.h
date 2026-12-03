#ifndef SSX3_NATIVE_SCENE_ASSET_RELEASE_H
#define SSX3_NATIVE_SCENE_ASSET_RELEASE_H
#include "native_scene_asset_owner.h"
enum ssx3_scene_release { SSX3_SCENE_RELEASE_ERROR=-1,SSX3_SCENE_RELEASE_USED,
 SSX3_SCENE_RELEASE_PENDING,SSX3_SCENE_RELEASED };
/* 72A30 decrements the actual game use marker; a pending async operation
 * remains owned and is not presented as completed. */
enum ssx3_scene_release ssx3_scene_asset_release(struct ssx3_scene_asset_manager *,unsigned group,unsigned index);
#endif
