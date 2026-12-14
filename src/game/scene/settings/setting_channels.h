#ifndef SSX3_NATIVE_SCENE_SETTING_CHANNELS_H
#define SSX3_NATIVE_SCENE_SETTING_CHANNELS_H
#include "scene/settings/setting_world.h"
/* Owns the real layer's decoded channel assets, not the backing source bytes. */
struct ssx3_scene_setting_channels {
 int opened;
 struct ssx3_scene_setting_world_layer layer;
 struct ssx3_scene_setting_asset *assets;
 struct ssx3_scene_setting_asset **channels;
 size_t count;
};
/* 16C7C0's 0x10 chunk; offsets are relative to the original chunk base. */
int ssx3_scene_setting_channels_open(struct ssx3_scene_setting_channels *,
 const uint8_t *chunk,size_t length);
void ssx3_scene_setting_channels_close(struct ssx3_scene_setting_channels *);
#endif
