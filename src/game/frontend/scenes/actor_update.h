#ifndef SSX3_NATIVE_MENU_ACTOR_UPDATE_H
#define SSX3_NATIVE_MENU_ACTOR_UPDATE_H
#include "frontend/scenes/actor.h"
#include "frontend/equipment/bolt_equipment.h"
#include "scene/assets/texture_consumer.h"
#include "frontend/riders/character_process.h"

enum ssx3_menu_texture_admission_result {
 SSX3_MENU_TEXTURE_ADMITTED, SSX3_MENU_TEXTURE_WAIT,
 SSX3_MENU_TEXTURE_INVALID, SSX3_MENU_TEXTURE_FAILED
};
struct ssx3_menu_actor_update_inputs {
 struct ssx3_character_process *characters;
 struct ssx3_native_scene_lookup **lookup_owner;
 struct ssx3_scene_asset_manager *assets;
 struct ssx3_native_file_channel *files;
 struct ssx3_native_file_worker *file_worker;
 const int32_t *file_priority;
 struct ssx3_renderer *renderer;
 struct ssx3_texture_registry *textures;
 const int32_t *environment;
 const float *zero_vector;
 const struct ssx3_menu_animation_catalog *animation_catalog;
 struct ssx3_animation_process *animation_process;
 struct ssx3_game_random *random;
 const struct ssx3_particle_action_game_data *particles;
 int32_t frame_number;
};
/* 81CB0: refresh same-actor equipment textures through real lookup/file owners. */
int ssx3_menu_actor_refresh_equipment(struct ssx3_menu_actor *,const struct ssx3_bolt_equipment *,const struct ssx3_menu_actor_update_inputs *,int *native_error);
/* Direct826B0 after completed82390, preserving actual load admission. */
int ssx3_menu_actor_begin_after_stop(struct ssx3_menu_actor *,int32_t category,int32_t group,uint8_t mode,
 const struct ssx3_menu_actor_update_inputs *,int *native_error);
/* 82B10/82910: both actor calls in source order. A native failure may follow
 * effects and is terminal for the current admitted update. Stop owns cleanup. */
int ssx3_menu_actor_pair_update(struct ssx3_menu_actor actors[2],
 const struct ssx3_menu_actor_update_inputs *,int *native_error);
#endif
