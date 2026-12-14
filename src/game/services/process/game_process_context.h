#ifndef SSX3_NATIVE_GAME_PROCESS_CONTEXT_H
#define SSX3_NATIVE_GAME_PROCESS_CONTEXT_H
#include "audio/process/sound_cancel_outcome.h"
#include "grid/actors/actor_counters.h"
#include "scene/settings/setting_world.h"
#include "grid/motion/path.h"
#include "grid/avalanche/owner.h"
#include "physics/routes/ai_paths.h"
#include "grid/effects/surface_effect.h"
#include "physics/rails/coefficients.h"
#include "services/modes/game_mode.h"
#include "rendering/effects/game_effect_buckets.h"
#include "gameplay/session/final_managers.h"
#include "services/numeric/game_random.h"
#include "physics/world/surface_properties.h"
#include "grid/world/course_progress.h"
#include "player/state/process.h"
#include "gameplay/views/process.h"
#include "gameplay/states/transition_manager.h"
#include "gameplay/awards/results.h"
#include "gameplay/hud/notice.h"
#include <pthread.h>

struct ssx3_relationship_service;
struct ssx3_grid_effect_groups;
struct ssx3_native_script_runtime;
struct ssx3_native_first_state_process;
struct ssx3_native_game_process_input;
struct ssx3_native_process_startup;
struct ssx3_process_callbacks;
struct ssx3_native_gameplay_state;
struct ssx3_native_game_state;
struct ssx3_native_system_manager;
struct ssx3_map_textures;
struct ssx3_map_texture_catalog;
struct ssx3_native_file_channel;
struct ssx3_renderer;
struct ssx3_system_preferences;
struct ssx3_system_calendar_service;
struct ssx3_native_system_preferences_owner;

/* Native identity of the process published by E1BA0 and read by FD3A0.
 * Existing frontend, engine/input and startup owners are real parts of this
 * process and outlive the publication and every joined task borrowing it.
 * This composes their native ownership; it is not an Xbox object layout.
 * +74 is the CB9D0 gameplay STATE, distinct from the renderer's world. */
struct ssx3_message_center_family {uint32_t kind,first,count,style,expandable;};
struct ssx3_message_center_item {uint32_t identifier,family,kind,field_c,field_10,field_14;};
struct ssx3_message_center_data {struct ssx3_ui_context *pda,*context;int operation_error;uint8_t operation_stage,stack_owned,abort_active;struct ssx3_sound_cancel_outcome retirement;struct ssx3_message_center_family families[61];struct ssx3_message_center_item items[256];uint32_t last_tick;uint8_t initialized,visible,expanded;};
struct ssx3_native_movie;
struct ssx3_movie_overlay {struct ssx3_native_movie *movie;uint32_t pause_depth;uint8_t active,redraw;unsigned start_stage,close_stage,abort_stage,retiring,low_pause_admitted,start_pending;int32_t frame_depth;int operation_error,cleanup_error;};
struct ssx3_native_game_process_context {
 uint8_t finishov_platinum;
 struct ssx3_movie_overlay movie_overlay;
 struct ssx3_native_script_runtime *script_runtime; /* E22A7 publication. */
 pthread_mutex_t script_lock;
 unsigned script_retiring;
 struct ssx3_native_first_state_process *frontend;
 struct ssx3_native_game_process_input *engine;
 struct ssx3_native_process_startup *startup;
 struct ssx3_process_callbacks *callbacks;
 /* Process globals 36C034/44/48 and per-world layer backing share this
  * stable native owner; world layers retire without resetting globals. */
 struct ssx3_scene_setting_world scene_settings;
 uint32_t grid_pool_counts[3],grid_pool_sizes[3];
 /* Actual native production allocation; survives Source process+74 clear
  * through the last Script/Sound/service loan and final module consumption. */
 int32_t message_center_request;
 struct ssx3_message_center_data message_center;
 struct ssx3_native_game_state *module_owner;
 struct ssx3_native_gameplay_state *gameplay;
 struct ssx3_native_gameplay_state *published_game_module; /* CD1C1 / 33A624 */
 struct ssx3_surface_effect_tuning surface_effect_tuning;
 struct ssx3_player_rail_process rail; /* 224A80 process basis */
 float icon_scale_300300; /* mutable original .data */
 uint32_t attachment_count_37de30,emitter_count_37de34,icon_count_37de3c; /* actual process BSS counters */
 /* Original process-lifetime37DD2C owner; GameModule opens/closes its
  * actual bucket backing, before renderer and process retirement. */
 struct ssx3_game_effect_buckets effect_buckets;
 struct ssx3_final_effect_process final_effects;
 struct ssx3_grid_hidden_paths *hidden_paths; /* lazy 37DD3C */
 struct ssx3_grid_effect_groups *effect_groups;
 struct ssx3_grid_actor_counters actor_counters;
 /* Independent process-lifetime202C70 stream (original37E174). Gameplay
  * response and replay consume this owner, never the renderer's202C60 stream. */
 struct ssx3_game_random gameplay_random;
 uint32_t track_child_count_37de38;
 /* Native process data copied by the real SurfPropCache constructor. */
 struct ssx3_surface_properties_tuning surface_tuning;
 /* Scene-slot geometry stays owned by the real world resource collection. */
 struct ssx3_course_progress course_progress;
 struct ssx3_ai_paths ai_paths; /* EB920 process singleton. */
 struct ssx3_avalanche_owner avalanche; /* 223670 process-lifetime pool and 344758 state. */
 /* Process BSS 343324/343328: 10D590 publishes the current/previous state. */
 int32_t gameplay_sound_active,gameplay_sound_previous;
 float replay_grab_seconds; /*2FE25C, mutable ECC50 threshold. */
 struct ssx3_player_process player;
 struct ssx3_hud_notice_process hud; /* 222450 and course HUD process owners. */
 struct ssx3_rider_award_results rider_awards; /*5A2D0/334ED8. */
 uint32_t rider_award_next_threshold; /*339334,52EC0/53D30. */
 int32_t rider_award_collectible_next[3],rider_award_challenge_next[3]; /*339338..34C,52EC0. */
 struct ssx3_relationship_service *relationship_service; /*33509C, lazy 4BE80*/
 struct ssx3_game_view_process camera;
 struct ssx3_transition_shape_pool transition_shapes;
 struct ssx3_native_system_manager *system_manager;
 struct ssx3_native_system_preferences_owner *system_preferences;
 struct ssx3_game_mode_process game_mode;
 struct ssx3_map_textures *map_textures,*constructing_map_textures;
 struct ssx3_native_system_manager *constructing_system_manager;
 unsigned system_manager_borrowers,system_manager_constructing;
 unsigned stream_clock_borrowers; /* grid stream retains the actual loop clock */
 /* Original zero-filled process BSS378C3C; debug registration does not write. */
 /* .data defaults 1. Debug controls bind these actual process values. */
 int32_t debug_enable_30a5c4,debug_enable_30a5ec,debug_enable_30a674;
 int32_t sky_draw_disabled;
 unsigned bound,published,state_slots_initialized;
};
void ssx3_native_game_process_context_reset_overlay_request(struct ssx3_native_game_process_context *);
/*2058F7 / E0990+14: the actual loop's live signed update frequency. */
int ssx3_native_game_process_frequency(const struct ssx3_native_game_process_context *,int32_t *);
/*12B760 /2058FE: the SAME loop's live interval, not a derived frequency. */
int ssx3_native_game_process_step(const struct ssx3_native_game_process_context *,float *);

/* Wire fresh native parts after their own construction. Zero-init the
 * context; this neither publishes it nor claims complete E0990/E1BA0 work. */
int ssx3_native_game_process_context_bind(struct ssx3_native_game_process_context *,
 struct ssx3_native_first_state_process *,struct ssx3_native_game_process_input *,
 struct ssx3_native_process_startup *,struct ssx3_process_callbacks *);
/* Actual E1BA7 store, before the configuration/replay/renderer constructors.
 * The unfinished outer native startup caller must invoke this at that point;
 * calling it alone never completes startup or starts a state. */
int ssx3_native_game_process_context_publish(struct ssx3_native_game_process_context *);
/* Actual E1C62..68 stores, after the four control owners were prepared and
 * before arguments/images. The frontend owner already owns +6C/+70; do not
 * duplicate their publications in a separate audio or process mirror. */
int ssx3_native_game_process_context_initialize_states(struct ssx3_native_game_process_context *);
/* FD3A0. Source-only borrowed identity, with ordinary native fields. Workers
 * obtain live game operations through their actual Source rendezvous. */
struct ssx3_native_game_process_context *ssx3_native_game_process_current(void);
/* 4BE80: actual lazily owned relationship service, shared by its callers. */
int ssx3_native_game_process_relationship_get(struct ssx3_native_game_process_context *);
/* Actual E215D clear after final configuration-manager destruction. All
 * state methods/tasks/borrowers must already be joined; this does not clean
 * up those owners or replace the original process shutdown operations. */
int ssx3_native_game_process_context_unpublish(struct ssx3_native_game_process_context *);
/* Retire native part links after startup/engine/state cleanup, before their
 * storage or callback owner is destroyed. Leaves fresh context storage for
 * a later real construction; it performs no substitute process cleanup. */
int ssx3_native_game_process_context_release(struct ssx3_native_game_process_context *);
/* E22A7/E202D and the synchronous 119ED0 reader share one process owner. */
int ssx3_native_game_process_script_publish(struct ssx3_native_game_process_context *,struct ssx3_native_script_runtime *);
int ssx3_native_game_process_script_begin_retire(struct ssx3_native_game_process_context *,struct ssx3_native_script_runtime *);
int ssx3_native_game_process_script_unpublish(struct ssx3_native_game_process_context *,struct ssx3_native_script_runtime *);
int ssx3_native_game_process_script_phase(struct ssx3_native_game_process_context *,int32_t *);

/* E1BAD/E1BC0: called after actual process publication. */
int ssx3_native_game_process_open_system(struct ssx3_native_game_process_context *,const struct ssx3_system_preferences *,const struct ssx3_system_calendar_service *);
int ssx3_native_game_process_open_system_preferences(struct ssx3_native_game_process_context *,struct ssx3_native_system_preferences_owner *);
/* Actual E1E0C owner and E212C retirement; only constructor/common reset and
 * destruction are converted, selected mode operations remain unavailable. */
int ssx3_native_game_process_open_game_modes(struct ssx3_native_game_process_context *);
int ssx3_native_game_process_close_game_modes(struct ssx3_native_game_process_context *);
/* Actual E1E23..E1E42 and E213D operations; no replacement game entry. */
int ssx3_native_game_process_open_map_textures(struct ssx3_native_game_process_context *,
 struct ssx3_native_file_channel *,struct ssx3_renderer *,const struct ssx3_map_texture_catalog *,const int32_t *);
int ssx3_native_game_process_close_map_textures(struct ssx3_native_game_process_context *);
int ssx3_native_game_process_close_system(struct ssx3_native_game_process_context *);
#endif
