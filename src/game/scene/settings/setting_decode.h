#ifndef SSX3_NATIVE_SCENE_SETTING_DECODE_H
#define SSX3_NATIVE_SCENE_SETTING_DECODE_H
#include "scene/settings/setting.h"
#include <stdint.h>
/* Decode the actual two-word game name/lookup-index representation at the
 * asset boundary, where 00123400 denotes the already-resolved form. */
void ssx3_scene_setting_name_decode(struct ssx3_scene_setting_name *,const uint8_t packed[8]);
#endif
