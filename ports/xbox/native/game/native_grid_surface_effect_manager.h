#ifndef SSX3_NATIVE_GRID_SURFACE_EFFECT_MANAGER_H
#define SSX3_NATIVE_GRID_SURFACE_EFFECT_MANAGER_H
#include "native_grid_surface_effect.h"
#include "native_mesh_strip_effect_owner.h"
#include "native_game_effect_buckets.h"
#include <stddef.h>
struct ssx3_grid_object;struct ssx3_render_world;struct ssx3_native_gameplay_state;struct ssx3_native_game_process_context;
/* Original 1D8B50 is a real bucket-2 object with fifteen effect entries.
 * A retained object owns its model/material while the entry may draw it. */
struct ssx3_surface_effect_entry {
 struct ssx3_surface_effect_configuration config;
 uint32_t model_key;
 unsigned snapshot_restored;
 struct ssx3_grid_object *objects[60];size_t object_count;
 struct ssx3_mesh_strip_effect_owner strip;
 int32_t columns,rows,frame_parity;
 float column_denominator,row_denominator,phase[4],scroll[2];
 float previous[40][3],current[40][3];
 uint32_t sample_count;
};
struct ssx3_surface_effect_manager {
 struct ssx3_game_effect_node node;
 struct ssx3_surface_effect_entry entries[15];
 struct ssx3_native_gameplay_state *parent;
 struct ssx3_native_game_process_context *process;
 struct ssx3_render_world *render;
 float current,base,delta,elapsed;
 uint64_t updated_ns;
 uint32_t update_rate;
 struct ssx3_surface_effect_entry *pending_add,*pending_release;
 const struct ssx3_grid_object *pending_add_object;
 uint32_t pending_model_key,pending_handle;
 size_t actor_borrowers;unsigned retiring,snapshot_active;
};
int ssx3_surface_effect_manager_open(struct ssx3_surface_effect_manager **,struct ssx3_native_gameplay_state *,struct ssx3_render_world *);
int ssx3_surface_effect_manager_close(struct ssx3_surface_effect_manager **);
int ssx3_surface_effect_has_restored_object(const struct ssx3_surface_effect_manager *,const struct ssx3_grid_object *);
int ssx3_surface_effect_attach(struct ssx3_surface_effect_manager *,struct ssx3_grid_object *,const struct ssx3_surface_effect_parameters *,int *attached);
int ssx3_surface_effect_entry_prepare(struct ssx3_surface_effect_manager *,struct ssx3_surface_effect_entry *);
int ssx3_surface_effect_entry_build_prepared(struct ssx3_surface_effect_manager *,struct ssx3_surface_effect_entry *,const struct ssx3_grid_object *);
int ssx3_surface_effect_entry_build(struct ssx3_surface_effect_manager *,struct ssx3_surface_effect_entry *,const struct ssx3_grid_object *);
int ssx3_surface_effect_cancel_partial(struct ssx3_surface_effect_manager *,const struct ssx3_grid_object *);
float ssx3_surface_effect_fraction(uint64_t,uint64_t,uint32_t);
int ssx3_surface_effect_manager_update(struct ssx3_surface_effect_manager *);
struct ssx3_renderer;struct ssx3_patch_source_world;
int ssx3_surface_effect_manager_draw(struct ssx3_surface_effect_manager *,struct ssx3_renderer *,struct ssx3_patch_source_world *);
/* The 1D9500 manager clock, before its per-entry 1D9250 calls. */
int ssx3_surface_effect_advance_clock(struct ssx3_surface_effect_manager *);
/* 1D96F0 selects an existing same-key/0x58 configuration before a free
 * entry. Full fifteen-entry capacity is the Source decline, not an error. */
int ssx3_surface_effect_find_entry(struct ssx3_surface_effect_manager *,
 const struct ssx3_grid_object *,const struct ssx3_surface_effect_configuration *,
 struct ssx3_surface_effect_entry **);
/* 1D8BF0 searches original model key then object handle and swaps the final
 * member into the removed slot. Deferred mesh failure leaves a retryable owner. */
int ssx3_surface_effect_remove_object(struct ssx3_surface_effect_manager *,
 const struct ssx3_grid_object *,int *found);
#endif
