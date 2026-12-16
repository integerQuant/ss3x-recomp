#ifndef SSX3_NATIVE_GAME_EFFECT_BUCKETS_H
#define SSX3_NATIVE_GAME_EFFECT_BUCKETS_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_game_effect_node;
struct ssx3_game_effect_cursor;
struct ssx3_grid_actor_process;
struct ssx3_patch_source_world;
struct ssx3_native_gameplay_state;struct ssx3_renderer;struct ssx3_command_banks;struct ssx3_native_view_matrix_stack;
struct ssx3_grid_world;struct ssx3_scene_spatial_owner;struct ssx3_player_rail_process;struct ssx3_render_world;struct ssx3_native_game_process_context;
struct ssx3_game_effect_frame_context {
 struct ssx3_grid_world *world;struct ssx3_scene_spatial_owner *scene;
 const struct ssx3_player_rail_process *rail;const struct ssx3_render_world *render;
 const struct ssx3_native_game_process_context *process;float delta;
};
struct ssx3_game_effect_draw_context {
 const struct ssx3_native_gameplay_state *gameplay;struct ssx3_renderer *renderer;
 struct ssx3_command_banks *banks;struct ssx3_native_view_matrix_stack *view;
 struct ssx3_patch_source_world *world;
 const struct ssx3_native_game_camera *sample_camera;
 const struct ssx3_grid_draw_time *grid_time;
 unsigned extra;
 uint64_t sample_ns;
};
struct ssx3_game_effect_result {int native_error;unsigned char value,consumed;};
/* Native typed subset of the real 1D4540 base object's operations. A real
 * derived destroy unlinks at its base-destruction point. On nonconsumption it
 * retains the allocation; an in-progress destroy remains bucket-owned even
 * after unlinking. For before/replace, consumed records a completed operation
 * and its logical value; it never means either operand was freed. */
struct ssx3_game_effect_ops {
 struct ssx3_game_effect_result (*destroy)(struct ssx3_game_effect_node *);
 struct ssx3_game_effect_result (*before)(struct ssx3_game_effect_node *,const struct ssx3_game_effect_node *);
 struct ssx3_game_effect_result (*replace)(struct ssx3_game_effect_node *,struct ssx3_game_effect_node *);
 int (*draw)(struct ssx3_game_effect_node *,const struct ssx3_game_effect_draw_context *);
 int (*update)(struct ssx3_game_effect_node *,const struct ssx3_game_effect_frame_context *);
 int (*spatial)(struct ssx3_game_effect_node *);
};
struct ssx3_game_effect_node {
 const struct ssx3_game_effect_ops *ops;
 struct ssx3_game_effect_node *previous,*next;
 struct ssx3_game_effect_cursor *cursors;
};
/* One native circular anchor replaces each original head/tail sentinel pair;
 * original forward/reverse iteration and insertion order remain distinct. */
struct ssx3_game_effect_bucket {
 uint32_t flags;
 struct ssx3_game_effect_node active,pending;
};
struct ssx3_game_effect_buckets {
 struct ssx3_game_effect_bucket *buckets;
 struct ssx3_grid_actor_process *actor_owner[9];
 int32_t count;
 struct ssx3_game_effect_node *merging,*merge_next,*merging_against,*retiring;
 int32_t merging_bucket;
 int first_error,retire_operation_error,retire_cleanup_error;
 unsigned opened,merge_active,merge_phase,traversals;
 unsigned char before_value,replace_value;
};
/* Source owns mutation; its loading worker must join before iteration. */
int ssx3_game_effect_buckets_open(struct ssx3_game_effect_buckets *,int32_t);
int ssx3_game_effect_bucket_enable_ordering(struct ssx3_game_effect_buckets *,int32_t);
int ssx3_game_effect_bucket_insert(struct ssx3_game_effect_buckets *,int32_t,struct ssx3_game_effect_node *);
/* 1D4540's actual base object, with CA300/CA310 false predicates and
 * 1D4930 owned destruction. Derived native objects bind their own ops. */
int ssx3_game_effect_node_create(struct ssx3_game_effect_buckets *,int32_t,struct ssx3_game_effect_node **);
/* 1D4240 removes and clears links; 1D4580's base destroy only detaches. */
void ssx3_game_effect_node_detach(struct ssx3_game_effect_node *);
void ssx3_game_effect_node_remove(struct ssx3_game_effect_node *);
struct ssx3_game_effect_node *ssx3_game_effect_bucket_first(struct ssx3_game_effect_buckets *,int32_t);
struct ssx3_game_effect_node *ssx3_game_effect_bucket_last(struct ssx3_game_effect_buckets *,int32_t);
struct ssx3_game_effect_node *ssx3_game_effect_bucket_next(struct ssx3_game_effect_buckets *,int32_t,struct ssx3_game_effect_node *);
struct ssx3_game_effect_node *ssx3_game_effect_bucket_previous(struct ssx3_game_effect_buckets *,int32_t,struct ssx3_game_effect_node *);
int ssx3_game_effect_bucket_update(struct ssx3_game_effect_buckets *,int32_t,const struct ssx3_game_effect_frame_context *);
int ssx3_game_effect_bucket_spatial(struct ssx3_game_effect_buckets *,int32_t);
int ssx3_game_effect_bucket_draw(struct ssx3_game_effect_buckets *,int32_t,const struct ssx3_game_effect_draw_context *);
struct ssx3_sound_cancel_outcome;
int ssx3_game_effect_bucket_merge_continue(struct ssx3_game_effect_buckets *,int32_t,struct ssx3_sound_cancel_outcome *);
int ssx3_game_effect_bucket_merge(struct ssx3_game_effect_buckets *,int32_t);
int ssx3_game_effect_bucket_clear(struct ssx3_game_effect_buckets *,int32_t);
/* Source 1D4B10 clears active lists. Pending ordered objects require the real
 * preceding 1D4840 caller; close never invents those callback effects. */
int ssx3_game_effect_buckets_retire_nodes(struct ssx3_game_effect_buckets *);
int ssx3_game_effect_buckets_close(struct ssx3_game_effect_buckets *);
/* Fatal native load/update unwind, after the actual worker joined. Unlike
 * ordinary source close, it retires admitted pending objects through their
 * genuine destructors, retaining any allocation that cannot yet retire. */
int ssx3_game_effect_buckets_abort(struct ssx3_game_effect_buckets *);
#endif
