#ifndef SSX3_NATIVE_PLAYER_EFFECT_SETTING_H
#define SSX3_NATIVE_PLAYER_EFFECT_SETTING_H
#include "scene/settings/setting_world.h"
#include <stdint.h>
/* One 170370 setting query, bound to the live scene world for its lifetime. */
struct ssx3_player_effect_setting {
 struct ssx3_scene_setting_world *world;
 unsigned kind;
 float elapsed, previous_x, previous_y;
 float current[19], target[19];
 int32_t integer, target_integer;
 struct ssx3_scene_setting_query lighting;
 struct ssx3_scene_setting_link binding;
};
/* Fresh native backing is owned by the caller until close, including a
 * constructor failure. Returns native errno, or zero. */
int ssx3_player_effect_setting_construct(struct ssx3_player_effect_setting *,
 struct ssx3_scene_setting_world *,unsigned kind);
void ssx3_player_effect_setting_close(struct ssx3_player_effect_setting *);
/* Returns a native error when authored payload admission or channel ownership
 * is unavailable. The result remains the actual state held in the query. */
int ssx3_player_effect_setting_update(struct ssx3_player_effect_setting *,float x,float y,float interpolation);
#endif
