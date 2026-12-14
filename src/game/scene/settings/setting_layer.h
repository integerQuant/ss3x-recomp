#ifndef SSX3_NATIVE_SCENE_SETTING_LAYER_H
#define SSX3_NATIVE_SCENE_SETTING_LAYER_H
#include "scene/settings/setting_map_decode.h"
#include "scene/settings/setting_query.h"
#include <stddef.h>
/* Validate the real scene-loader ownership transfer once. The layer borrows
 * the decoded map and value owners, which remain live for every actor query. */
int ssx3_scene_setting_layer_admit(struct ssx3_scene_setting_layer *,
 const struct ssx3_scene_setting_map_owner *,const struct ssx3_scene_setting_record *,size_t count);
#endif
