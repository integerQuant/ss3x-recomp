#ifndef SSX3_NATIVE_SCENE_LIGHT_PALETTE_H
#define SSX3_NATIVE_SCENE_LIGHT_PALETTE_H
#include "scene/mesh/owner.h"
#include "scene/settings/setting.h"
#include <stdint.h>
/* Native load boundary owns the names and 40-float lighting entries together. */
struct ssx3_scene_light_palette {
 int32_t count;
 const char *const *names;
 const struct ssx3_quadratic_lighting *entries;
};
/* 1B4FF0 / 1B4FD0. Source resolution mutates the actual live name object
 * once; a missing name chooses index zero. On invalid admitted palette/index,
 * return NULL rather than read outside the real native owner. Unresolved
 * names require an admitted terminator within their eight-byte value. */
const struct ssx3_quadratic_lighting *ssx3_scene_light_palette_resolve(
 const struct ssx3_scene_light_palette *,struct ssx3_scene_setting_name *);
const struct ssx3_quadratic_lighting *ssx3_scene_light_palette_default(
 const struct ssx3_scene_light_palette *,struct ssx3_scene_setting_name *,int32_t default_index);
const struct ssx3_quadratic_lighting *ssx3_scene_light_palette_index(
 const struct ssx3_scene_light_palette *,int32_t index);
#endif
