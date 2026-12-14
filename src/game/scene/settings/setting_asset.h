#ifndef SSX3_NATIVE_SCENE_SETTING_ASSET_H
#define SSX3_NATIVE_SCENE_SETTING_ASSET_H
#include "scene/settings/setting_layer.h"
/* Owned decoded form of 16C480's relative-reference setting collection. */
struct ssx3_scene_setting_asset {
 int opened;
 struct ssx3_scene_setting_map_owner tree;
 struct ssx3_scene_setting_record *records;
 size_t record_count;
 struct ssx3_scene_setting_layer layer;
};
int ssx3_scene_setting_asset_open(struct ssx3_scene_setting_asset *,const uint8_t *,size_t);
void ssx3_scene_setting_asset_close(struct ssx3_scene_setting_asset *);
#endif
