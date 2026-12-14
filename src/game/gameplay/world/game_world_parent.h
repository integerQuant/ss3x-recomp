#ifndef SSX3_NATIVE_GAME_WORLD_PARENT_H
#define SSX3_NATIVE_GAME_WORLD_PARENT_H
#include "grid/actors/actor.h"
#include "grid/world/collision_cache.h"
#include "grid/resources/metadata_parent.h"
#include "scene/settings/setting_actor.h"
#include "gameplay/world/world_section_map.h"
struct ssx3_game_world_map_process;
/* The native CC gameplay-world caller owns this actual parent, separately
 * from its 1682E0 process-map and separately allocated spatial owner. */
struct ssx3_game_world_parent {
 struct ssx3_native_grid_actor grid;
 struct ssx3_grid_metadata_parent metadata;
 struct ssx3_scene_setting_actor settings;
 struct ssx3_grid_collision_cache collision;
 struct ssx3_grid_backend_context backend;
 struct ssx3_grid_invalidation invalidation;
 struct ssx3_world_section_maps *maps;
 struct ssx3_game_world_map_process *map_process;
 struct ssx3_scene_spatial_owner *spatial;
 int first_error,operation_error,load_error;
 unsigned constructed,metadata_open,closing;
};
/* Source 1A2570: retain all real partial allocations on failure. */
int ssx3_game_world_parent_construct(struct ssx3_game_world_parent *,struct ssx3_render_world *,
 struct ssx3_native_file_channel *,int,const uint32_t[3],const uint32_t[3],struct ssx3_scene_setting_world *);
/* World-section-map portion of 1682E0 borrows the already constructed
 * 1A2570 parent. The surrounding script/effect process and its constructor
 * effects still require native reconstruction before production adoption. */
struct ssx3_game_world_map_process {struct ssx3_game_world_parent *parent;struct ssx3_world_section_maps sections;unsigned script_borrowers;};
int ssx3_game_world_map_process_construct(struct ssx3_game_world_map_process *,struct ssx3_game_world_parent *);
int ssx3_game_world_map_process_close(struct ssx3_game_world_map_process *);
/* Source 1A2B80: spatial, map, regions and player arrays are the real CC/1682E0 owners. */
int ssx3_game_world_parent_load(struct ssx3_game_world_parent *,struct ssx3_game_world_map_process *,
 struct ssx3_scene_spatial_owner *,struct ssx3_scene_light_regions *,
 struct ssx3_gameplay_cached_object **const *,size_t,const char *,int32_t);
int ssx3_game_world_parent_tick(struct ssx3_game_world_parent *,int32_t,int32_t);
int ssx3_game_world_parent_unload_continue(struct ssx3_game_world_parent *,struct ssx3_grid_retirement_outcome *);
int ssx3_game_world_parent_close_continue(struct ssx3_game_world_parent *,struct ssx3_grid_retirement_outcome *);
int ssx3_game_world_parent_unload(struct ssx3_game_world_parent *);
/* Caller invokes after the real gameplay worker has joined. */
int ssx3_game_world_parent_begin_close(struct ssx3_game_world_parent *);
int ssx3_game_world_parent_close(struct ssx3_game_world_parent *);
#endif
