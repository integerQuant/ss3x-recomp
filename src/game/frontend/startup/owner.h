#ifndef SSX3_NATIVE_FIRST_STATE_OWNER_H
#define SSX3_NATIVE_FIRST_STATE_OWNER_H
#include "platform/common/directory.h"
#include <stddef.h>
#include "services/process/game_loop.h"
#include "services/game/game_camera.h"
#include "frontend/menus/rules.h"
struct ssx3_bolt_equipment;
#include "frontend/scenes/actor.h"
#include "services/modes/game_state_fade.h"
#include "scene/spatial/lookup.h"
#include "scene/assets/owner.h"
#include "rendering/effects/effect_assets.h"
#include "frontend/ui/textures.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/delegate.h"
#include "frontend/ui/update.h"
#include "frontend/ui/title_context.h"
#include "services/game/game_action_owner.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/fonts.h"
#include "frontend/ui/preferences.h"
/* The process owns one lookup across state construction until 72640 completes
 * its real entry eviction. Other game process owners are intentionally not
 * represented as guest structures. */
struct ssx3_native_first_state;
struct ssx3_game_services_owner;
struct ssx3_animation_runtime;
struct ssx3_scene_light_palette_file;
struct ssx3_renderer_owner;
struct ssx3_dynamic_lights;
struct ssx3_native_game_process_context;
struct ssx3_native_save_manager;
struct ssx3_save_context_base;
struct ssx3_native_save_device;
struct ssx3_host_video_settings;
struct ssx3_native_first_state_process {
 struct ssx3_host_video_settings *video_settings;
 struct ssx3_native_game_process_context *process_context;
 struct ssx3_native_scene_lookup *lookup;
 /* Live process vector 37E018; actual process owner outlives the worker. */
 float *ui_object_initial;
 uint8_t *startup_flag;
 struct ssx3_game_services_owner *services;
 struct ssx3_animation_runtime *animation;
 struct ssx3_scene_light_palette_file *light_palette;
 struct ssx3_native_game_loop *game_loop;
 /* Outer process +6C/+70 have their own actual publication lifetime. */
 struct ssx3_native_first_state *published_frontend;
 struct ssx3_native_game_state *published_next_frontend;
 struct ssx3_native_first_state *constructing_frontend;
 struct ssx3_renderer_owner *renderer_owner;
 /* 339698: borrow published by72E00, cleared only by72E20. The
  * embedding state remains alive until that actual destruction point. */
 struct ssx3_scene_asset_manager *published_scene_manager;
 struct ssx3_native_file_channel *files;
 /* Borrowed configured save capability and title key; the outer process
  * retains both through all save-device and autoload cleanup. */
 ssx3_host_directory save_dir_fd;
 const uint8_t *save_signature_key;
 size_t save_signature_key_bytes;
 struct ssx3_autosave *autosave;
 _Atomic uint64_t autosave_notice;
 unsigned char last_autosave[20];
 struct ssx3_native_save_manager *save_manager;
 struct ssx3_save_context_base *save_context;
 struct ssx3_native_save_device *save_device;
 int save_close_error,save_close_operation_error,save_close_cleanup_error;unsigned save_close_active;
 const int32_t *file_priority;
 struct ssx3_renderer *renderer;
 struct ssx3_native_game_action_owner *actions;
 struct ssx3_native_game_audio *audio;
 /* Borrowed from the live outer process until loading states retire. */
 struct ssx3_native_game_start_services *start_services;
 struct ssx3_ui_locale *locale;
 struct ssx3_ui_fonts *fonts;
 struct ssx3_ui_text_globals *text_globals;
 struct ssx3_ui_preferences menu_preferences;
 uint32_t *movie_requests;
 int32_t *title_transition_delay,*selected_cursor;
 /* Process-lifetime title state; frontend objects borrow these values.
  * The process render world holds the actual fog field and must stay alive
  * without reinitialization through this owner lifetime. Renderer resources
  * may be retired/reopened inside that same world. */
 struct ssx3_render_world *shared_render_world;
 uint8_t shared_state_initialized,startup_flag_storage,profile_reset_pending,special_frontend,multiplayer_mode;
 /* 2F9094: the initial FE delegate request consumes this once. */
 uint8_t autoload_first_use;
 uint8_t save_menu_accept_pending,save_menu_cancel_pending;
 /* Real process settings change bytes3396FC..339700, shared by help,
  * option editors and save-result reset. Original XBE zero-fill backing. */
 uint8_t settings_dirty[5];
 /*339704: the original shared profile-menu mode, retained across contexts. */
 int32_t profile_menu_mode;
 /*342E04: FE input controller recorded by8EE60, later read byCD1C9. */
 int32_t settings_controller;
 struct ssx3_frontend_rules frontend_rules;
 /* Process globals 3396CC..DC, original loader-zero storage. */
 float equipment_camera_inputs[5];
 uint32_t movie_requests_storage,movie_current,frontend_selection,screen_tint_enabled,light_glow_enabled;
 int32_t title_transition_delay_storage,selected_cursor_storage;
};
struct ssx3_fe_save_load;
struct ssx3_fe_equipment;
struct ssx3_fe_rule_select;
struct ssx3_fe_bragging;
struct ssx3_fe_rewards_room;
struct ssx3_fe_gallery;
struct ssx3_fe_event_select;
struct ssx3_fe_character_select;
struct ssx3_fe_character_setup;
struct ssx3_fe_bonus;
struct ssx3_fe_video;
struct ssx3_native_movie;
struct ssx3_autoload_context;
struct ssx3_native_ui_sound_owner;
struct ssx3_native_first_state {
 struct ssx3_native_game_state state;
 struct ssx3_ui_context_owner context_owner;
 struct ssx3_native_game_state_fade fade;
 struct ssx3_gameplay_overlay *overlay;
 uint64_t overlay_row,present_slot;
 uint32_t present_rate;
 struct ssx3_native_game_camera camera;
 struct ssx3_menu_actor actors[2];
 unsigned actors_constructed,ui_constructed,scene_member_constructed,base_close_phase,members_complete;
 struct ssx3_native_movie *movie;
 struct ssx3_autoload_context *autoload_context;
 uint8_t movie_pending;
 uint32_t movie_update_suppressed;
 struct ssx3_native_first_state_process *process;
 struct ssx3_scene_asset_manager scene_assets;
 struct ssx3_effect_assets_outcome *effect_result;
 struct ssx3_ui_textures ui_textures;
 struct ssx3_ui_engine *ui_engine;
 struct ssx3_native_ui_input *ui_input;
 struct ssx3_native_ui_sound_owner *ui_sound;
 unsigned ui_teardown_phase;
 struct ssx3_fe_ui_delegate *fe_delegate;
 struct ssx3_fe_transition_context *fe_transition;
 struct ssx3_fe_ui_context *fe_context;
 struct ssx3_ui_title_context *title_context;
 struct ssx3_fe_main_menu *main_menu;
 struct ssx3_fe_bonus *bonus_context;
 struct ssx3_fe_video *video_context;
 struct ssx3_fe_equipment *equipment_context;
 struct ssx3_fe_rule_select *rule_select_context;
 struct ssx3_fe_bragging *bragging_context;
 struct ssx3_fe_lodge *lodge_context;
 struct ssx3_fe_mountain *mountain_context;
 struct ssx3_fe_peak *peak_context;
 struct ssx3_fe_trophy *trophy_context;
 struct ssx3_fe_lodge_rider *lodge_rider_context;
 struct ssx3_fe_lodge_attributes *lodge_attributes_context;
 struct ssx3_fe_lodge_stats *lodge_stats_context;
 struct ssx3_fe_rewards_room *rewards_room_context;
 struct ssx3_fe_gallery *gallery_context;
 struct ssx3_fe_event_select *event_select_context;
 struct ssx3_fe_character_select *character_select;
 struct ssx3_fe_character_setup *character_setup;
 /* Latest help allocation and any unregistered partial owner; returned-help
  * factories share this state lifetime, not a retiring screen allocation. */
 struct ssx3_fe_help *help_context;
 struct ssx3_fe_save_load *save_load_context;
 struct ssx3_fe_game_options *game_options_context;
 struct ssx3_fe_hud_options *hud_options_context;
 struct ssx3_fe_sound_options *sound_options_context;
 struct ssx3_fe_controller_options *controller_options_context;
 struct ssx3_fe_credits *credits_context;
 struct ssx3_fe_rider_bio *rider_bio_context;
 struct ssx3_fe_rider_uber *rider_uber_context;
 struct ssx3_fe_audio_menu *audio_menu_context,*request_line_context;
 struct ssx3_save_settings_context *save_settings_context;
 struct ssx3_fe_profile_context *profile_context;
 unsigned scene_constructed,effect_constructed,scene_close_group,scene_close_index;
 unsigned worker_phase,unload_phase,start_phase,start_profile,movie_open_phase;
 unsigned worker_animation_admitted,worker_palette_admitted,worker_audio_admitted,worker_host_cancelled;
 int start_error,movie_error,movie_cleanup_error,unload_error;
 const char *movie_path;
};
/*7E470/711D0 real member construction. Failure retains*out for actual
 * remaining-owner cleanup. Full state methods/worker are not yet installed,
 * so the execution loop cannot admit this concrete class. */
int ssx3_native_first_state_construct(struct ssx3_native_first_state **,struct ssx3_native_first_state_process *,int *native_error);
/*71280 ordered member destruction; storage remains caller-owned. */
int ssx3_native_first_state_close_members(struct ssx3_native_first_state *,int *native_error);
struct ssx3_native_game_state_result ssx3_native_first_state_destroy(struct ssx3_native_game_state *);
/* These are real suboperations of the original constructor. They do not
 * construct the missing camera, movie, audio, render or game state methods;
 * the first state is not admitted to the loop until those owners exist. */
int ssx3_native_first_state_storage_open(struct ssx3_native_first_state **,struct ssx3_native_first_state_process *,int *native_error);
/* Original process-global values and their native pointer bindings. Initialize
 * once per process; state allocations borrow them across frontend transitions. */
int ssx3_native_first_state_process_shared_construct(struct ssx3_native_first_state_process *,
 struct ssx3_render_world *);
enum ssx3_native_scene_lookup_status ssx3_native_first_state_scene_construct(struct ssx3_native_first_state *);
/* 80B00 calls 72580 a second time. The actual worker owner must establish
 * that no scene backing is lost at this transfer; that join is still open. */
enum ssx3_native_scene_lookup_status ssx3_native_first_state_scene_reset_worker(struct ssx3_native_first_state *);
/* Source 72640: call only after the preceding real stop/flush operations.
 * A failed entry cleanup retains its position and the process lookup. */
int ssx3_native_first_state_scene_destroy(struct ssx3_native_first_state *);
/* Distinct72E20 destruction after renderer/effect cleanup: unpublish first,
 * then perform72640. Source80D60 stop calls scene_destroy only. */
int ssx3_native_first_state_scene_destruct(struct ssx3_native_first_state *);
/* Worker FEUIInput construction follows 80B00 UI load; FE context start
 * is the later 80160 -> 80A10 actor operation. Partial owners remain here. */
enum ssx3_ui_engine_status ssx3_native_first_state_fe_input_construct(struct ssx3_native_first_state *,const float initial[3]);
enum ssx3_ui_engine_status ssx3_native_first_state_fe_context_start(struct ssx3_native_first_state *,const float initial[3]);
/* Default 80A10 branch: 9C620 then 1AAAB0 registers a primary title context. */
/* 9C620 allocation/constructor without1AAAB0 registration, used by the
 * actual FE back factory. A real partial allocation remains state-owned. */
enum ssx3_ui_engine_status ssx3_native_first_state_title_context_construct(struct ssx3_native_first_state *,const float initial[3],struct ssx3_ui_title_context **out);
enum ssx3_ui_engine_status ssx3_native_first_state_title_context_start(struct ssx3_native_first_state *,const float initial[3]);
/* Separate real 1A78A0 phases: input delegate first; context lists only
 * after LUI, custom/sound and texture owners have reached their source point. */
void ssx3_native_first_state_fe_input_release(struct ssx3_native_first_state *);
int ssx3_native_first_state_fe_contexts_release(struct ssx3_native_first_state *);
/* The actor clears its concrete ownership slot when the real manager
 * destroys a registered context. Unknown concrete contexts are retained. */
int ssx3_native_first_state_destroy_context(struct ssx3_native_first_state *,struct ssx3_ui_context *);
int ssx3_native_first_state_title_context_release(struct ssx3_native_first_state *);
/* Called only on 806D0's 80914 path, after real movie and process-state
 * branches have admitted ordinary FE updating. */
enum ssx3_native_ui_update_status ssx3_native_first_state_update_ui(struct ssx3_native_first_state *,int *native_error);
/* 80CA8 installs the separately allocated real UI input owner; source
 * permits allocation failure and publishes NULL. */
int ssx3_native_first_state_ui_input_install(struct ssx3_native_first_state *);
void ssx3_native_first_state_ui_input_release(struct ssx3_native_first_state *);
int ssx3_native_first_state_ui_sound_install(struct ssx3_native_first_state *,int *native_error);
/* 1A78A0 source-order cleanup; failures retain the exact remaining owners. */
int ssx3_native_first_state_ui_destroy(struct ssx3_native_first_state *,int *native_error);
int ssx3_native_first_state_ui_load(struct ssx3_native_first_state *);
int ssx3_native_first_state_ui_release_lui(struct ssx3_native_first_state *);
int ssx3_native_first_state_ui_release_textures(struct ssx3_native_first_state *);
int ssx3_native_first_state_effect_construct(struct ssx3_native_first_state *);
/* Called only at the actual source 71280 effect-resource destruction point. */
int ssx3_native_first_state_effect_destroy(struct ssx3_native_first_state *,int *native_error);
/* 80160 → 7EB40(0x56), and 80230 → 7E3C0 after UI
 * contexts retire. The process owns the backing across those operations. */
int ssx3_native_first_state_preferences_open(struct ssx3_native_first_state *,int *native_error);
int ssx3_native_first_state_preferences_close(struct ssx3_native_first_state *);
/* The worker calls 75FB0 at 80B68 before loading the FE UI. */
int ssx3_native_first_state_locale_frontend(struct ssx3_native_first_state *,int *native_error);
/* 80D12–80D20 transfers the live process locale owner to UIEngine. */
int ssx3_native_first_state_bind_locale(struct ssx3_native_first_state *);
/* The immediately following 80D20 transfer binds process +0x78 fonts. */
int ssx3_native_first_state_bind_fonts(struct ssx3_native_first_state *);
/* The movie implementation must finish the actual 1707C0 destruction and
 * release its native owner; failure retains it for real cleanup. */
int ssx3_native_movie_close(struct ssx3_native_movie **,int *native_error);
/* 80230 is the ready gate; 80D60 unload follows after it succeeds. */
struct ssx3_native_game_state_result ssx3_native_first_state_ready(struct ssx3_native_game_state *);
struct ssx3_native_game_state_result ssx3_native_first_state_start(struct ssx3_native_game_state *);
/* Actual 806D0 character-owner preparation and pair update. */
int ssx3_native_first_state_refresh_equipment(struct ssx3_native_first_state *,unsigned player,const struct ssx3_bolt_equipment *);
int ssx3_native_first_state_reset_menu_models(struct ssx3_native_first_state *);
int ssx3_native_first_state_update_actors(struct ssx3_native_first_state *);
struct ssx3_native_game_state_result ssx3_native_first_state_update(struct ssx3_native_game_state *);
struct ssx3_native_game_state_result ssx3_native_first_state_draw(struct ssx3_native_game_state *);
/* 80B00 worker and 80D60 Source unload. Both retain partial real owners. */
int ssx3_native_first_state_publish(struct ssx3_native_first_state_process *,int frontend_enabled,int *native_error);
void ssx3_native_first_state_worker(struct ssx3_native_execution_task *);
struct ssx3_native_game_state_result ssx3_native_first_state_unload(struct ssx3_native_game_state *);
/* The real frontend camera and actor draw operation. */
struct ssx3_renderer_process;
int ssx3_native_first_state_present(struct ssx3_native_game_state *,uint64_t *,int *);
int ssx3_native_first_state_draw_actors(struct ssx3_native_first_state *,struct ssx3_renderer_process *);
/* The actual frontend graphics composition: actors, UI and frame execution.
 * The game-state draw caller updates sound immediately after this returns. */
int ssx3_native_first_state_draw_frontend(struct ssx3_native_first_state *,struct ssx3_renderer_process *);
#endif
