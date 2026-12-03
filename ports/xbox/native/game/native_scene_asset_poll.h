#ifndef SSX3_NATIVE_SCENE_ASSET_POLL_H
#define SSX3_NATIVE_SCENE_ASSET_POLL_H
#include "native_scene_asset_owner.h"
/* 72960's actual manager pass. The channel/worker/process priority and scene
 * entry owners must remain live through callbacks and synchronous loads. */
int ssx3_scene_asset_poll(struct ssx3_scene_asset_manager *,struct ssx3_native_file_channel *,
 struct ssx3_native_file_worker *,const int32_t *live_process_priority);
#endif
