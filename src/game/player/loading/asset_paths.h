#ifndef SSX3_NATIVE_PLAYER_ASSET_PATHS_H
#define SSX3_NATIVE_PLAYER_ASSET_PATHS_H
#include <stddef.h>
#include <stdint.h>
#include "rendering/textures/texture_registry.h"
#include "services/process/runtime_cancel.h"
struct ssx3_player_load_list;
struct ssx3_native_async_file_load;
struct ssx3_native_file_channel;
struct ssx3_character_process;
struct ssx3_menu_mesh_scene;
/* 1E710/1E7D0: independently deduplicated model and texture paths.
 * The original owner has forty records shared by both lists. */
struct ssx3_player_asset_path { char path[256]; void *data; size_t bytes; struct ssx3_native_async_file_load *operation; size_t attach_detail,attach_part; unsigned phase; };
struct ssx3_player_asset_paths {
 struct ssx3_player_asset_path records[40];
 size_t model_count, texture_count; int failure,operation_error,cleanup_error;unsigned error_is_cleanup;
 struct ssx3_runtime_cancel cancel;
 struct ssx3_owned_texture_collection textures[40];
 const struct ssx3_texture_asset_collection *texture_views[40];
 size_t textures_decoded; struct ssx3_menu_mesh_scene *bound_scene;
};
int ssx3_player_asset_paths_prepare(struct ssx3_player_asset_paths *,const struct ssx3_player_load_list *);
/* Real 20830 queue: completed model files are attached to the genuine scene;
 * completed texture buffers remain owned here for 1E6C0. A false complete
 * result means real requests are still outstanding. */
int ssx3_player_asset_paths_update(struct ssx3_player_asset_paths *,
 struct ssx3_native_file_channel *,const struct ssx3_character_process *,unsigned,
 struct ssx3_menu_mesh_scene *,int *complete,int *close_pending);
int ssx3_player_asset_paths_update_progress(struct ssx3_player_asset_paths *,
 struct ssx3_native_file_channel *,const struct ssx3_character_process *,unsigned,
 struct ssx3_menu_mesh_scene *,int *,int *,int *,int *,int *);
/* 1E6C0: attach the actual decoded texture files to the Player scene;
 * backings remain owned until the real scene-load operation returns. */
int ssx3_player_asset_paths_bind_textures(struct ssx3_player_asset_paths *,struct ssx3_menu_mesh_scene *);
/* Retires actual async owners before releasing buffers; retry when nonzero. */
int ssx3_player_asset_paths_close(struct ssx3_player_asset_paths *,struct ssx3_texture_registry *,int *completed);
int ssx3_player_asset_paths_close_continue(struct ssx3_player_asset_paths *,struct ssx3_texture_registry *,struct ssx3_sound_cancel_outcome *);
#endif
