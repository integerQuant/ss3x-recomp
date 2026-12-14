#ifndef SSX3_NATIVE_SCENE_SETTING_H
#define SSX3_NATIVE_SCENE_SETTING_H
#include <stdint.h>
/* Source setting names are eight-byte values until resolved into palette
 * indices. Loading decodes the tagged representation into these native types. */
struct ssx3_scene_setting_name {
 unsigned char bytes[8];
 int32_t palette_index;
 int resolved;
};
struct ssx3_scene_lighting_setting {
 float elapsed_distance;
 struct ssx3_scene_setting_name current[4],target[4];
 float weight[2],target_weight[2];
};
struct ssx3_scene_lighting_setting_value {
 struct ssx3_scene_setting_name names[4];
 float weight[2];
};
/* Defaults are real process-owned decoded setting names. */
void ssx3_scene_lighting_setting_initialize(struct ssx3_scene_lighting_setting *,
 const struct ssx3_scene_setting_name *default_name);
void ssx3_scene_lighting_setting_reset(struct ssx3_scene_lighting_setting *,
 const struct ssx3_scene_setting_name *default_name);
int ssx3_scene_lighting_setting_matches(const struct ssx3_scene_lighting_setting *,
 const struct ssx3_scene_lighting_setting_value *);
#endif
