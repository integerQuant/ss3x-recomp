#ifndef SSX3_NATIVE_RENDERER_OWNER_H
#define SSX3_NATIVE_RENDERER_OWNER_H
#include "rendering/renderer/internal.h"
#include "rendering/commands/command_banks.h"
#include "scene/patches/material.h"
#include "rendering/geometry/sphere.h"
#include "services/numeric/game_random.h"
#include "rendering/effects/effect_geometry.h"
#include "scene/weather/weather.h"
#include "rendering/textures/texture_registry.h"
#include "rendering/commands/deferred_owner.h"
#include "scene/patches/tile_registry.h"
#include "frontend/scenes/particles.h"
#include "scene/particles/noise.h"
#include "player/effects/effect_process.h"
#include "player/effects/effects.h"
#include "scene/patches/warp.h"
#include <pthread.h>

/* Process-owned values replace the original renderer/global addresses.
 * The startup owner supplies these once from its decoded title data; game
 * mutations subsequently address these native objects directly. */
struct ssx3_native_display_mode {
 uint32_t width,height;
 VkFormat color_format,depth_format;
 char description[128];
};
struct ssx3_native_game_scheduler;
struct ssx3_native_file_channel;
struct ssx3_native_geometry_group;
struct ssx3_renderer_palette_storage;
struct ssx3_process_light_provider;
struct ssx3_renderer_grid_scene;
struct ssx3_scene_spatial_owner;
/* Process-owned scene flash settings and current renderer output. */
struct ssx3_render_flash {
 int32_t enabled,frame_override,phase_length[4],phase,countdown;
 float phase_strength[3],phase_color[3][3],idle_color[3];
 float storm_intensity,output_strength,output_color[3],duration;
 uint32_t output_mode;
};
/* 223880..223A00 and 301E94..D4: mutable process-lifetime inputs
 * copied into each real LensFX child by 14E8A0. */
struct ssx3_lens_tuning {
 float color[9][4],size[9],position[9];
 float sun_yaw,sun_pitch,sun_extent,flare_scale;
};
struct ssx3_render_world {
 struct ssx3_renderer *renderer;
 struct ssx3_process_light_provider *light_provider;
 struct ssx3_native_geometry_group *geometry_group;
 struct ssx3_renderer_grid_scene *grid_scene;
 struct ssx3_scene_spatial_owner *scene_spatial;
 struct ssx3_deferred_owner deferred;
 struct ssx3_render_globals globals;
 struct ssx3_command_sort_context sort_context;
 float initial_viewport_offset[2];
 struct ssx3_native_display_mode display_mode;
 float projection_offset[2],projection_scale[2];
 float sphere_fade_high,sphere_fade_low;
 float grid_fade_scale;
 float grid_basis[8][4],grid_basis_powers[8][3][4];
 uint8_t grid_basis_dirty;
 float perspective_fov_scale,perspective_min_near;
 float zero_vector[4],homogeneous_origin[4],identity_matrix[16],game_camera_basis[16],unit_axes[3][4];
 float normalization_refinement[4],normalization_half[4];
 float particle_zero_37e0a0[4]; /* distinct process vector used by 1CA900 */
 float contact_coordinates_default[2]; /*37E010: real process BSS defaults. */
 float player_rotation_speed_scale; /* Actual2F0400 mutable process tuning. */
 float initial_actor_transform[8];
 /* Real process scene scratch and numeric algorithm selection. */
 float menu_mesh_scratch[64][16],identity_transform[8];
 uint32_t mesh_packed_influences,mesh_packed_store_variant;
 struct ssx3_native_weather weather;
 uint32_t depth_mode;
 struct ssx3_native_sphere sphere;
 struct ssx3_game_random random;
 struct ssx3_render_flash flash;
 struct ssx3_patch_warp warp;
 const struct ssx3_patch_source_group *patch_special_group;int32_t patch_special_divisor;
 int32_t visual_display_request,visual_display_pending;
 int32_t visual_fog_override,visual_flash_override,visual_material_override;
 float visual_secondary_color[3],visual_material[7];
 struct ssx3_menu_particle_shared menu_particles;
 /* Title-owned world survives renderer close/reopen; mutable Source tuning
  * survives renderer recreation and retires with the title process. */
 struct ssx3_lens_tuning lens_tuning;
 uint8_t lens_enabled; /* 301CA4: 1471DE / 146D08. */
 struct ssx3_player_effect_process player_effects;
 struct ssx3_player_effects_process player_effects_tuning;
 struct ssx3_particle_process_inputs particle_inputs;
 struct ssx3_native_game_scheduler *scheduler;
 struct ssx3_native_file_channel *files;
 float menu_directional_intensity;
 float menu_lighting_tint_argb[4];
};
void ssx3_render_flash_initialize(struct ssx3_render_flash *);
void ssx3_render_flash_start(struct ssx3_render_world *,float);
int ssx3_render_flash_take_sound_trigger(struct ssx3_render_world *);
void ssx3_render_flash_update(struct ssx3_render_world *);
/* The three original channel consumers pass indices 0 through 2. */
double ssx3_render_flash_channel(const struct ssx3_render_world *,unsigned);
struct ssx3_native_execution_manager;
struct ssx3_renderer_owner {
 pthread_t source_thread;
 struct ssx3_native_execution_manager **execution_slot;
 struct ssx3_renderer renderer;
 /* Source 33A510 has process lifetime, even after CrowdMan2d destruction. */
 struct ssx3_patch_material crowd2d_material;
 unsigned crowd2d_material_active;size_t crowd2d_model_borrowers;
 struct ssx3_render_world *world;
 struct ssx3_command_banks commands;
 /* Fatal-only: all actual GPU/CPU readers retired and queued work discarded. */
 unsigned fatal_quiesced;
 struct ssx3_render_state states[4];
 struct ssx3_effect_assets effect_assets;
 /* The global FX selector table has exactly one actual 146570 owner. */
 struct ssx3_native_first_state *effect_frontend;
 struct ssx3_gameplay_cc990_roster *effect_gameplay;
 struct ssx3_texture_registry texture_registry;
 struct ssx3_patch_tile_registry patch_tiles;
 struct ssx3_effect_geometry effect_geometry;
 struct ssx3_renderer_palette_storage *palette_storage;
 struct ssx3_native_texture *default_back_image,*default_depth_image;
 struct ssx3_matrix_slot matrices[2][32];
 struct ssx3_camera_state cameras[4];
 pthread_mutex_t mutex;
 unsigned mutex_open;
 float viewport_offset[2];
 struct ssx3_native_display_mode *display_mode;
 int32_t viewport_limit_mode;
 unsigned viewport_limit_initialized,viewport_limit_borrowers;
 int32_t current_display_mode;
 int32_t visual_presentation_mode;
 uint32_t projection_mode;
 float viewport_factors[4];
};
/* One fresh process world, before renderer publication. Mutable calibration
 * and depth policy begin with the authenticated title's static values. */
void ssx3_render_world_initialize(struct ssx3_render_world *);
/* These reconstruct allocation/base construction separately from the original
 * resource initialization. A constructed object is not an initialized device. */
int ssx3_renderer_owner_allocate(struct ssx3_renderer_owner **,
 struct ssx3_render_world *,struct ssx3_graphics *);
int ssx3_renderer_owner_open_lock(struct ssx3_renderer_owner *);
/* The original device-state initialization point, after real device creation;
 * this initializes consumed game values, without claiming resource readiness. */
void ssx3_renderer_device_state_initialize(struct ssx3_renderer *);
int ssx3_renderer_owner_open_effect_geometry(struct ssx3_renderer_owner *);
int ssx3_renderer_owner_close_effect_geometry(struct ssx3_renderer_owner *);
/* Actual renderer resource cleanup and actor quiescence must precede this
 * final CPU-storage release; an active graphics operation makes it fail. */
int ssx3_renderer_owner_free_storage(struct ssx3_renderer_owner **);
int ssx3_renderer_state_scope_available(struct ssx3_renderer *);
int ssx3_renderer_frame_lock(struct ssx3_renderer *);
int ssx3_renderer_frame_unlock(struct ssx3_renderer *);
#endif
