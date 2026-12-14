#ifndef SSX3_NATIVE_GRID_ACTOR_PROCESS_H
#define SSX3_NATIVE_GRID_ACTOR_PROCESS_H
#include "grid/actors/actor_change_queue.h"
#include <stdint.h>
#include "audio/process/sound_cancel_outcome.h"
struct ssx3_game_effect_buckets;struct ssx3_grid_actor_counters;
struct ssx3_grid_actor_cursor;struct ssx3_scene_spatial_lifetime;
struct ssx3_grid_actor;struct ssx3_native_actor;struct ssx3_grid_world;struct ssx3_scene_spatial_owner;
struct ssx3_player_rail_process;struct ssx3_render_world;struct ssx3_renderer;struct ssx3_patch_source_world;
/* Source 37DD2C has nine buckets, each with an active and deferred list.
 * The two identifiers are the shared 37DCC8/37DCCC counters, not caches. */
struct ssx3_grid_actor_list {struct ssx3_grid_actor *first,*last;};
struct ssx3_grid_actor_bucket {
 struct ssx3_grid_actor_list active,pending;
 /* Native cleanup can wait for actual spatial loans after Source has already
  * selected the replacement. This owns the displaced actor until it retires. */
 struct ssx3_grid_actor *retiring,*merge_next;
 struct ssx3_grid_actor_cursor *cursors;const void *merge_owner,*retirement_owner;
 unsigned deferred,merge_active,merge_running,retirement_kind,retirement_category,retirement_running,retirement_waiting;
 int retirement_error,retirement_operation_error,retirement_cleanup_error,merge_operation_error,merge_cleanup_error;
};
struct ssx3_grid_actor_process {
 struct ssx3_grid_actor_bucket buckets[9];
 struct ssx3_game_effect_buckets *registry;
 struct ssx3_grid_actor_counters *source_counters;
 uint32_t next_id,next_class6_id,class_count[23];
 unsigned danger_frame_borrowers,retirement_owned_active,retirement_owned_waiting,retirement_owned_running;
 unsigned physics_rate,physics_running,physics_aborting,physics_abort_running,physics_abort_done;
 int physics_error,physics_abort_cleanup_error;uint64_t physics_completed;
 unsigned physics_stage;size_t physics_advanced,physics_resolved,physics_failed_index;
 struct ssx3_grid_timing_writer *timing_writer;
 const void *physics_owner;struct ssx3_native_actor *source_actor;
 struct ssx3_grid_world *source_world;const struct ssx3_player_rail_process *source_rail;
 int retirement_owned_error,retirement_owned_operation_error,retirement_owned_cleanup_error;
 struct ssx3_grid_actor_change_queue *changes; /* borrowed real GameModule owner */
};
/* CCaa6/CCab2: the real module constructs nine buckets then marks bucket1
 * deferred. Process storage and the separately owned queue outlive actors. */
int ssx3_grid_actor_process_initialize(struct ssx3_grid_actor_process *,struct ssx3_grid_actor_change_queue *);
struct ssx3_player_step_time;
struct ssx3_grid_class4_controller *ssx3_grid_actor_physics_controller(const struct ssx3_grid_actor *);
int ssx3_grid_actor_physics_world_admit(const struct ssx3_grid_actor_process *);
int ssx3_grid_actor_physics_clean_actor(const struct ssx3_grid_actor *);
int ssx3_grid_actor_physics_legacy_admit(struct ssx3_grid_actor_process *,const void *);
int ssx3_grid_actor_physics_begin(struct ssx3_grid_actor_process *,const void *,unsigned);
int ssx3_grid_actor_physics_end_admit(struct ssx3_grid_actor_process *,const void *);
int ssx3_grid_actor_physics_end(struct ssx3_grid_actor_process *,const void *,int *);
int ssx3_grid_actor_physics_abort_continue(struct ssx3_grid_actor_process *,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_grid_actor_physics_step(struct ssx3_grid_actor_process *,const void *,struct ssx3_grid_world *,struct ssx3_scene_spatial_owner *,const struct ssx3_player_rail_process *,const struct ssx3_render_world *,const struct ssx3_player_step_time *,int *);
struct ssx3_game_effect_node;
int ssx3_grid_actor_registry_admit(const struct ssx3_game_effect_node *);
int ssx3_grid_actor_registry_acquire(struct ssx3_game_effect_node *,struct ssx3_scene_spatial_lifetime **);
int ssx3_grid_actor_process_bind_counters(struct ssx3_grid_actor_process *,struct ssx3_grid_actor_counters *);
int ssx3_grid_actor_process_bind_registry(struct ssx3_grid_actor_process *,struct ssx3_game_effect_buckets *);
int ssx3_grid_actor_process_close(struct ssx3_grid_actor_process *);
int ssx3_grid_actor_process_construct(struct ssx3_grid_actor_process *,struct ssx3_grid_actor *,unsigned bucket,unsigned source_class);
int ssx3_grid_actor_process_restore(struct ssx3_grid_actor_process *,struct ssx3_grid_actor *,unsigned bucket,unsigned source_class,uint32_t source_id);
void ssx3_grid_actor_process_detach(struct ssx3_grid_actor *);
/* Caller brackets actual actor traversal with Source's deferred flag and then
 * flushes; replacement destroys the real superseded actor owner. */
int ssx3_grid_actor_process_defer(struct ssx3_grid_actor_process *,unsigned bucket);
int ssx3_grid_actor_process_flush_outcome(struct ssx3_grid_actor_process *,unsigned,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_grid_actor_process_flush_continue(struct ssx3_grid_actor_process *,unsigned,const void *,int *);
int ssx3_grid_actor_process_flush_handoff(struct ssx3_grid_actor_process *,unsigned,const void *);
int ssx3_grid_actor_process_flush(struct ssx3_grid_actor_process *,unsigned bucket);
/* 1D4380 saves the next active actor before invoking its real +4 update. */
/* CAA30/1D4480: after pending flush, retire actors whose source object+78
 * category matches; real query loans may keep the detached owner alive. */
int ssx3_grid_actor_retire(struct ssx3_grid_actor *);
int ssx3_grid_actor_retire_continue(struct ssx3_grid_actor *,int *);
/* A suspended merge retains its snapshotted next actor through resumption. */
int ssx3_grid_actor_retire_admit(const struct ssx3_grid_actor *);
int ssx3_grid_actor_process_retire_category_continue(struct ssx3_grid_actor_process *,unsigned,unsigned,struct ssx3_sound_cancel_outcome *);
int ssx3_grid_actor_process_retire_all_continue(struct ssx3_grid_actor_process *,unsigned,struct ssx3_sound_cancel_outcome *);
int ssx3_grid_actor_process_retire_all_owned_continue(struct ssx3_grid_actor_process *,unsigned,const void *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_grid_actor_process_retire_category(struct ssx3_grid_actor_process *,unsigned bucket,unsigned category);
int ssx3_grid_actor_process_retire_all(struct ssx3_grid_actor_process *,unsigned bucket);
int ssx3_grid_actor_process_retirement_pending(const struct ssx3_grid_actor_process *,unsigned,int);
int ssx3_grid_actor_process_retired(const struct ssx3_grid_actor_process *,unsigned);
int ssx3_grid_actor_process_retire_owned(struct ssx3_grid_actor_process *);
int ssx3_grid_actor_process_retire_owned_continue(struct ssx3_grid_actor_process *,struct ssx3_sound_cancel_outcome *);
int ssx3_grid_actor_process_retirement_owned_handoff_error(struct ssx3_grid_actor_process *,int *);
int ssx3_grid_actor_process_retirement_owned_pending(const struct ssx3_grid_actor_process *,int);
int ssx3_grid_actor_process_owned_retired(const struct ssx3_grid_actor_process *);
/* 1D43C0: a separate traversal invokes each live actor virtual +8. */
int ssx3_grid_actor_process_update_spatial(struct ssx3_grid_actor_process *,unsigned bucket);
/* 1D4400: +0C traversal obtains the next active actor after the draw. */
int ssx3_grid_actor_process_draw(struct ssx3_grid_actor_process *,unsigned bucket,struct ssx3_renderer *,struct ssx3_patch_source_world *);
int ssx3_grid_actor_process_update(struct ssx3_grid_actor_process *,unsigned bucket,
 struct ssx3_grid_world *,struct ssx3_scene_spatial_owner *,
 const struct ssx3_player_rail_process *,const struct ssx3_render_world *,float frame_delta);
#endif
