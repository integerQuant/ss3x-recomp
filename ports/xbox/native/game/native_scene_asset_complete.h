#ifndef SSX3_NATIVE_SCENE_ASSET_COMPLETE_H
#define SSX3_NATIVE_SCENE_ASSET_COMPLETE_H
#include "native_scene_asset_owner.h"
enum ssx3_scene_completion { SSX3_SCENE_COMPLETION_ERROR=-1,
 SSX3_SCENE_COMPLETION_UNCHANGED, SSX3_SCENE_COMPLETION_PENDING,
 SSX3_SCENE_COMPLETION_DONE, SSX3_SCENE_COMPLETION_SCHEDULE };
/* One entry of 72960. SCHEDULE asks the caller to execute the real 72790
 * selection and 71EA0 load, including actual 179800 path info. */
enum ssx3_scene_completion ssx3_scene_asset_complete(struct ssx3_scene_asset_manager *,
 unsigned group,unsigned index);
#endif
