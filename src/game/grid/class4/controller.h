#ifndef SSX3_NATIVE_GRID_CLASS4_CONTROLLER_H
#define SSX3_NATIVE_GRID_CLASS4_CONTROLLER_H
#include <stdint.h>
#include <stddef.h>
#include "scene/spatial/spatial_query.h"
#include "grid/motion/controller_path.h"
struct ssx3_grid_dynamic_object_pool;struct ssx3_scene_spatial_owner;
struct ssx3_grid_class4_actor;struct ssx3_grid_class14_actor;struct ssx3_grid_class0_actor;struct ssx3_grid_actor;struct ssx3_grid_object;struct ssx3_render_world;struct ssx3_native_game_process_context;
float ssx3_grid_object_extent(const struct ssx3_grid_object *);
/* Concrete native identity for the Source controller subclasses. The type-2
 * controller owns Source +34, modified by 1E7BB0 / 1E7BC0. Remaining
 * resource and motion state belongs to its actual controller constructor. */
enum ssx3_grid_class4_controller_kind {SSX3_GRID_CLASS4_CONTROLLER_FIXED=0,SSX3_GRID_CLASS4_CONTROLLER_FOLLOW=1,SSX3_GRID_CLASS4_CONTROLLER_TYPE2=2,SSX3_GRID_CLASS4_CONTROLLER_PATH1=3,SSX3_GRID_CLASS4_CONTROLLER_CUSTOM=4,SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT=5,SSX3_GRID_CLASS4_CONTROLLER_ROLLER=6};
struct ssx3_grid_class4_controller_record {
 float point[4],tangent[4],extra[4];
 struct ssx3_grid_draw_history *draw_history;
 float draw_distance;
 struct ssx3_scene_spatial_box box; /* Source 0x60-stride record +30 */
 float tangent_x_squared,tangent_y_squared; /* +50/+54 */
};
struct ssx3_grid_roller_controller;
struct ssx3_grid_class4_controller {
 struct ssx3_grid_roller_controller *roller;
 enum ssx3_grid_class4_controller_kind kind;
 uint32_t activation_count;
 struct ssx3_grid_class4_controller_record *records;
 struct ssx3_grid_object **objects;
 size_t object_count;unsigned pose_dirty;
 struct ssx3_grid_class4_actor *actor;
 struct ssx3_grid_class14_actor *class14;
 struct ssx3_grid_class0_actor *class0;
 struct ssx3_grid_dynamic_object_pool *pool;struct ssx3_scene_spatial_owner *scene;
 float (*part_matrices)[16];size_t part_count;float offset[4];unsigned enabled;
 struct ssx3_grid_controller_path path;
 uint32_t source_path_selector;unsigned source_path_selector_valid;
 const struct ssx3_render_world *render;
 const struct ssx3_native_game_process_context *process;
 float distance,speed,roll,extent;int32_t orientation_mode;
 float fixed_matrix[16],fixed_position[4];
 struct ssx3_grid_object *follow_object;int32_t follow_part;
 struct ssx3_grid_object *snapshot_object;
 unsigned follow_evaluating,follow_responding;
 int32_t path1_mode;float path1_acceleration,path1_duration;
 unsigned path1_finished;
 int32_t custom_player;float custom_elapsed;unsigned custom_arrived;
 unsigned original_object_detached,retire_pending,retire_error_reported;int retire_operation_error,retire_cleanup_error;
};
struct ssx3_player_step_time;
int ssx3_grid_class4_controller_update_time(struct ssx3_grid_class4_controller *,const struct ssx3_player_step_time *,int *);
int ssx3_grid_class4_controller_update_effects(struct ssx3_grid_class4_controller *,int *);
struct ssx3_replay_frame;struct ssx3_grid_script_actor_services;
int ssx3_grid_controller_position_replay_write(const struct ssx3_grid_class4_controller *,struct ssx3_replay_frame *);
int ssx3_grid_controller_position_replay_restore(struct ssx3_grid_class4_controller **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_actor *,int,struct ssx3_replay_frame *);
int ssx3_grid_controller_snapshot_replay_write(const struct ssx3_grid_class4_controller *,struct ssx3_replay_frame *);
int ssx3_grid_controller_snapshot_replay_restore(struct ssx3_grid_class4_controller **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_actor *,struct ssx3_replay_frame *);
struct ssx3_grid_world;
int ssx3_grid_controller_path1_replay_write(const struct ssx3_grid_class4_controller *,const struct ssx3_grid_world *,struct ssx3_replay_frame *);
int ssx3_grid_controller_path1_replay_restore(struct ssx3_grid_class4_controller **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_actor *,struct ssx3_replay_frame *);
int ssx3_grid_controller_custom_replay_write(const struct ssx3_grid_class4_controller *,struct ssx3_replay_frame *);
int ssx3_grid_controller_custom_replay_restore(struct ssx3_grid_class4_controller **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_actor *,struct ssx3_replay_frame *);
int ssx3_grid_controller_type2_replay_write(const struct ssx3_grid_class4_controller *,const struct ssx3_grid_world *,struct ssx3_replay_frame *);
int ssx3_grid_controller_type2_replay_restore(struct ssx3_grid_class4_controller **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_actor *,struct ssx3_replay_frame *);
struct ssx3_wscript_process;
int ssx3_grid_controller_context_admit(const struct ssx3_wscript_process *,const struct ssx3_grid_class4_controller *);
#endif
