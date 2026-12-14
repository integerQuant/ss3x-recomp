#ifndef SSX3_NATIVE_MENU_PARTICLES_H
#define SSX3_NATIVE_MENU_PARTICLES_H
#include "rendering/renderer/renderer.h"
#include "frontend/scenes/auxiliary.h"
#include "scene/particles/curve.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_renderer;
struct ssx3_command_banks;
struct ssx3_game_derived_particle;
struct ssx3_menu_particle_effect;
struct ssx3_menu_particle_effect_ops {
 int (*destroy)(struct ssx3_menu_particle_effect **);
 void (*release_tracks)(struct ssx3_menu_particle_effect *);
 int (*allocate_tracks)(struct ssx3_menu_particle_effect *);
 int (*reset_tracks)(struct ssx3_menu_particle_effect *,const float[4]);
};
struct ssx3_menu_particle_manager;
/* A manager record owns the complete effect configuration read by 1CA900
 * and the additional live selection and transform inputs used by 134B50. */
struct ssx3_menu_particle_preset {
 struct ssx3_particle_curve_preset curve;
 float position_adjustment[3],attachment_offset[3],rotation[3];
 float distance_limits[2],visibility_threshold,orientation_threshold,orientation_scale;
};
struct ssx3_menu_particle_process { struct ssx3_menu_particle_preset preset[20]; unsigned initialized; };
struct ssx3_menu_particle_shared {
 uint32_t collection_count;
 struct ssx3_menu_particle_manager *manager;
 struct ssx3_menu_particle_process process;
 unsigned char manager_closing;
};
/* 1CAC00 retains this game effect and its actual owned tracks. */
struct ssx3_menu_particle_effect {
 const struct ssx3_menu_particle_effect_ops *ops;
 struct ssx3_game_derived_particle *derived_owner;
 /* Source +1F0 is a live count, incremented/decremented by 1C8C00. */
 uint32_t active_entries;
 /* Two real owned track allocations from 1CA8B0/1C8AD0. */
 float (*first_track)[4],(*second_track)[4];
 int32_t track_count,track_cursor;
 size_t track_capacity;
 uint8_t tracks_active;
 struct ssx3_render_state state;
 struct ssx3_particle_curve curve;
 /* 134B50 reads the selected manager record live; collection destruction
  * closes the manager first, and the effect destructor never dereferences it. */
 const struct ssx3_menu_particle_preset *preset;
 int32_t attachment_identifier;
 uint8_t manually_suppressed;
 float selection_phase;
 struct ssx3_particle_bounds visibility_bounds;
 float texture_frame,texture_frame_rate,stream_advance_control;
 int32_t raster_mode,texture_selector_base,texture_frame_count;
 float previous_first[4],previous_second[4],previous_third[4];
 uint8_t enabled,owner_active;
};
/* Concrete 1345D0/134AA0 native destructor; the effect asset owner sets
 * this operations table on the actual heap-owned native object. */
extern const struct ssx3_menu_particle_effect_ops ssx3_menu_particle_effect_ops;
/* 1CA830 sets only the original constructor fields; the asset owner must
 * initialize all other semantic fields before an operation reads them. */
int ssx3_menu_particle_effect_create(struct ssx3_menu_particle_effect **);
/* 1CA8B0 owns both native track allocations. A failed second allocation
 * preserves the first for the actual effect destructor. */
int ssx3_menu_particle_effect_allocate_tracks(struct ssx3_menu_particle_effect *);
int ssx3_menu_particle_effect_allocate_base_tracks(struct ssx3_menu_particle_effect *);
void ssx3_menu_particle_effect_release_tracks(struct ssx3_menu_particle_effect *);
void ssx3_menu_particle_effect_release_base_tracks(struct ssx3_menu_particle_effect *);
/* 1C8B30: reset the real track entries from the process vector and clear
 * the live active count only when the source loop actually runs. */
int ssx3_menu_particle_effect_reset_tracks(struct ssx3_menu_particle_effect *,
 const float process_initial[4]);
int ssx3_menu_particle_effect_reset_base_tracks(struct ssx3_menu_particle_effect *,const float[4]);
/* 1CA900 uses the actual process RNG, default draw state and preset owner. */
int ssx3_menu_particle_effect_configure(struct ssx3_menu_particle_effect *,
 const struct ssx3_particle_curve_preset *,float random_selector,
 const float matrix[16],const float initial_vector[4],
 const struct ssx3_render_state *default_state,struct ssx3_game_random *);
/* 1C8BD0. Optional vectors are native actor-owned inputs. The caller admits
 * disjoint vector storage or an exact same-vector alias before this operation. */
int ssx3_menu_particle_effect_update(struct ssx3_menu_particle_effect *,
 const float *first_or_null,const float *second_or_null,uint8_t active,float elapsed);
struct ssx3_menu_actor;
struct ssx3_player;
struct ssx3_menu_scene_lifetime;
struct ssx3_menu_mesh_scene;
struct ssx3_menu_particle_view { uint8_t owner_active,effects_visible; };
struct ssx3_menu_particle_collection {
 struct ssx3_menu_auxiliary base;
 struct ssx3_menu_particle_shared *shared;
 unsigned char close_phase,close_index,close_busy;
 unsigned char bones_resolved,special_attachment_active;
 int32_t bone_indices[26];
 struct ssx3_menu_scene_lifetime *mesh_owner;
 struct ssx3_menu_mesh_scene *pending_actor_scene,*pending_player_scene;
 struct ssx3_menu_particle_effect *effect[10];
 struct ssx3_menu_particle_view *view;
 struct ssx3_menu_actor *actor;
 struct ssx3_player *player;
};
/* 134790 resolves the two live scene groups before the update loop. */
int ssx3_menu_particles_resolve_bones(struct ssx3_menu_particle_collection *);
/* 1346F0 replaces the collection's scene and invalidates cached indices. */
int ssx3_menu_particles_bind_scene(struct ssx3_menu_particle_collection *,
 struct ssx3_menu_scene_lifetime *);
/* At 827D8 the actor owns a real constructed scene before it is loaded and
 * admitted to its lifetime owner. After adoption the actual caller publishes
 * the same scene to this collection; it must not infer that transfer by frame. */
int ssx3_menu_particles_bind_actor_scene(struct ssx3_menu_particle_collection *,
 struct ssx3_menu_actor *);
int ssx3_menu_particles_publish_actor_scene(struct ssx3_menu_particle_collection *);
/* The real Player binds its constructed scene at 26994, before load adoption. */
int ssx3_player_particles_bind_scene(struct ssx3_menu_particle_collection *);
int ssx3_player_particles_publish_scene(struct ssx3_menu_particle_collection *);
struct ssx3_menu_particle_modes {const uint32_t *values;size_t count;};
int ssx3_menu_particle_prepare(struct ssx3_menu_particle_effect *,int32_t,struct ssx3_renderer *,const struct ssx3_menu_particle_modes *,int *);
void ssx3_menu_particle_draw_effect(struct ssx3_menu_particle_effect *,int32_t,struct ssx3_renderer *,struct ssx3_command_banks *,const struct ssx3_menu_particle_modes *);
/* 134600/134630 are the actual shared manager operations. A failed open or
 * close retains any real partial manager in shared->manager for cleanup. */
int ssx3_menu_particle_manager_open(struct ssx3_menu_particle_shared *);
int ssx3_menu_particle_manager_close(struct ssx3_menu_particle_shared *);
/* Process-owned source configurations survive manager close/reopen. */
int ssx3_menu_particle_process_initialize(struct ssx3_menu_particle_shared *);
struct ssx3_menu_particle_preset *ssx3_menu_particle_process_preset(
 struct ssx3_menu_particle_shared *,unsigned index);
const struct ssx3_menu_particle_preset *ssx3_menu_particle_manager_preset(
 const struct ssx3_menu_particle_shared *,unsigned index);
/* 134B10/134660. The returned owner is the actor's actual +C70 object. */
int ssx3_menu_particle_collection_create(struct ssx3_menu_particle_collection **,
 struct ssx3_menu_particle_shared *,struct ssx3_menu_actor *);
int ssx3_player_particle_collection_create(struct ssx3_menu_particle_collection **,
 struct ssx3_menu_particle_shared *,struct ssx3_player *);
int ssx3_particle_collection_close(struct ssx3_menu_particle_collection **);
int ssx3_particle_collection_remove(struct ssx3_menu_particle_collection *,unsigned);
/* 1C33A0: real animated-track producer; implemented by the effect geometry
 * owner, not a callback that can claim success without a draw. */
void ssx3_renderer_produce_animated_tracks(struct ssx3_renderer *,
 struct ssx3_command_banks *,struct ssx3_menu_particle_effect *);
void ssx3_menu_particles_draw(struct ssx3_menu_particle_collection *,
 struct ssx3_renderer *,struct ssx3_command_banks *,const struct ssx3_menu_particle_modes *);
#endif
