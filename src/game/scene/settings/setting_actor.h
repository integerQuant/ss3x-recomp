#ifndef SSX3_NATIVE_SCENE_SETTING_ACTOR_H
#define SSX3_NATIVE_SCENE_SETTING_ACTOR_H
#include "scene/settings/setting_channels.h"
/* 1A2570/16C600 real world layer owner; the scene actor serializes all
 * resize, resource-transfer, selection, query and destruction operations. */
struct ssx3_scene_setting_actor {
 struct ssx3_scene_setting_world *world;
 struct ssx3_scene_setting_channels *slots;
 size_t count;
};
void ssx3_scene_setting_actor_initialize(struct ssx3_scene_setting_actor *,
 struct ssx3_scene_setting_world *);
/* 16CD20 consumes the actual scene-metadata layer count and retires the old
 * array before allocating its replacement. */
int ssx3_scene_setting_actor_resize(struct ssx3_scene_setting_actor *,size_t count);
/* 1A69A0 type 15 → 16D130 → 16CE10, incoming bytes borrowed until decode
 * finishes. The real resource/file owner keeps its own backing lifetime. */
int ssx3_scene_setting_actor_transfer(struct ssx3_scene_setting_actor *,
 uint32_t resource_id,const uint8_t *bytes,size_t length);
/* 1A63D0 resets a source layer, releasing its native decoded owners. */
int ssx3_scene_setting_actor_remove(struct ssx3_scene_setting_actor *,uint32_t layer);
/* 147F90 stores the process-shared selector; real lookup admission checks
 * the then-live layer array before use. */
int ssx3_scene_setting_actor_select(struct ssx3_scene_setting_actor *,uint32_t layer);
void ssx3_scene_setting_actor_close(struct ssx3_scene_setting_actor *);
#endif
