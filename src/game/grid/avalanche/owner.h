#ifndef SSX3_NATIVE_AVALANCHE_OWNER_H
#define SSX3_NATIVE_AVALANCHE_OWNER_H
#include <stddef.h>
#include <stdint.h>
#include "audio/process/sound_cancel_outcome.h"
#include "frontend/scenes/game_derived_particle.h"
#include "scene/particles/curve.h"
struct ssx3_grid_object;
struct ssx3_wscript_process;struct ssx3_wscript_vm_argument;
struct ssx3_native_file;
struct ssx3_native_file_channel;
struct ssx3_avalanche_node_definition;
struct ssx3_avalanche_definition_root;
struct ssx3_avalanche_node;
struct ssx3_avalanche_sound;struct ssx3_native_sound_context;struct ssx3_danger_manager;struct ssx3_render_world;
struct ssx3_avalanche_active_instance {
 struct ssx3_avalanche_definition_root *definition;struct ssx3_avalanche_node *nodes;
 struct ssx3_avalanche_node **node_order;size_t node_count;
 struct ssx3_avalanche_sound *sound;struct ssx3_native_sound_context *sound_context;struct ssx3_danger_manager *danger;
 struct ssx3_native_gameplay_state *game;
 const struct ssx3_render_world *render;float elapsed;size_t frame_cursor,threshold_cursor;
 int retire_error,retire_operation_error,retire_cleanup_error;
 uint8_t sound_counted,danger_counted,retire_started,frame_active,frame_retire_node,owner_loans;
};
/* Actual 135A10 inputs, from the process-lifetime 64-node Avalanche pool.
 * The producer owns every object pointer and its lifetime; the controller
 * only observes it while the serialized game actor runs. */
struct ssx3_avalanche_node {
 struct ssx3_avalanche_node_definition *definition;
 struct ssx3_game_derived_particle effect; /* static embedded 1CAD00 */
 float position[4],matrix[16],scale;int32_t sample_index;uint8_t reset_pending,derived_color_active,seek_restore;
 float sound_position[4],sound_color[4],sound_matrix[16],sound_gain;struct ssx3_avalanche_node *next_active;
 int retire_error,retire_operation_error,retire_cleanup_error;unsigned retire_pending;
};
struct ssx3_avalanche_node_definition {
 struct ssx3_avalanche_node_definition *next;
 struct ssx3_grid_object *object;
 struct ssx3_avalanche_node *active_node;
 float position[4],duration,fade_in,fade_out,radius;
 int32_t source_flags;uint16_t kind;uint8_t object_loan,particle_present;
 struct ssx3_particle_emitter_parameters particle;
 const unsigned char *samples;
 uint8_t samples_owned;
};
struct ssx3_avalanche_event {uint32_t value;void *binding;};
struct ssx3_avalanche_threshold {uint16_t low,high;};
struct ssx3_avalanche_definition_root {
 struct ssx3_avalanche_definition_root *next;
 uint32_t key;
 struct ssx3_avalanche_node_definition *nodes;
 struct ssx3_avalanche_event *events;size_t event_capacity;
 struct ssx3_avalanche_threshold *thresholds;size_t threshold_capacity;
 uint16_t event_count,threshold_count;
};
struct ssx3_avalanche_install {
 struct ssx3_avalanche_owner *owner;const void *bytes;size_t size;unsigned phase,cancelling,clear_error_inherited;int error,retire_error;
};
struct ssx3_avalanche_owner {
 struct ssx3_avalanche_node nodes[64];
 struct ssx3_avalanche_active_instance *active_instances[16];
 struct ssx3_avalanche_definition_root *definitions;
 struct ssx3_avalanche_node_definition *definition_lookup[256];size_t definition_count;
 /* 1389E0 leaks separately owned samples when the wire is borrowed. */
 struct ssx3_avalanche_node_definition *retained_samples;
 const unsigned char *resource;
 size_t resource_size;
 struct ssx3_native_file *file;
 struct ssx3_native_file_channel *file_channel;
 uint8_t resource_owned,loading,constructed,resource_bound,borrowed_retired;
 uint8_t restore_active,restore_internal;
 size_t clear_cursor;int clear_error;unsigned clear_active;const void *clear_owner;struct ssx3_sound_cancel_outcome clear_retirement;
 struct ssx3_avalanche_install *install;unsigned install_internal;
};
/* Independent mutable .data cells survive reconstruction of the owner. */
struct ssx3_avalanche_tuning {uint32_t playback_enabled;float playback_step,particle_color_scale;int32_t reset_requested,start_requested,start_key,update_requested;};
struct ssx3_avalanche_tuning *ssx3_avalanche_process_tuning(void);
/* 223670 constructs 64 slots, while the image's genuine initial BSS sets
 * 344758 and each previously unwritten node definition pointer to zero. */
int ssx3_avalanche_construct_initial(struct ssx3_avalanche_owner *);
/* 138C40 installs the actual kind22 wire loan. Caller retains that storage
 * until replacement or the owner releases it. NULL never means empty wire. */
int ssx3_avalanche_install_borrowed_continue(struct ssx3_avalanche_install *,struct ssx3_avalanche_owner *,const void *,size_t,int *);
int ssx3_avalanche_install_borrowed_cancel(struct ssx3_avalanche_install *,int *);
/* 139B80: real Source-priority file transaction; the genuine provider path
 * is supplied by the game-mode course owner. */
int ssx3_avalanche_load_file(struct ssx3_avalanche_owner *,struct ssx3_native_file_channel *,const char *path);
/* 1389E0/138A60 teardown only after genuine active instances retire. */
int ssx3_avalanche_clear_definitions(struct ssx3_avalanche_owner *);
int ssx3_avalanche_clear_definitions_continue(struct ssx3_avalanche_owner *,int *);
int ssx3_avalanche_clear_definitions_owned_continue(struct ssx3_avalanche_owner *,const void *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_avalanche_clear_definitions_join_owned_continue(struct ssx3_avalanche_owner *,const void *,struct ssx3_sound_cancel_outcome *);
/* 138400: original script-produced keyed definition and object lifetime. */
int ssx3_avalanche_register_definition(struct ssx3_avalanche_owner *,uint32_t,struct ssx3_grid_object *,float,float,float,int32_t,int32_t);
int ssx3_avalanche_script_define(struct ssx3_wscript_process *,const struct ssx3_wscript_vm_argument *,size_t);
int ssx3_avalanche_script_start(struct ssx3_wscript_process *,const struct ssx3_wscript_vm_argument *,size_t);
int ssx3_avalanche_script_particle(struct ssx3_wscript_process *,const struct ssx3_wscript_vm_argument *,size_t);
/* Native94 admission: the active effect owner is required on a matching
 * definition; genuine absent/duplicate/full Source results are returned. */
struct ssx3_native_gameplay_state;struct ssx3_native_sound_context;
int ssx3_avalanche_start_live(struct ssx3_avalanche_owner *,uint32_t,struct ssx3_native_gameplay_state *,struct ssx3_render_world *,struct ssx3_native_sound_context *,struct ssx3_avalanche_sound *,int32_t *);
int ssx3_avalanche_retire_instance(struct ssx3_avalanche_owner *,size_t);
struct ssx3_sound_cancel_outcome;
int ssx3_avalanche_retire_instance_outcome(struct ssx3_avalanche_owner *,size_t,struct ssx3_sound_cancel_outcome *);
int ssx3_avalanche_retire_instance_continue(struct ssx3_avalanche_owner *,size_t,int *);
int ssx3_avalanche_instance_frame(struct ssx3_avalanche_owner *,size_t);
int ssx3_avalanche_node_pose_at(struct ssx3_avalanche_active_instance *,struct ssx3_avalanche_node *,float,int,int,int *);
struct ssx3_avalanche_sound_aggregate {float position[4],gain,distance;int32_t count;uint8_t has_kind2;};
int ssx3_avalanche_sound_aggregate(const struct ssx3_avalanche_owner *,const float listener[4],const float initial[4],struct ssx3_avalanche_sound_aggregate *);
int32_t ssx3_avalanche_sound_volume(const struct ssx3_avalanche_sound_aggregate *);
/* 137900: real actor destructor, definition unlink, particle track reset. */
struct ssx3_render_world;
int ssx3_avalanche_node_retire(struct ssx3_avalanche_node *,int force,const struct ssx3_render_world *);
int ssx3_avalanche_node_retire_continue(struct ssx3_avalanche_node *,int,const struct ssx3_render_world *,int *);
int ssx3_avalanche_node_fade(struct ssx3_avalanche_node *,float);
struct ssx3_player_effect_process;
int ssx3_avalanche_node_start_particle(struct ssx3_avalanche_node *,struct ssx3_render_world *,const struct ssx3_player_effect_process *);
/* 135AD0 binds the actual resource to established definition owners. */
int ssx3_avalanche_bind_resource(struct ssx3_avalanche_owner *);
/* 135A10: no matching real active node leaves the caller's matrix intact. */
int ssx3_avalanche_snapshot_transform(const struct ssx3_avalanche_owner *,const struct ssx3_grid_object *,float matrix[16]);
/* Until 138A60 and the producer's actual effects/loans are connected,
 * preserve their backing rather than declaring a successful teardown. */
int ssx3_avalanche_close_empty(struct ssx3_avalanche_owner *);
struct ssx3_patch_tint_source;
int ssx3_avalanche_object_tint(struct ssx3_avalanche_owner *,const struct ssx3_grid_object *,struct ssx3_patch_tint_source *);
#endif
