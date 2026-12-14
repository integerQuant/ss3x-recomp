#ifndef SSX3_NATIVE_SCENE_SETTING_MAP_DECODE_H
#define SSX3_NATIVE_SCENE_SETTING_MAP_DECODE_H
#include "scene/settings/setting_map.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_scene_setting_map_owner {
 struct ssx3_scene_setting_map map;
 struct ssx3_scene_setting_map_node *nodes;
 size_t count;
};
/* Decode eight-byte nodes after the containing asset reader has applied the
 * original child-word conversion and established the node-array boundary. Malformed or cyclic native backing and allocation failures remain
 * actual errors; no serialized indices are used by the runtime traversal. */
int ssx3_scene_setting_map_decode(struct ssx3_scene_setting_map_owner *,
 const uint8_t *packed,size_t bytes,uint16_t root,float scale,
 float origin_x,float origin_y,int32_t outside_index);
void ssx3_scene_setting_map_close(struct ssx3_scene_setting_map_owner *);
#endif
