#ifndef SSX3_NATIVE_PLAYER_SCENE_LOAD_H
#define SSX3_NATIVE_PLAYER_SCENE_LOAD_H
#include "player/loading/asset_paths.h"
#include "player/presentation/shadow.h"
#include "rendering/textures/texture_table.h"
struct ssx3_character_process;struct ssx3_native_file_channel;struct ssx3_menu_mesh_scene;struct ssx3_menu_scene_lifetime;
/* The real Player owns this operation, its scene, and its shadow. This covers
 * the scene part of 26910; Player state 6 and manager publication are separate. */
struct ssx3_player_scene_load {
 struct ssx3_character_process *characters;struct ssx3_native_file_channel *files;
 struct ssx3_renderer *renderer;struct ssx3_texture_registry *registry;
 struct ssx3_player_shadow *shadow;struct ssx3_menu_mesh_scene *scene;
 struct ssx3_player_asset_paths assets;
 struct ssx3_runtime_cancel cancel;
 const int32_t *environment;const float *zero_vector;
 unsigned player,stage,initial_scale_pending,error_is_cleanup;float initial_scale[4];int failure,retirement_error,operation_error;int32_t partial_texture;
 struct ssx3_texture_load_outcome outcome;
};
/* 26975 constructs the scene before26994 binds AttachedEmitterFX. The real
 * Player caller then performs269A9's list preparation on that same owner. */
int ssx3_player_scene_load_begin(struct ssx3_player_scene_load *,struct ssx3_character_process *,
 unsigned,struct ssx3_native_file_channel *,struct ssx3_renderer *,struct ssx3_texture_registry *,
 struct ssx3_player_shadow *,const int32_t environment[10],const float zero_vector[4]);
int ssx3_player_scene_load_prepare(struct ssx3_player_scene_load *);
int ssx3_player_scene_load_open(struct ssx3_player_scene_load *,struct ssx3_character_process *,
 unsigned,struct ssx3_native_file_channel *,struct ssx3_renderer *,struct ssx3_texture_registry *,
 struct ssx3_player_shadow *,const int32_t environment[10],const float zero_vector[4]);
int ssx3_player_scene_load_update(struct ssx3_player_scene_load *,int *scene_ready);
int ssx3_player_scene_load_update_progress(struct ssx3_player_scene_load *,int *,int *,int *,int *,int *);
/* Transfer the fully built scene and its actual queued-draw lifetime to the
 * enclosing Player owner. No frontend actor or backing is borrowed. */
int ssx3_player_scene_load_adopt(struct ssx3_player_scene_load *,struct ssx3_menu_scene_lifetime **);
/* Only for an unpublished scene: actual queued users must retire first.
 * characters==NULL is the consumed receipt, even if a late error is returned. */
int ssx3_player_scene_load_close(struct ssx3_player_scene_load *);
int ssx3_player_scene_load_close_continue(struct ssx3_player_scene_load *,struct ssx3_sound_cancel_outcome *);
#endif
