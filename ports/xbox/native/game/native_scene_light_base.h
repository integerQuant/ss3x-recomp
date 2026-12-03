#ifndef SSX3_NATIVE_SCENE_LIGHT_BASE_H
#define SSX3_NATIVE_SCENE_LIGHT_BASE_H
#include "native_scene_light_palette.h"
/* 152480's selected native setting and process default are live actor-owned
 * values; resolving a name mutates that same name object. */
const struct ssx3_quadratic_lighting *ssx3_scene_light_base_select(
 const struct ssx3_scene_light_palette *,struct ssx3_scene_lighting_setting *,
 int32_t default_index);
/* 148C00's separate process configuration branch. */
const struct ssx3_quadratic_lighting *ssx3_scene_light_base_configured(
 const struct ssx3_scene_light_palette *,struct ssx3_scene_setting_name *,
 int32_t default_index);
#endif
