#ifndef SSX3_NATIVE_GAMEPLAY_WORLD_H
#define SSX3_NATIVE_GAMEPLAY_WORLD_H
#include "gameplay/world/game_world_parent.h"
#include "scene/lighting/cache.h"
#include "scene/lighting/region.h"
#include "scene/settings/setting_query.h"
#include "scene/settings/setting_world.h"
/* The world-related subowners of the actual CC gameplay owner. The surrounding
 * gameplay owner remains responsible for joining its Source worker first. */
struct ssx3_scene_light_palette_file;
struct ssx3_gameplay_cc370;struct ssx3_player_world_owner;
struct ssx3_gameplay_world {
 struct ssx3_gameplay_cc370 *cc370_owner; /* Source task owns World until joined. */
 struct ssx3_scene_spatial_owner spatial;
 struct ssx3_render_world *render;
 struct ssx3_game_world_parent parent;
 /* Real 152380 WorldLightMan backing, owned between World and WScriptMan.
  * Cached queries must retire before their world/tree resource owners. */
 struct ssx3_scene_light_cache light_cache;
 struct ssx3_scene_light_regions light_regions;
 struct ssx3_scene_setting_query light_query;
 struct ssx3_scene_setting_link light_query_link;
 struct ssx3_scene_setting_world *light_settings;
 struct ssx3_player_world_owner *light_nash; /* 1523F4 real +20 parent */
 struct ssx3_scene_light_palette_file *palette_owner;
 struct ssx3_game_world_map_process maps;
 int first_error,operation_error;
  unsigned tail_effect_borrowers,frame_draw_borrowers;
  unsigned constructing,lights_constructed,closing,effect_groups_borrowers,actor_registry_borrowers,player_borrowers,avalanche_borrowers,contact_cache_borrowers,view_borrowers,effect_setting_borrowers,course_trigger_borrowers,sky_borrowers,course_borrowers;
};
/* Separate source points CCB10 World, CCB3E WorldLightMan and CCB6B
 * WScript map. Each owns its partial work until world_close. */
int ssx3_gameplay_world_construct_parent(struct ssx3_gameplay_world *,struct ssx3_render_world *,
 struct ssx3_native_file_channel *,int,const uint32_t[3],const uint32_t[3],struct ssx3_scene_setting_world *);
int ssx3_gameplay_world_construct_lights(struct ssx3_gameplay_world *,struct ssx3_scene_setting_world *);
int ssx3_gameplay_world_construct_lights_for_nash(struct ssx3_gameplay_world *,struct ssx3_scene_setting_world *,struct ssx3_player_world_owner *);
int ssx3_gameplay_world_construct_maps(struct ssx3_gameplay_world *);
int ssx3_gameplay_world_construct(struct ssx3_gameplay_world *,struct ssx3_render_world *,
 struct ssx3_native_file_channel *,int,const uint32_t[3],const uint32_t[3],struct ssx3_scene_setting_world *);
int ssx3_gameplay_world_load(struct ssx3_gameplay_world *,
 struct ssx3_gameplay_cached_object **const *,size_t,const char *,int32_t);
int ssx3_gameplay_world_tick(struct ssx3_gameplay_world *,int32_t,int32_t);
/* Borrow the real decoded irr.dat owner until World teardown completes. */
int ssx3_gameplay_world_bind_palette(struct ssx3_gameplay_world *,struct ssx3_scene_light_palette_file *);
/* Call after the actual gameplay worker/consumers have joined; query owners
 * of the spatial tree must themselves retire before final completion. */
int ssx3_gameplay_world_close_continue(struct ssx3_gameplay_world *,struct ssx3_grid_retirement_outcome *);
int ssx3_gameplay_world_close_diagnostic(int,const struct ssx3_grid_retirement_outcome *);
int ssx3_gameplay_world_close(struct ssx3_gameplay_world *);
int ssx3_gameplay_world_acquire_avalanche(struct ssx3_gameplay_world *);
int ssx3_gameplay_world_release_avalanche(struct ssx3_gameplay_world *);
int ssx3_gameplay_world_acquire_player(struct ssx3_gameplay_world *);
int ssx3_gameplay_world_release_player(struct ssx3_gameplay_world *);
#endif
