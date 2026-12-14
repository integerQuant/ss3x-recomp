#ifndef SSX3_NATIVE_GAMEPLAY_COURSE_H
#define SSX3_NATIVE_GAMEPLAY_COURSE_H
#include "player/effects/effect_course.h"
#include "gameplay/course/course_requests.h"
#include "physics/routes/ai_paths.h"
#include "player/state/reset.h"
#include "rendering/effects/effect_assets.h"
struct ssx3_native_gameplay_state;
struct ssx3_gameplay_world;
/* The actual DFED0/DF9C0 child published at GameModule+78. */
struct ssx3_gameplay_course_owner {
 struct ssx3_player_effect_course mapping;
 struct ssx3_course_requests requests;
 struct ssx3_gameplay_world *world;
 int32_t loading_course,pending_tick,pending_elapsed;
 unsigned loading_phase;
 unsigned return_stage,return_index,return_phase,return_mode_owned;int32_t return_action;int return_error;
};
int ssx3_native_gameplay_current_course(struct ssx3_native_gameplay_state *,int32_t *course);
int ssx3_native_gameplay_return_from_challenge(struct ssx3_native_gameplay_state *,int32_t);
struct ssx3_sound_cancel_outcome;
int ssx3_native_gameplay_return_from_challenge_abort_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_gameplay_return_from_challenge_abort(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_open_course(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_course(struct ssx3_native_gameplay_state *);
/* CC50A/CC554/CC563/CC56B: use the actual kind0 course and Source load mode. */
int ssx3_native_gameplay_begin_course_load(struct ssx3_native_gameplay_state *);
/* CC576..CC5C0: a real queue/World iteration, using the two actual counters.
 * Returns ready only at Source DFB10; no enclosing CC990 phase is completed. */
int ssx3_native_gameplay_step_course_load(struct ssx3_native_gameplay_state *,int *ready);
/* E01A0/E02C0 with the actual current kind0 course and supplied Source arguments. */
int ssx3_native_gameplay_request_course(struct ssx3_native_gameplay_state *,int activate,int transition);
/* Course-owned parts of D5C6E/D5FC8; caller owns the transition object
 * and its surrounding effects and must resume a failed call with same input. */
int ssx3_native_gameplay_preload_transition_course(struct ssx3_native_gameplay_state *,unsigned course);
int ssx3_native_gameplay_activate_transition_course(struct ssx3_native_gameplay_state *);
struct ssx3_native_file_channel;struct ssx3_native_file_provider;
struct ssx3_native_sound_process;struct ssx3_native_script_runtime;
struct ssx3_gameplay_cached_object;
struct ssx3_gameplay_cc990_roster;
struct ssx3_native_execution_task;struct ssx3_native_execution_manager;
/* 2052E0 owner at GameModule +A4; provider is published by CC43C. */
struct ssx3_gameplay_course_archive {struct ssx3_native_file_provider *provider;};
struct ssx3_gameplay_cc370 {
 struct ssx3_native_gameplay_state *game;
 struct ssx3_native_file_channel *files;struct ssx3_native_file_provider *archive;
 struct ssx3_native_file_provider **archive_ref;
 struct ssx3_native_sound_process *sound;struct ssx3_native_script_runtime *scripts;
 struct ssx3_gameplay_cached_object **const *players;size_t player_count;
 struct ssx3_player_track_identifiers ids;
 char name[64],path[72];int32_t course,frequency;
 int error,cleanup_error;unsigned stage,closing,markers_borrowed,sound_borrowed;
 struct ssx3_gameplay_cc990_roster *roster;
};
/* World, Sound, Script, player-cache slots and the designated file actor
 * remain live through close. Alternate Source map selection is unsupported. */
int ssx3_gameplay_cc370_begin(struct ssx3_gameplay_cc370 *,struct ssx3_native_gameplay_state *,
 struct ssx3_native_sound_process *,struct ssx3_native_script_runtime *,
 struct ssx3_gameplay_cached_object **const *,size_t);
int ssx3_gameplay_cc370_step(struct ssx3_gameplay_cc370 *,int *ready);
struct ssx3_grid_retirement_outcome;
int ssx3_gameplay_cc370_close_continue(struct ssx3_gameplay_cc370 *,struct ssx3_grid_retirement_outcome *);
int ssx3_gameplay_cc370_close(struct ssx3_gameplay_cc370 *);
/* CC990 prefix: the process Source owner admits the fresh lifetime, then
 * the bound execution task runs construction. Source retires after its real
 * join. All supplied owners remain live; no active frame is admitted. */
struct ssx3_scene_setting_world;struct ssx3_render_world;
struct ssx3_grid_property_caches;
struct ssx3_gameplay_cc990_prefix {
 struct ssx3_native_gameplay_state *game;
 struct ssx3_gameplay_world *world_storage;
 struct ssx3_scene_setting_world *settings;
 struct ssx3_native_sound_process *sound;
 struct ssx3_native_script_runtime *scripts;
 struct ssx3_gameplay_cc370 course;
 struct ssx3_grid_property_caches *deferred_property_caches;
 unsigned deferred_sound_world;
 /* Bound on Source before submission; the execution manager owns this task. */
 struct ssx3_native_execution_task *worker_task;
 struct ssx3_native_execution_manager *worker_manager;
 uint32_t counts[3],sizes[3];
 /* Actual process .data borrows, installed by production admission and
  * read by 1A3F30 after XDB load. Component callers keep their input copy. */
 const uint32_t *live_pool_counts,*live_pool_sizes;
 unsigned stage,close_stage,early_stage,closing,world_owned,palette_owned,registry_merging,bucket_retirement_stage,surface_retire_cursor,borrowers_retired;
 int error,cleanup_error;
};
int ssx3_gameplay_cc990_prefix_begin(struct ssx3_gameplay_cc990_prefix *,
 struct ssx3_native_gameplay_state *,struct ssx3_gameplay_world *,struct ssx3_scene_setting_world *,
 struct ssx3_native_sound_process *,struct ssx3_native_script_runtime *,const uint32_t[3],const uint32_t[3]);
/* Source binds the actual task before submission. It and the execution manager
 * remain live until completion and Source-side close. */
int ssx3_gameplay_cc990_prefix_bind_worker(struct ssx3_gameplay_cc990_prefix *,struct ssx3_native_execution_task *);
/* Source joins only a real completed CC370; errors and partial work close instead. */
int ssx3_gameplay_cc990_prefix_join_worker(struct ssx3_gameplay_cc990_prefix *);
/* Construction ownership only; this does not authorize active frames. */
int ssx3_gameplay_prefix_is_worker(const struct ssx3_native_gameplay_state *);
/* ready is the actual CC370 return; no subsequent CC990 phases are implied. */
int ssx3_gameplay_cc990_prefix_step(struct ssx3_gameplay_cc990_prefix *,int *ready);
/* After the real loader/active-frame workers join, source-order retirement.
 * Completed operations remain committed; EBUSY/EAGAIN retain the cursor. */
int ssx3_gameplay_cc990_prefix_close_continue(struct ssx3_gameplay_cc990_prefix *,struct ssx3_grid_retirement_outcome *);
int ssx3_gameplay_cc990_prefix_close(struct ssx3_gameplay_cc990_prefix *);
struct ssx3_player_lifecycle_inputs;struct ssx3_native_game_action_owner;
struct ssx3_animation_runtime;
struct ssx3_gameplay_cc990_roster {
 struct ssx3_gameplay_cc370 *course;
 struct ssx3_native_gameplay_state *game;
 const struct ssx3_player_lifecycle_inputs *parents;
 struct ssx3_native_game_action_owner *actions;
 struct ssx3_animation_runtime *animation;
 struct ssx3_player_reset_services reset;
 struct ssx3_renderer *renderer;
 struct ssx3_native_file_channel *files;
 const int *priority;
 struct ssx3_effect_assets_outcome effects;
 int error,cleanup_error;unsigned stage,closing,effects_owned,children_retired,initial_phase_started,mode_start_owned,rebuild_pending;
 uint8_t playback; /* Actual CCD7D stack-byte capture; not338D38 Replay mode. */
 const void *playback_bytes;size_t playback_size;
 int32_t playback_humans,playback_participants[2];unsigned playback_stream_held;
};
int ssx3_gameplay_cc990_roster_begin(struct ssx3_gameplay_cc990_roster *,
 struct ssx3_gameplay_cc370 *,const struct ssx3_player_reset_services *,
 const struct ssx3_player_lifecycle_inputs *,struct ssx3_native_game_action_owner *,
 struct ssx3_animation_runtime *,const int *priority);
int ssx3_gameplay_cc990_roster_step(struct ssx3_gameplay_cc990_roster *,int *ready);
int ssx3_gameplay_cc990_roster_retire_children(struct ssx3_gameplay_cc990_roster *);
int ssx3_gameplay_cc990_roster_release_effects(struct ssx3_gameplay_cc990_roster *);
int ssx3_gameplay_cc990_roster_retire_effects(struct ssx3_gameplay_cc990_roster *);
/* Bounded CCCB4 FX owner for a fresh GameModule, without roster children. */
int ssx3_gameplay_cc990_effects_open(struct ssx3_gameplay_cc990_roster *,struct ssx3_native_gameplay_state *,struct ssx3_renderer *,struct ssx3_native_file_channel *,const int *priority);
/* CCF75..CD20C component, directly on the admitted full roster/menu. */
struct ssx3_native_sound_context;struct ssx3_native_script_observer_registry;
struct ssx3_gameplay_hud_ui;
enum { SSX3_POST_MENU_CHILDREN_RETIRED=5 };
struct ssx3_gameplay_post_menu {
 struct ssx3_native_gameplay_state *game;
 struct ssx3_gameplay_cc990_roster *roster;
 struct ssx3_native_sound_context *sound;
 struct ssx3_native_script_observer_registry *observers;
 struct ssx3_gameplay_hud_ui *ui_owner;
 struct ssx3_final_ai_wrapper *final_ai;
 struct ssx3_final_visual_wrapper *final_visual;
 struct ssx3_final_stats_wrapper *final_stats;
 int error,cleanup_error;unsigned stage,closing,sound_started,retire_stage,initial_phase_stage,script_archive_retire,sound_retire_stage;
};
int ssx3_gameplay_post_menu_begin(struct ssx3_gameplay_post_menu *,struct ssx3_gameplay_cc990_roster *,
 struct ssx3_native_sound_context *,struct ssx3_native_script_observer_registry *);
/* ready marks CD2CE constructor return; active effect frames remain unsupported. */
int ssx3_gameplay_post_menu_step(struct ssx3_gameplay_post_menu *,int *ready);
/* CD1DD-CD20C, after the caller publishes the live GameModule. */
int ssx3_gameplay_post_menu_initial_phase(struct ssx3_gameplay_post_menu *,int *ready);
/* First call retires UI, menu and bucket children; call again after CC370 World close
 * to retire Sound and Script course resources. The owner remains linked between these calls. */
/* CC68F UI/phase component; Source continues with early World children. */
int ssx3_gameplay_post_menu_retire_ui(struct ssx3_gameplay_post_menu *);
int ssx3_gameplay_post_menu_retire_continue(struct ssx3_gameplay_post_menu *,struct ssx3_grid_retirement_outcome *);
int ssx3_gameplay_post_menu_retire(struct ssx3_gameplay_post_menu *);
struct ssx3_sound_cancel_outcome;
int ssx3_native_gameplay_preload_transition_course_abort_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
#endif
