#ifndef SSX3_NATIVE_SCENE_SETTING_MAP_H
#define SSX3_NATIVE_SCENE_SETTING_MAP_H
#include <stdint.h>
/* Serialized quadtree is decoded and its lifetime/acyclic children admitted
 * once by the actual scene loader. A leaf carries the real setting index. */
struct ssx3_scene_setting_map_node {
 int branch;
 union {struct ssx3_scene_setting_map_node *child[4];int32_t index;} value;
};
struct ssx3_scene_setting_map {
 float scale,origin[2];
 struct ssx3_scene_setting_map_node *root;
 int32_t outside_index;
};
int32_t ssx3_scene_setting_map_lookup(const struct ssx3_scene_setting_map *,float x,float y);
#endif
