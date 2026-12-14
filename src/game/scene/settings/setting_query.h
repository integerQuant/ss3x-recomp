#ifndef SSX3_NATIVE_SCENE_SETTING_QUERY_H
#define SSX3_NATIVE_SCENE_SETTING_QUERY_H
#include "scene/settings/setting.h"
#include "scene/settings/setting_map.h"
#include <stdint.h>
/* A load-admitted setting table owns the quadtree, values and each value's
 * native names. All map leaves must be -1 or valid value indices. */
struct ssx3_scene_setting_record {
 uint32_t kind;
 int valid; /* Set by the real setting-asset admission. */
 float transition;
 struct ssx3_scene_lighting_setting_value value;
 /* Decoded once at asset admission for the authored numeric setting kinds.
  * Kind 9's seventh component is an integer, stored separately. */
 float numeric[19];
 int32_t numeric_integer;
 int32_t sound_pair[2]; /* type0 actual authored payload +4/+8 */
};
struct ssx3_scene_setting_layer {
 /* present means the source layer exists and has entries; a NULL map is
  * its actual absent selected channel, distinct from an absent layer. */
 int present;
 const struct ssx3_scene_setting_map *map;
 const struct ssx3_scene_setting_record *values;
};
struct ssx3_scene_setting_query {
 struct ssx3_scene_lighting_setting current;
 float previous_x,previous_y;
};
void ssx3_scene_setting_query_initialize(struct ssx3_scene_setting_query *,
 const struct ssx3_scene_setting_name *default_name);
/* 170190. Scene actor supplies the currently selected real layer and default
 * value; map/data owners and result capacity are admitted before entry. */
struct ssx3_scene_lighting_setting *ssx3_scene_setting_query_update(
 struct ssx3_scene_setting_query *,const struct ssx3_scene_setting_layer *,
 const struct ssx3_scene_setting_name *default_name,float x,float y,float interpolation);
#endif
