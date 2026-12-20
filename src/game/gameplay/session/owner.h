#ifndef SSX3_NATIVE_GAMEPLAY_OWNER_H
#define SSX3_NATIVE_GAMEPLAY_OWNER_H
#include "audio/process/sound_cancel_outcome.h"
#include "gameplay/session/cancel.h"
#include "gameplay/session/schedule.h"
#include "gameplay/course/course_phase.h"
#include "scripts/runtime/script_course.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/fonts.h"
#include "player/spray/game_splash.h"
#include "player/state/reset.h"
#include "player/presentation/shadow.h"
#include "player/manager/transition_pose.h"
#include "physics/control/character_transition_relationship.h"
#include <stdint.h>
struct ssx3_gameplay_cc990_prefix;
struct ssx3_gameplay_post_menu;struct ssx3_gameplay_snowfall;struct ssx3_gameplay_stream_pause;struct ssx3_gameplay_course_archive;
struct ssx3_gameplay_debug_font;struct ssx3_gameplay_menu;struct course_input;struct ssx3_wscript_process;struct ssx3_gameplay_cc990_roster;
struct ssx3_native_sky;struct ssx3_gameplay_course_owner;
struct ssx3_gameplay_fog;struct ssx3_gameplay_lens;
struct ssx3_grid_crowd2d;
struct ssx3_gameplay_actor_registry;struct ssx3_grid_effect_groups;struct ssx3_grid_crowd3d;
struct ssx3_grid_dynamic_object_pool;struct ssx3_surface_effect_manager;
struct ssx3_native_game_process_context;
struct ssx3_player_manager;
struct ssx3_native_replay;
struct ssx3_native_game_view_layout;
struct ssx3_gameplay_world;struct ssx3_grid_occlusion_owner;
struct ssx3_game_splash_views;
struct ssx3_transition_manager;
struct ssx3_render_world;
struct ssx3_grid_property_caches;
struct ssx3_player_world_owner;
struct ssx3_surface_properties_cache;
struct ssx3_native_script_observer_registry;
struct ssx3_native_game_action_owner;
struct ssx3_player_effect_process;
struct ssx3_ui_engine;struct ssx3_ui_context;
struct ssx3_gameplay_viewport_effect;
struct ssx3_native_sound_context;
/* Actual GameModule identity published in process+74. These are the reached
 * native subowners, not Xbox offsets or a second copy of process state. Their
 * constructors publish each field at its real CC990 call point. This storage
 * does not implement or report completion of the sixteen loading phases. */
/* A6800 object allocated at CCC3A, distinct from the HUD UI owner. */
struct ssx3_gameplay_timer {struct ssx3_ui_locale_loan text;uint32_t flags;float elapsed;struct ssx3_ui_font_loan font;};
struct ssx3_native_game_state;
struct ssx3_native_game_state_fade;
struct ssx3_native_gameplay_state {
 struct ssx3_gameplay_cancellations cancellations;
 struct ssx3_gameplay_schedule schedule;
 struct ssx3_native_game_state *module_parent; /* native production allocation */
 /* CA830, actual Source start continuation, only while its owner is live. */
 struct {unsigned stage,canceling;int error;struct ssx3_sound_cancel_outcome cancel;struct ssx3_native_script_runtime *script;
  struct ssx3_native_sound_context *sound;} activation;
 struct {unsigned active,stage,entry_done,exit_only,sound_owned,sound_pending,exit_pending,reset_owned,reset_pending,script_cancel_owned,script_cancel_pending; int error,abort_error,sound_cleanup_error; const void *exit_owner; uint8_t ready; int32_t category,session,stack_depth;
  struct ssx3_native_script_runtime *script;
  struct ssx3_ui_context *hud_child; /* the actual C7E00 child, if published */
  struct ssx3_player_reset_services reset;
  struct ssx3_player_transition_pose pose;
  struct ssx3_character_transition_relationship relationship;} state_two;
 struct {unsigned stage; int error,session,category; struct ssx3_native_sound_context *sound;} state_three;
 struct {unsigned stage,view,view_stage,view_selection_owned,trigger_stage,queue_owned,script_abort_index,script_touched,script_reset_owned,merge_owned,clear_owned,avalanche_owned,sound_owned,input_owned,running;const void *owner;size_t trigger_index;uint32_t tick;int error,abort_error;unsigned pending;struct ssx3_sound_cancel_outcome retirement;struct ssx3_native_sound_context *sound;struct ssx3_native_script_runtime *script;} course_restart;
 struct {unsigned active,entry_stage,update_stage,select_stage,exit_stage,exit_index,view_stage,script_touched,phase_owned,snapshot_bound,script_play_pending,script_cancel_owned,script_cancel_pending;uint32_t view_tick;int error,cleanup_error;struct ssx3_game_view_algorithm *view_created;struct ssx3_native_script_runtime *script;struct ssx3_script_ass1_producer producer;struct ssx3_character_transition_relationship relationship;} state_five;
 struct {unsigned select_stage,entry_stage;int error;struct ssx3_native_sound_context *sound;} state_twelve;
 struct {unsigned active,select_stage,entry_stage,index,result_kind,script_owned,script_pending;int script_error,script_cleanup_error;struct ssx3_native_script_runtime *script;uint8_t ready;} state_seven;
 struct {unsigned active,stage,phase,update_stage,abort_stage,channels_touched,snapshot_bound,exit_owned,pending,update_pending,retire_owned,reset_owned,mode_start_owned;uint32_t ticks;int error,abort_error;struct ssx3_sound_cancel_outcome retirement;int32_t remaining,index;uint8_t special;struct ssx3_native_script_runtime *script;struct ssx3_script_transition_operation transition;struct ssx3_script_transition_advance advance;} state_thirteen;
 struct {unsigned entry_stage,exit_stage,select_stage,script_owned,script_reset_owned,script_pending,ui_registered;int error,abort_error;struct ssx3_sound_cancel_outcome retirement;struct ssx3_ui_context *ui_child;} state_sixteen;
 struct {unsigned active,entry_stage,select_stage,snapshot_bound,mode_start_owned;int error,abort_error;int32_t spawn_index;struct ssx3_transition_shape *shape;} state_fifteen;
 struct {unsigned active,stage,phase,update_stage,select_stage,channels_touched,snapshot_bound;int error,abort_error;int32_t argument,target,fade,select_argument;uint8_t ready,menu_open,preload_started,preload_owned,stack_owned;struct ssx3_ui_context *menu;struct ssx3_native_script_runtime *script;struct ssx3_script_transition_operation queue,transition;} state_fourteen;
 struct {unsigned stage,music_owned,music_pending,cue_owned,startgate_owned,startgate_pending;int error,cleanup_error,session,category;struct ssx3_native_sound_context *sound;} state_three_update;
 unsigned pause_restart_inflight;
 unsigned module_stop_active,module_runtime_unpublished; /* real CC650/CC923 caller */
 unsigned activation_texture_marks; /* CA89E snapshot retained through CC914. */
 struct ssx3_gameplay_cc990_prefix *loading_prefix;
 struct ssx3_gameplay_course_archive *course_archive; /* GameModule +A4 */
 uint8_t field_9c,field_9d;
 struct ssx3_gameplay_stream_pause *stream_pause; /* CCAC1 / GameModule +98 */
 struct ssx3_gameplay_timer *timer; /* actual GameModule +94 */
 struct ssx3_gameplay_course_phase course_phase; /* D4CC0 embedded +14C */
 struct ssx3_native_script_runtime *script_channels; /* CC9F7/CC96D */
 struct ssx3_native_game_process_context *process;
 struct ssx3_native_sky *sky; /* actual +14 */
 struct ssx3_gameplay_fog *fog; /* CC615 / +18 */
 struct ssx3_gameplay_lens *lens; /* CC621 / +1C */
 struct ssx3_gameplay_course_owner *course; /* actual +78 */
 struct ssx3_gameplay_input_gate *input_gate;
 struct ssx3_grid_effect_groups *effect_groups;struct ssx3_grid_crowd3d *crowd3d;struct ssx3_grid_crowd2d *crowd2d;
 struct ssx3_gameplay_actor_registry *actor_registry; /* CCaa6/CC733 process bucket loan. */
 struct course_input *course_input; /* actual GameModule +34, EE1A0 */
 /* 1682E0 / 167D30 queue subowner only; VM/mission constructor excluded. */
 struct ssx3_wscript_process *wscript_queue;
 unsigned wscript_full_constructed; /* 1682E0 process, distinct from queue-only fixture. */
 struct ssx3_gameplay_debug_font *debug_font; /* CCA7E, +24 */
 struct ssx3_gameplay_menu *menu; /* CCEF3, +A0 owner */
 int32_t menu_texture_210;unsigned menu_texture_published;
 struct ssx3_gameplay_post_menu *post_menu; /* CCF75..CD057 continuation */
 struct ssx3_gameplay_snowfall *snowfall; /* actual +74 */
 int32_t field_a8; unsigned field_a8_ready; /* CD04B dword; CC244 increments, D35E4 FILD */
 struct ssx3_gameplay_cc990_roster *roster; /* retained partial CCC84..CCD60 */
 struct ssx3_player_manager *players; /* actual +0C */
  struct ssx3_gameplay_world *world;   /* actual +10 World aggregate */
  struct ssx3_surface_properties_cache *surfaces; /* CC4BC/CC6CD */
 struct ssx3_surface_properties_cache *retired_surfaces; /* retained native Player loans */
 unsigned retirement_quiesced;
  struct ssx3_player_world_owner *player_world; /* +20 Nash, CCA4F allocation, CC4F6/CC70D cache */
 unsigned player_world_early;
 struct ssx3_grid_property_caches *property_caches; /* CC4F3 / GameModule +4C */
 unsigned property_caches_bound;
 struct ssx3_surface_effect_manager *surface_effects; /* CD02C / GameModule +70 */
 struct ssx3_grid_occlusion_owner *occlusion; /* CC AE8, GameModule +8C */
 struct ssx3_grid_dynamic_object_pool *dynamic_objects; /* CCC0B / GameModule +88 */
 struct ssx3_native_replay *replay;   /* actual +28 */
 struct {unsigned stage,view,prior_three;int error;struct ssx3_native_sound_context *sound;struct ssx3_native_script_runtime *script;} simulation_frame;
 struct {unsigned stage,physics_allowed;int error;uint64_t handoff_generation,handoff_end,handoff_row;} update_frame;
 struct {unsigned stage,old_flag,abort_stage;int error,abort_error;struct ssx3_sound_cancel_outcome retirement;struct ssx3_ui_context *retire_context;} ui_frame;
 struct {unsigned stage,pending,retained,aborting;int error;struct ssx3_sound_cancel_outcome retirement;} hud_stop;
 struct {const void *owner;unsigned kind,branch;int32_t argument;int error;} restart_request;
 struct {unsigned stage,view;int error;int32_t tick,elapsed;} stream_frame;
 struct {struct ssx3_ui_context *context,*retire_child;struct ssx3_native_sound_context *sound;unsigned stage,motor_cursor,stack_owned,sound_pending,sound_paused,sound_owned,abort_stage,sound_abort_stage;int32_t stack_depth;int error,sound_error,abort_error;struct ssx3_sound_cancel_outcome cancel,sound_cancel;} pause_frame;
 struct {struct ssx3_native_sound_context *sound;struct ssx3_player_manager *manager;unsigned stage;int error;struct ssx3_sound_cancel_outcome retirement;} message_sound;
 struct ssx3_fe_audio_menu *pause_audio_menu,*pause_request_menu;
 struct ssx3_gameplay_profile *pause_profile;
 struct ssx3_ui_engine *ui; /* actual +48; distinct from the frontend engine. */
 struct ssx3_native_game_view_layout *views; /* actual +84 */
 int production_draw_error;
 struct ssx3_event_history *event_history;
 struct ssx3_start_shadow {
  struct ssx3_game_texture *target;
  struct ssx3_player_shadow capture;
  struct ssx3_start_shadow_key key;
 } start_shadows[6];
 struct {unsigned event_state;uint64_t update_serial;struct ssx3_gameplay_overlay *interval_overlay;uint64_t interval_row,interval_slot;unsigned stage,transition,sound_waits,retire_prepared,retiring,terrain_detail,terrain_detail_valid,antialiasing;float elapsed;struct ssx3_sound_cancel_outcome cancel;} scene_frame;
 int transition_view_draw_failure; /* retained partial D32F0 operation */
 struct ssx3_gameplay_viewport_effect *viewport_effect; /* actual +64, 140550 */
 struct ssx3_transition_manager *transition[2]; /* actual +5C/+60 */
 struct ssx3_game_splash_views splash; /* actual +68/+6C slots, not another manager */
 struct ssx3_player_effect_process *effect_settings; /*148230's process-owned query backing. */
 /* CD18B..CD1BB initializes these only after gameplay HUD registration.
  * The state-4 object is embedded in the actual GameModule lifetime. */
 struct {int32_t current,previous,pending,pending_argument,phase,phase_pending;
  unsigned current_present,previous_present,phase_present,initialized,source_fields_initialized,entry_incomplete,hud_closing;
  unsigned module_snapshot_active,module_snapshot_damaged;
  int32_t state_controller_218; /* CBB89 initializes -1 */
  unsigned state_four_stage,state_six_stage;int32_t state_four_argument;
  int32_t state_four_target,state_five_target,state_five_argument,state_five_phase,state_five_countdown;
  int32_t state_six_target,state_seven_target,state_eight_target,state_nine_target;
  int32_t state_eleven_target,state_twelve_target,state_thirteen_target,state_fourteen_target,state_fifteen_target,state_sixteen_target;
  int32_t state_three_target,state_three_argument; /* CB9D0 / D3E70 */
  int32_t state_two_target,state_two_argument; /* CB9D0 / D42E0 */
  int32_t state_block_214; /* CB9D0, CAC90 */
  int32_t course_state; /* state-11 object +10, written by D5E70 */
  unsigned course_entry_stage,course_profile_index,course_transition_stage;
  unsigned course_caller_stage;int course_caller_error;int32_t course_caller_target;
  unsigned state_one_stage,state_one_script_touched,state_one_cancel_owned,state_one_entry_pending,state_one_exit_owned,state_one_exit_done;struct ssx3_sound_cancel_outcome state_one_entry_retirement;struct ssx3_native_script_runtime *state_one_script; int32_t state_one_index,state_one_remaining,state_one_entry_argument;
  int32_t state_one_mode,state_one_target,state_one_argument; /* D47B0 embedded child */
  uint8_t state_one_wait_gate,state_one_script_flag,state_one_ready; unsigned state_one_update_stage,state_one_retire_call,state_one_preamble,state_one_source_owner,state_one_abort_call,state_one_touched,state_one_abort_stage,state_one_play_pending,state_one_phase_owned,state_one_update_pending,state_one_reset_owned,state_one_retire_owned;int state_one_update_error,state_one_abort_error;struct ssx3_sound_cancel_outcome state_one_update_retirement;
  int32_t course_transition_target; /* native partial DFD50 continuation */} state_service;
 /* Native retry cursor after a real CAA30 operation partially fails. */
 uint32_t category_retirement_category;unsigned category_retirement_stage,category_retirement_kind,section_release_pending;
 struct ssx3_sound_cancel_outcome category_retirement;
 uint8_t *section_release_state; /* owning course continuation, NULL for direct wrapper */
 struct ssx3_replay_restore_scope *replay_restore_scope;
 struct ssx3_native_actor_operation *replay_update_operation,*replay_draw_operation,*replay_frame_operation;
 unsigned replay_restore_active,replay_restore_damaged;
 unsigned player_borrowers,avalanche_borrowers,process_registry_owned,constructed,published;
};
static inline int ssx3_gameplay_pause_transition_retained(const struct ssx3_native_gameplay_state *g)
{
 return g&&(g->state_seven.active||g->state_seven.select_stage||g->state_twelve.sound||g->state_twelve.select_stage||g->state_five.active||g->state_five.select_stage||g->state_five.script||g->state_fourteen.stage||g->state_fourteen.active||g->state_fourteen.select_stage||g->state_fourteen.script||g->state_fourteen.menu||g->state_fourteen.stack_owned||
  g->state_sixteen.entry_stage||g->state_sixteen.exit_stage||g->state_sixteen.select_stage||g->state_sixteen.script_owned||g->state_sixteen.ui_child||
  g->state_fifteen.active||g->state_fifteen.select_stage||g->state_fifteen.entry_stage||g->state_fifteen.mode_start_owned||g->state_fifteen.shape||
  g->state_thirteen.stage||g->state_thirteen.active||g->state_thirteen.script||g->state_thirteen.mode_start_owned||
  g->course_restart.stage||g->course_restart.script||g->course_restart.sound||g->course_restart.queue_owned||
  g->state_service.state_one_script||g->state_service.state_one_cancel_owned||g->state_service.state_one_update_retirement.operation_error||g->state_service.state_one_update_retirement.cleanup_error||g->pause_restart_inflight);
}
/* Script is needed only by the remaining D62A0 continuation stages. */
static inline int ssx3_gameplay_state_one_needs_script(const struct ssx3_native_gameplay_state *g)
{
 unsigned s=g->state_service.state_one_update_stage;int32_t m=g->state_service.state_one_mode;
 if(g->state_service.state_one_abort_call)return 0;
 return g->state_service.state_one_source_owner||(s&&((m==1&&s<=3)||(m==3&&s<=2)));
}
/* CB9D0 initializes the reached subowner slots before CC990 creates them.
 * No alternate startup, loading completion or ready state is selected here. */
int ssx3_native_gameplay_owner_construct(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_owner_publish(struct ssx3_native_gameplay_state *,struct ssx3_native_game_process_context *);
int ssx3_native_gameplay_open_process_registry(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_process_registry(struct ssx3_native_gameplay_state *);
struct ssx3_native_sound_process;
int ssx3_native_gameplay_open_crowd2d_sound(struct ssx3_native_gameplay_state *,struct ssx3_native_sound_process *);
int ssx3_native_gameplay_open_crowd2d(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_crowd2d(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_frame_crowd2d(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_open_crowd3d(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_crowd3d(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_frame_crowd3d(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_open_effect_groups(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_effect_groups(struct ssx3_native_gameplay_state *);
struct ssx3_renderer;
int ssx3_native_gameplay_frame_effect_groups(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_draw_effect_groups(struct ssx3_native_gameplay_state *,struct ssx3_renderer *);
struct ssx3_game_effect_draw_context;
int ssx3_native_gameplay_draw_effect_components(struct ssx3_native_gameplay_state *,const struct ssx3_game_effect_draw_context *);
int ssx3_native_gameplay_open_actor_registry(struct ssx3_native_gameplay_state *);
struct ssx3_wscript_process;
int ssx3_native_gameplay_bind_actor_script(struct ssx3_native_gameplay_state *,struct ssx3_wscript_process *);
int ssx3_native_gameplay_close_actor_registry(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_actor_registry_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_gameplay_retire_effect_actor_category(struct ssx3_native_gameplay_state *,unsigned);
int ssx3_native_gameplay_retire_effect_actor_category_continue(struct ssx3_native_gameplay_state *,unsigned,struct ssx3_sound_cancel_outcome *);
/* CAA10: invalidate the real PlayerManager FocusMan after section readiness. */
int ssx3_native_gameplay_section_loaded(struct ssx3_native_gameplay_state *,uint32_t);
int ssx3_native_gameplay_retire_category(struct ssx3_native_gameplay_state *,uint32_t);
int ssx3_native_gameplay_retire_category_continue(struct ssx3_native_gameplay_state *,uint32_t,struct ssx3_sound_cancel_outcome *);
/* E04CA: after 1A2EE0 accepts the real section-release request. */
int ssx3_native_gameplay_release_section(struct ssx3_native_gameplay_state *,uint32_t,int *);
/* E04E2 stores state7 between accepted section release and CAA30. */
int ssx3_native_gameplay_release_course_section(struct ssx3_native_gameplay_state *,uint32_t,int *,uint8_t *);
int ssx3_native_gameplay_release_course_section_continue(struct ssx3_native_gameplay_state *,uint32_t,int *,uint8_t *,struct ssx3_sound_cancel_outcome *);
/* CCAB7 -> 6BE40 and CC7C5 -> 6BF20 on the process-global trigger owner. */
int ssx3_native_gameplay_open_course_triggers(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_course_triggers(struct ssx3_native_gameplay_state *);
/* Actual CC990 child creation points. Each real partial allocation remains
 * owned on failure; these do not select or finish a loading phase. */
int ssx3_native_gameplay_open_property_caches(struct ssx3_native_gameplay_state *,const struct ssx3_render_world *);
int ssx3_native_gameplay_bind_property_caches(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_property_caches(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_open_surface_effects(struct ssx3_native_gameplay_state *,struct ssx3_render_world *);
int ssx3_native_gameplay_close_surface_effects(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_open_stream_pause(struct ssx3_native_gameplay_state *);
/* E26C0: stop the actual stream capture before the module fade predicate. */
struct ssx3_renderer_process;
int ssx3_native_gameplay_timer_draw(struct ssx3_native_gameplay_state *,struct ssx3_renderer_process *);
int ssx3_gameplay_draw_frame(struct ssx3_native_gameplay_state *,struct ssx3_native_game_state_fade *,int *);
int ssx3_native_gameplay_stream_pause_draw(struct ssx3_native_gameplay_state *,int,int *);
int ssx3_native_gameplay_stream_pause_capture(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_stream_pause_ready(struct ssx3_native_gameplay_state *,int *);
int ssx3_native_gameplay_close_stream_pause(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_open_occlusion(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_occlusion(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_open_dynamic_objects(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_dynamic_objects(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_course_input_reset(struct ssx3_native_gameplay_state *); /* separate +34 candidate */
int ssx3_native_gameplay_open_course_input(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_course_input_reset(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_course_input(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_open_timer(struct ssx3_native_gameplay_state *);
/* CC35E/A6820: one actual GameModule timer component update. */
int ssx3_native_gameplay_tick_timer(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_timer(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_open_wscript(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_wscript(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_open_wscript_queue(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_wscript_queue(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_open_players(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_players(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_open_replay(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_replay(struct ssx3_native_gameplay_state *);
/* Actual surface/contact-cache children; World must remain live through close.
 * These calls do not complete the enclosing CC990 load coordinator. */
int ssx3_native_gameplay_open_fog(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_fog(struct ssx3_native_gameplay_state *);
struct ssx3_grid_spatial_marker;
int ssx3_native_gameplay_lens_draw_world_view(struct ssx3_native_gameplay_state *,unsigned);
int ssx3_native_gameplay_lens_draw_view(struct ssx3_native_gameplay_state *,unsigned,struct ssx3_grid_spatial_marker *const *,size_t);
int ssx3_native_gameplay_lens_set_view_count(struct ssx3_native_gameplay_state *,uint32_t);
int ssx3_native_gameplay_debug_font_clear_shadow(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_debug_font_configure(struct ssx3_native_gameplay_state *,int);
int ssx3_native_gameplay_lens_begin(struct ssx3_native_gameplay_state *,unsigned,struct ssx3_grid_spatial_marker *const *,size_t);
int ssx3_native_gameplay_lens_prepare_sun(struct ssx3_native_gameplay_state *,unsigned);
int ssx3_native_gameplay_lens_prepare_markers(struct ssx3_native_gameplay_state *,unsigned);
int ssx3_native_gameplay_lens_draw_sun(struct ssx3_native_gameplay_state *,unsigned);
int ssx3_native_gameplay_lens_draw_markers(struct ssx3_native_gameplay_state *,unsigned);
int ssx3_native_gameplay_lens_end(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_open_lens(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_lens(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_surfaces(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_stop_player_world(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_open_surfaces(struct ssx3_native_gameplay_state *);
/* CA830 initial-state component after the joined loader. Incomplete or
 * failed operations retain completed effects; abort joins owned Sound work. */
int ssx3_native_gameplay_activate(struct ssx3_native_gameplay_state *,int *completed);
int ssx3_native_gameplay_abort_activation(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_timer_activate(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_construct_player_world(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_destroy_player_world(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_start_player_world(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_open_player_world(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_player_world(struct ssx3_native_gameplay_state *);
/* CCE9F/CCF8E..CCFC8 child construction, not completion of CC990.
 * Failed partial owners remain published for genuine close, not replay. */
/* CCA7E: GameModule DebugFont; actual native file/texture parents remain
 * live through close. This is distinct from the process UI font catalog. */
int ssx3_native_gameplay_open_debug_font(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_debug_font(struct ssx3_native_gameplay_state *);
/* CCE96..CCF5C component after the caller's unqualified preceding branch:
 * construct real GameViewMan and MenuSys, load/publish its menu texture.
 * No CC990 phase or menu frame completion is implied. */
int ssx3_native_gameplay_open_menu_component(struct ssx3_native_gameplay_state *,struct ssx3_native_script_observer_registry *,struct ssx3_native_game_action_owner *);
/* Real MenuSys continuation, borrowing already-constructed live views. */
int ssx3_native_gameplay_open_menu_after_views(struct ssx3_native_gameplay_state *,struct ssx3_native_script_observer_registry *,struct ssx3_native_game_action_owner *);
int ssx3_native_gameplay_menu_modal_active(const struct ssx3_native_gameplay_state *,int *active);
int ssx3_native_gameplay_menu_input(struct ssx3_native_gameplay_state *,unsigned action,float *);
int ssx3_native_gameplay_menu_texture(const struct ssx3_native_gameplay_state *,int32_t *);
int ssx3_native_gameplay_menu_children_retired(const struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_menu_ready(const struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_menu_component(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_menu_sys(struct ssx3_native_gameplay_state *);
/* CC8F9/CC908 after World and DebugFont retirement. */
int ssx3_native_gameplay_close_menu_texture(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_open_views(struct ssx3_native_gameplay_state *,
 struct ssx3_native_script_observer_registry *,struct ssx3_native_game_action_owner *,unsigned count);
int ssx3_native_gameplay_close_views(struct ssx3_native_gameplay_state *);
/* CC96D/FB530's native idle-channel destruction component. */
struct ssx3_script_close_outcome;
int ssx3_native_gameplay_close_script_channels_continue(struct ssx3_native_gameplay_state *,struct ssx3_script_close_outcome *);
int ssx3_native_gameplay_close_script_channels(struct ssx3_native_gameplay_state *);
/* CC9F7 complete Script module prefix and retained FB530 ownership. */
struct ssx3_native_script_runtime;
int ssx3_native_gameplay_open_script_module(struct ssx3_native_gameplay_state *,struct ssx3_native_script_runtime *);
int ssx3_native_gameplay_open_script_observers(struct ssx3_native_gameplay_state *,struct ssx3_native_script_observer_registry *);
int ssx3_native_gameplay_open_view_effects(struct ssx3_native_gameplay_state *,struct ssx3_native_script_observer_registry *);
int ssx3_native_gameplay_close_view_effects(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_open_effect_settings(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_close_effect_settings(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_acquire_avalanche(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_release_avalanche(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_owner_acquire_player(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_owner_release_player(struct ssx3_native_gameplay_state *);
/* Stop real users and retire actual subowners first, in original caller order. */
/* CC923 clears process+74 while the native module still owns its Sound tail. */
int ssx3_native_gameplay_unpublish_runtime(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_owner_close(struct ssx3_native_gameplay_state *);
struct ssx3_transition_manager *ssx3_gameplay_module_transition(struct ssx3_native_gameplay_state *,int32_t index);
const struct ssx3_game_splash_views *ssx3_gameplay_module_splash_views(struct ssx3_native_gameplay_state *);
struct ssx3_grid_curve_instance;
int ssx3_native_gameplay_draw_fog(struct ssx3_native_gameplay_state *,struct ssx3_grid_curve_instance *const *,size_t,unsigned);
int ssx3_native_gameplay_finish_fog(struct ssx3_native_gameplay_state *);
struct ssx3_patch_source_world;
int ssx3_native_gameplay_patch_world(struct ssx3_native_gameplay_state *,struct ssx3_patch_source_world *);
int ssx3_native_gameplay_abort_activation_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
#endif
