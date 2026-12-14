#ifndef SSX3_NATIVE_PLAYER_SCRIPT_H
#define SSX3_NATIVE_PLAYER_SCRIPT_H
#include "scripts/script_observer.h"
#include "services/runtime_cancel.h"
#include "scripts/player_script_lifecycle.h"
#include "player/player_animation_sound.h"
struct ssx3_player;
struct ssx3_render_world;
struct ssx3_player_manager;
struct ssx3_character_process;
struct ssx3_game_services_data;
struct ssx3_animation_assets;
struct ssx3_animation_asset_entry;
struct ssx3_script_sound_resources;
struct ssx3_script_sound_resource;
struct ssx3_game_services_owner;struct ssx3_native_sound_process;
struct ssx3_player_script_motion_inputs;
/* The actual embedded F6490 Player module and handler. All pointers borrow
 * their real Source-owned processes through registration and removal. */
struct ssx3_player_script {
 struct ssx3_native_script_observer_module module;
 struct ssx3_native_script_handler handler;
 struct ssx3_native_script_handler *handlers[1];
 struct ssx3_native_script_observer_registry *registry;
 struct ssx3_player *player;
 struct ssx3_player_manager *players;
 struct ssx3_character_process *characters;
 struct ssx3_game_services_data *service_data;
 struct ssx3_game_services_owner *services;
 struct ssx3_native_sound_process *sound_process;
 const float *speech_listener_range; /* actual process-lifetime 2FFF2C */
 struct ssx3_render_world *world;
 struct ssx3_animation_assets *animations;
 struct ssx3_script_sound_resources *sounds;
 float relative_matrix[16],rotation[3];
 float authored_matrix[16]; /* F6540's live local across its real FA5B0 call. */
 struct ssx3_animation_asset_entry *settings; /* F78B0 result. */
 struct ssx3_script_sound_resource *aux_settings; /* F78C0 result. */
 /* Live Player-view script state: +346, +A85, +A90..+AA8 and the four
  * +AB4 sound handles, owned once here. Shared effect flags live on Player. */
 uint8_t saved_stance,sound_pending;
 float event_position[4],event_rotation[3];
 uint32_t event_state_ab0; /* Player +AB0, cleared at real enter/leave points. */
 int32_t sound_handles[4];
 struct ssx3_player_animation_sound_operation sound_launch;
 struct ssx3_native_speech_entity *scope_entity; /* real attached-scope loan */
 /* Actual Source-owner borrows; they remain valid through observer detach. */
 const struct ssx3_player_script_lifecycle_inputs *lifecycle;
 const struct ssx3_player_script_motion_inputs *motion;
 struct ssx3_player_script_leave leave;
 unsigned constructed,entry_stage,retiring,leave_active;
 struct ssx3_runtime_cancel scope_retirement,close_retirement;
};
/* F6490 builds the embedded core before Player children; F4890 publishes it
 * only after the actual Player shadow constructor. A partial registration
 * remains owned and is removed by close. */
int ssx3_player_script_construct_core(struct ssx3_player_script *,struct ssx3_player *,struct ssx3_render_world *);
int ssx3_player_script_register(struct ssx3_player_script *,struct ssx3_native_script_observer_registry *);
/* Source actor serializes admission with callbacks. Before 110350: refuse new
 * callbacks and abort only a real in-flight script effect. The scope remains
 * attached until F48B0 invokes its real leave in the original order. */
int ssx3_player_script_retire_admit(struct ssx3_player_script *);
/* Detach an actual active/partial scope before Physics destruction. The core
 * remains registered/removing until its original F48B0 retirement point. */
int ssx3_player_script_retire_scope(struct ssx3_player_script *,int *consumed);
int ssx3_player_script_retire_sound(struct ssx3_player_script *,int *consumed);
int ssx3_player_script_close(struct ssx3_player_script *,int *native_error);
/* Bind actual process owners when they are published; Source serializes this
 * with handler operations and retires them after the module. */
void ssx3_player_script_bind_process(struct ssx3_player_script *,struct ssx3_player_manager *,
 struct ssx3_character_process *,struct ssx3_game_services_data *,struct ssx3_animation_assets *,
 struct ssx3_script_sound_resources *);
void ssx3_player_script_bind_speech(struct ssx3_player_script *,struct ssx3_game_services_owner *,struct ssx3_native_sound_process *,const float *listener_range);
int ssx3_player_script_bind_lifecycle(struct ssx3_player_script *,
 const struct ssx3_player_script_lifecycle_inputs *,const struct ssx3_player_script_motion_inputs *);
/* F6800, excluding the registry-owned F4940 group decrement. */
void ssx3_player_script_clear_transform(struct ssx3_player_script *);
struct ssx3_script_rider_metadata;
int ssx3_player_script_transform_begin(struct ssx3_player_script *,const struct ssx3_script_rider_metadata *);
int ssx3_player_script_transform_finish(struct ssx3_player_script *,const float position[4],const float rotation[3]);
int ssx3_player_script_bind_assets(struct ssx3_player_script *,int32_t source_key);
int ssx3_player_script_animation_id(struct ssx3_player_script *,uint32_t ordinal,uint32_t *clip,uint8_t *bank);
int ssx3_player_script_sound_id(const struct ssx3_player_script *,int32_t instrument,int32_t *effect,int32_t *resolved_instrument);
struct ssx3_player_track_data;
struct ssx3_player_script_markers;
struct ssx3_grid_world;
struct ssx3_player_world_owner;
/* F6540 excluding F4930, whose one-time counter belongs to the registry.
 * The caller supplies the real live gameplay owners and current 4FD30 ID. */
int ssx3_player_script_enter_transform(struct ssx3_player_script *,struct ssx3_native_script_scope *,
 const struct ssx3_player_track_data *,const struct ssx3_player_script_markers *,
 const struct ssx3_grid_world *,struct ssx3_player_world_owner *,const int32_t *actual_course_id);
struct ssx3_animation_process;
struct ssx3_menu_animation_catalog;
struct ssx3_game_random;
int ssx3_player_script_enter_animation(struct ssx3_player *,struct ssx3_animation_process *,
  const struct ssx3_menu_animation_catalog *,struct ssx3_game_random *,const float identity[8],
  const struct ssx3_player_reset_services *);
int ssx3_player_script_empty_animation(struct ssx3_player *,struct ssx3_animation_process *,
 const struct ssx3_menu_animation_catalog *,struct ssx3_game_random *,const float identity[8]);
int ssx3_player_script_enter_values(struct ssx3_player_script *,struct ssx3_native_script_scope *);
int ssx3_player_script_enter_channels(struct ssx3_player_script *);
int ssx3_player_script_leave_flags(struct ssx3_player_script *);
int ssx3_player_script_enter_pose(struct ssx3_player_script *,const float refinement[4],const float half[4]);
int ssx3_player_script_enter_velocity(struct ssx3_player_script *,const float source_zero[4]);
int ssx3_player_script_update_motion(struct ssx3_player_script *,const float values[6],const float refinement[4],const float half[4]);
struct ssx3_menu_mesh_scene;
int ssx3_player_script_scene_group(struct ssx3_menu_mesh_scene *,int32_t group,int channel,int enabled);
int ssx3_player_script_scene_base(struct ssx3_menu_mesh_scene *,int entering);
struct ssx3_bolt_catalog;struct ssx3_bolt_equipment;
int ssx3_player_script_scene_equipment(struct ssx3_menu_mesh_scene *,const struct ssx3_bolt_catalog *,const struct ssx3_bolt_equipment *,unsigned mode,int entering);
struct ssx3_native_sound_context;
int ssx3_player_script_sound_reap(struct ssx3_player_script *,struct ssx3_native_sound_context *,unsigned *cursor);
struct ssx3_native_script_event_item;
int ssx3_player_script_sound_retire_inactive(struct ssx3_player_script *,struct ssx3_native_sound_context *,const struct ssx3_native_script_event_item *,unsigned *cursor,int *pending_error);
int ssx3_player_script_sound_stop_all(struct ssx3_player_script *,struct ssx3_native_sound_context *,unsigned *cursor,int *pending_error);
int ssx3_player_script_retire_sound_continue(struct ssx3_player_script *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_script_retire_scope_continue(struct ssx3_player_script *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_script_close_continue(struct ssx3_player_script *,struct ssx3_sound_cancel_outcome *);
#endif
