#ifndef SSX3_NATIVE_SCENE_ASSET_QUEUE_H
#define SSX3_NATIVE_SCENE_ASSET_QUEUE_H
#include <stdint.h>
struct ssx3_scene_asset_manager;
struct ssx3_native_file_channel;
struct ssx3_native_file_worker;
/* 72C80/72D40: kind 8 (model) or 11 (texture). A failure retains
 * stamps and loads already committed; manager->last_failure holds file detail. */
int ssx3_scene_asset_queue_start(struct ssx3_scene_asset_manager *,unsigned group,
 int32_t related_kind,struct ssx3_native_file_channel *,struct ssx3_native_file_worker *,
 const int32_t *live_priority,int *native_error);
#endif
