#ifndef SSX3_NATIVE_SOUND_PROCESS_H
#define SSX3_NATIVE_SOUND_PROCESS_H
#include "native_sound_gameplay_events.h"
#include "native_sound_device.h"
#include "native_sound_gameplay_mode.h"
#include "native_sound_script_music.h"
#include "native_sound_inherited.h"
#include "native_sound_event_owner.h"
#include "native_sound_streams.h"
#include "native_sound_speech.h"
#include "native_music_context.h"
#include "native_sound_player_special.h"
#include "native_sound_player_queue.h"
#include "native_sound_player_jump.h"
#include "native_sound_master_settings.h"
#include "native_game_music.h"
#include "native_speech_events.h"
#include "native_speech_banks.h"
#include "native_speech_schedule.h"
#include "native_audio_banks_config.h"
#include "native_high_stream.h"
#include "native_avalanche_sound.h"
#include "native_player_animation_sound.h"
struct ssx3_native_sound_context;
struct ssx3_world_audio_process;
struct ssx3_player_manager;
struct ssx3_sound_queue_word;
struct ssx3_game_services_owner;
struct ssx3_game_random;
struct ssx3_process_callbacks;
struct ssx3_render_world;
struct ssx3_native_game_scheduler;
struct ssx3_native_sound_sequence_owner;
/* Process lifetime: registrations, globals and the low-level device remain at
 * stable addresses across an individual high-level context's construction. */
struct ssx3_native_sound_process {
 struct ssx3_sound_device device;
 struct ssx3_world_audio_process *world_audio; /* live E2504 service borrow */
 struct ssx3_sound_inherited_publication inherited;
 struct ssx3_sound_event_publication events;
 struct ssx3_sound_speech_publication speech;
 struct ssx3_native_music_context *music;
 struct ssx3_native_sound_context *published,*constructing;
 /* Source/worker task handoff serializes this real script-operation loan. */
 unsigned script_operations,closing,retiring,constructing_active;
 /* Actual Player callers retain this context through their last Script/
  *110350/resource call. This is separate from Sound's position loans back
  * into Player, which may survive that destructor prefix. */
 unsigned player_borrowers,world_resource_borrowers,avalanche_borrowers,module_borrowers;
 int retirement_error,retirement_operation_error;
 /* Process speech registries; the actual 1A0160/108690 owner initializes
  * these at its source points, after the real process RNG draw. */
 struct ssx3_speech_events speech_events;
 struct ssx3_speech_banks speech_banks;
 struct ssx3_speech_schedule speech_schedule;
 struct ssx3_game_services_owner *services;
 struct ssx3_game_random *random;
 struct ssx3_process_callbacks *callbacks;
 /* The real process-owned renderer world is borrowed across Source updates. */
 struct ssx3_render_world *world;
 struct ssx3_native_game_scheduler *scheduler;
 struct ssx3_native_sound_sequence_owner *sequence_players;
 struct ssx3_high_stream_table high_streams;
 struct ssx3_manual_stream_events manual_events;
 /* 18F190/18E840 process-wide handle generation and slot cursor survive
  * reconstruction of an individual high-level sound context. */
 uint32_t midi_generation,midi_channel_cursor;
 /* Actual2FFCBC/2FFCB8 defaults, retained across context reconstruction. */
 float speech_default_range[2];
 /* Mutable process globals 2FFF40/2FFF3C used by 116320 DJ monitoring. */
 float speech_dj_monitor_seconds,speech_dj_monitor_target;
 float object_collision_curve[10]; /* 2FFCF8 */
 unsigned speech_tuning_initialized;
 unsigned sequence_bound,manual_initialized;
};
struct ssx3_sound_gameplay_queries;
struct ssx3_sound_object_position;
struct ssx3_sound_rider_monitor {
 ssx3_sound_monitor_method method;struct ssx3_sound_bank_monitor *monitor;
 struct ssx3_player *player;struct ssx3_native_speech_entity *entity;
 struct ssx3_player_animation_sound_operation launch;
 unsigned stage,sound_loan,aborting;struct ssx3_sound_cancel_outcome cancel;int error;int32_t surface,factor;
};
struct ssx3_native_sound_context {
 /* 1169D0/119140 live end-of-run accumulator, consumed by 1191D0. */
 struct {uint8_t active,perfect;int32_t rank,course,last_type,threshold;uint32_t stat120_total,stat10c_total;} finish_summary;
 struct {struct ssx3_player_manager *manager;struct ssx3_player *player;unsigned stage,listener,group_owned,aborting;int error;struct ssx3_sound_cancel_outcome cancel;} finish_operation;
 struct {struct ssx3_player_manager *manager;unsigned active,cancel_stage;int error;struct ssx3_sound_cancel_outcome cancel;} finish_deferred;
 struct {struct ssx3_player_manager *manager;unsigned active,executing,stage,index,cancel_stage;int error;struct ssx3_sound_cancel_outcome cancel;struct ssx3_sound_finish_cue cue;} finish_dispatch;
 struct ssx3_sound_gameplay_events gameplay_events;
 struct ssx3_sound_gameplay_queries *gameplay_queries;
 /* 10C2F0 continuation: World/Players retire first; process Sound survives. */
 struct {unsigned stage,index;int error,operation_error,cleanup_error;} gameplay_retire;
 /* 112E10 owns these thirty source-zeroed object-sound cells; 113130
  * updates them and 10FA80 retires them in physical order. */
 struct {uint8_t active;int32_t handle,sound_id,bone;struct ssx3_sound_object_position *position;} gameplay_active_sounds[30];
 struct {struct ssx3_grid_object *object;struct ssx3_wscript_process *script;const void *owner;uint64_t generation;int32_t sound_id;unsigned cursor;int first_error;unsigned aborting;struct ssx3_sound_cancel_outcome cancel;struct ssx3_sound_object_position *retiring_position;} object_stop;
 struct {struct ssx3_wscript_process *script;struct ssx3_grid_object *scope;unsigned cursor,active;struct ssx3_sound_cancel_outcome cancel;} object_abort;
 /* 1186B0/1184E0: real process DJ selection state; pending event
  * bytes belong to speech.pending_actions, shared with 116970. */
 struct {uint32_t played;int32_t forced,parameter,scene_value;uint8_t initialized,initial_pending,blocked;} finish_dj;
 struct {unsigned stage,aborting,music_owned,music_pending;struct ssx3_sound_cancel_outcome cancel;int error,cleanup_error;int32_t character,profile_mode;uint64_t enabled;struct ssx3_sound_gameplay_mode_op mode_op;} gameplay_query_start;
 int32_t spatial_music_kind_5e20,spatial_music_value_5e24,spatial_sound_counter_5e3c;
 int scene_music_error;
 int32_t gameplay_marker_5e4c,gameplay_music_state_601c,gameplay_scene_music_selector_5dfc;
 float edge_sound_smoothed_5568[6],ground_sound_smoothed_5590[6]; /* Source-zeroed Sound allocation */
 uint32_t gameplay_start_tick_5404; /* 10A6F9 copies live Manager+0C */
 float gameplay_monitor_counter_5408;uint8_t gameplay_monitor_enabled_540c;
 struct {unsigned launch_active,frame_active,started,stopping,aborting;struct ssx3_sound_cancel_outcome cancel;int32_t frame,handle;int error,cleanup_error;
  struct ssx3_sound_callback_reset callback_reset;
  struct ssx3_audio_event_retained retained;struct ssx3_sound_bank_monitor *monitor;} contact_monitor;
 struct {unsigned stage,index,player_stage,launch_owned,aborting;struct ssx3_sound_cancel_outcome cancel;int error;struct ssx3_player_manager *manager;} gameplay_begin_tail;
 /* Native continuation of Source 116060, owned by either 10A6D0 or 10C2F0. */
 struct {unsigned stage,owner,aborting;int error,first_error,operation_error;struct ssx3_sound_callback_reset callback_reset;} gameplay_reset;
 struct {unsigned phase;int error;struct ssx3_sound_sequence *sequence;struct ssx3_native_gameplay_state *game;} contact_frame;
 /* Native continuation of a callback which resets its own physical cell.
  * The descriptor and Player/entity survive FE8B0 clearing that cell. */
 struct ssx3_sound_rider_monitor rider_monitor;
 int32_t spatial_mix_index_6014; /* 10BBA0 initializes -1 */
 uint8_t script_sound_active_5e14; /* 10BB4E clears; 10ED81 sets. */
 uint8_t spatial_music_pending_5e2c,spatial_music_flag_5e2d;
 int32_t spatial_music_count_5b8c;
 struct ssx3_avalanche_sound avalanche; /* 115680/114EF0 receiver and attachment. */
 struct ssx3_sound_inherited inherited;
 struct ssx3_sound_streams streams;
 struct ssx3_sound_event_owner events;
 size_t group_update_cursor;
 struct ssx3_native_music_context music;
 struct ssx3_native_game_audio game_audio;
 struct ssx3_sound_speech speech;
 struct ssx3_sound_master_settings settings;
 struct ssx3_sound_player_special player_special,delayed_special;
 struct ssx3_sound_cancel_outcome delayed_cancel;unsigned delayed_abort_active;
 struct ssx3_sound_context delayed_context;unsigned delayed_context_started,delayed_reservation_active;int32_t delayed_reservation_frame;
 int32_t player_landing_handle,player_jump_handle,player_surface_override; /*5B84/5B88/5564, source zero allocation. */
 uint8_t player_sound_enabled[6]; /*10F8A0's actual55C0..55C5. */
 /* 1088F0/10A610: two logical world-bank cells and their source category. */
 struct {int32_t category;uint8_t loaded;} world_resource_bank[2];
 uint8_t source_5b90;int32_t source_5b94;
 /* Continuations for 1155C0/114B50 and a partially constructed FF870. */
 struct {
  unsigned phase,cursor,launch_active,frame_active,started;
  int32_t bank,frame,handle;int error,cleanup_error;
  struct ssx3_audio_event_retained retained;
  struct ssx3_sound_bank_monitor *monitor;
 } surface;
 int32_t player_state_5e40; /*10D2D0; actual source zero allocation. */
 int32_t metric_chain_remainder,metric_chain_handle,metric_special_handle; /*5B78/7C/5BA4. */
 float player_trick_score[2]; /*10A7A2/10F7A0, Source+5C34/+5C38. */
 struct {struct ssx3_wscript_process *owner;struct ssx3_grid_object *object;struct ssx3_sound_context_attachment position;int error;unsigned active,launched,launch_claimed,aborting;int32_t handle;struct ssx3_sound_cancel_outcome cancel;} challenge_object_cue;
 struct {unsigned stage,kind,launch_claimed,speech_stage,cancel_phase,abort_stage,music_owned,music_pending;struct ssx3_sound_cancel_outcome cancel;int error;int32_t id;struct ssx3_wscript_process *owner;struct ssx3_sound_song_choice choice;struct ssx3_player *player;struct ssx3_player_manager *manager;} challenge_sound;
 struct {struct ssx3_wscript_process *owner;unsigned stage,launch_claimed,aborting;int error;struct ssx3_sound_cancel_outcome cancel;} challenge_prompt;
 int32_t challenge_sequence_kind;uint8_t challenge_sequence_active,challenge_music_flag; /*5B9C/5BA0/5BA1*/
 int32_t race_clock_previous_5c3c; /* Source-zero allocation; 114946 is the writer. */
 int32_t player_state_5c40[2]; /*114F80, actual two local Human slots. */
 uint16_t player_metric_pitch[2]; /*113D70 writes the actual5BB0 two-Human cells. */
 int32_t player_metric_meter_5ba8[2],player_metric_count_5bb4[2];
 int32_t player_mode_previous_53f4,player_mode_owner_53f8;
 /* 10B940 allocates the real 200-entry sound-handle ring; its empty
  * cursors mean the allocation's untouched elements are not read. */
 struct { struct ssx3_sound_queue_word *entries;uint32_t read,write,capacity; } sound_handle_ring;
 /* Native continuation of synchronous 10A730, retaining the real Manager. */
 struct {struct ssx3_player_manager *manager;const void *caller;unsigned stage,index,slot,aborting,pending;int32_t count;int first_error,cleanup_error;struct ssx3_sound_cancel_outcome cancel;} gameplay_start;
 int player_queue_failure;
 struct {unsigned active,stop_done,cancel_active;int error,cleanup_error;int32_t old_handle,handle,ticks,parameter,subject;struct ssx3_sound_queue_word first;} player_queue_evict;
 int player_grunt_error; /*Retained native117640 admission failure. */
 int32_t player_wipeout_cycle; /*537C,1195C0. */
 struct ssx3_native_music_config_file playlist_input,playlist_selection_input,mix_input;
 struct ssx3_native_file_channel *files;
 struct ssx3_native_file_provider *language_archive;
 struct ssx3_native_file_request language_request;
 int32_t language;unsigned language_request_live;
 struct { int32_t music,dj,pa,character,board,collision,ambient,arcade_sfx,arcade_speech;float seconds; } mixes[25];
 size_t mix_count;
 char playlist_names[20][20];size_t playlist_count;
 uint64_t playlist_current,playlist_saved,request_playlist;
 int32_t playlist_selected,playlist_song_count,playlist_category_count[5];
 struct ssx3_native_sound_process *process;
 /* 106530 reads this live byte; 10C8F0 source-zeroes its allocation.
  * The 10DBxx producer, which later writes it, remains unconverted. */
 uint8_t stream_volume_enabled,bank_listener_installed;
 uint8_t countdown_music_enabled;unsigned countdown_cue_failed;
 struct {unsigned stage,aborting,pending,cue_owned;int error,cleanup_error;const void *caller;struct ssx3_sound_sequence *sequence;struct ssx3_sound_cancel_outcome cancel;} startgate;
 int32_t startgate_tick,startgate_previous_mode,startgate_marker;
 int32_t gameplay_music_previous_song; /* Source +5E54 */
 int32_t gameplay_music_marker,gameplay_music_counter[2];
 struct ssx3_sound_script_music script_music;
 struct ssx3_sound_transition_music transition_music;
 struct ssx3_sound_chartune chartune;
 struct {unsigned stage,retry,pending;int error;struct ssx3_player *player;struct ssx3_sound_song_choice choice;} scene18;
 struct {unsigned stage,different,race;int error;struct ssx3_player *player;} scene11;
 struct {unsigned stage;int error;struct ssx3_player *player;} scene_marker;
 unsigned scene_cancel_active;struct ssx3_sound_cancel_outcome scene_cancel;
 unsigned scene18_retry_timers,scene18_speech_retired,scene18_error_reported;int scene18_latched_error;
 struct ssx3_sound_countdown_music countdown_one;
 /* 10D590 Sound fields, initialized by its actual construction. */
 float gameplay_sound_depth,gameplay_sound_peak,gameplay_sound_marker,gameplay_sound_user_gain;
 int32_t gameplay_sound_countdown;int gameplay_sound_error;
 uint8_t startgate_speech_sent,startgate_first_speech; /* Source +53A3/+53B4 */
 int32_t startgate_music_sed; /* +53A4 */
 struct {unsigned stage,aborting,pending;int error,cleanup_error;uint32_t language_mask;struct ssx3_speech_reset_receipt reset;struct ssx3_sound_cancel_outcome cancel;} startgate_speech;
 uint8_t duck_active;
 int32_t duck_phase;
 float duck_value,duck_step,duck_from,duck_target;
 /* FFF60 reads this live selector in the zero-filled high-level owner. */
 uint32_t monitor_pause_selector;
 int32_t constructor_mode;
 /* 1169D0 selection/reset state, independently mutable from audio mode. */
 struct { uint8_t active,queued; int32_t selected,previous,pending;
  uint32_t elapsed,remaining; int32_t category; } selection;
 uint8_t source_switches[6];
 unsigned phase,speech_shutdown_step,speech_reload_phase,speech_reload_active;
 int speech_reload_error;
 int ui_event_error;
 /* 10A0F0 publishes the banks.inf BASEPATH beyond the temporary parser. */
 char *effect_base_path;unsigned effect_base_loaded;
 char world_named_bank[32];
 unsigned world_buffer_stage;int world_buffer_error;
 /* Serialized 109F80/10A590 continuation and owned parser state. */
 struct {struct ssx3_audio_banks_config config;char *base,*name;size_t cursor;
  unsigned load_stage,gain_index,retire_stage,retire_index;int in_world,slot,error,retire_error;
 } world_start;
 int32_t world_sound_5450;
 struct ssx3_audio_banks_config first_state_banks,world_crowd_banks;
 char *world_crowd_name;size_t world_crowd_cursor;unsigned world_crowd_phase,world_crowd_loaded,world_crowd_base_published;int world_crowd_error,world_crowd_in_world,world_crowd_seen_world;
 /*The existing serialized WORLD config operation also loads MAIN/slot0.
  * A partial operation may only resume its admitted slot or be cancelled. */
 unsigned world_bank_slot;
 struct ssx3_sound_sequence *first_state_constructing_sequence;
 size_t first_state_bank_index;
 unsigned first_state_load_phase,first_state_gain_index;
 int first_state_load_error;
 unsigned first_state_stop_phase,first_state_stop_reset_started;
 int first_state_stop_error,first_state_stop_cleanup_error;
 int32_t first_state_active,first_state_saved_sound_mode;
 int8_t first_state_sequence_level;
 uint8_t first_state_context_active,music_pause_active,intro_voice_available;int32_t first_state_context_frame;
 const void *sound_pause_owner;uint8_t sound_pause_low_active,sound_pause_speech_pending;
 struct ssx3_speech_reset_receipt sound_pause_reset;
 struct {unsigned stage,direction,cleanup_stage,pending;int error,cleanup_error;struct ssx3_sound_sequence *sequence;struct ssx3_sound_cancel_outcome cancel;} sound_pause;
 unsigned source_stopped,source_executing,source_update_active,source_update_phase;
 float source_update_elapsed;
 int source_frame_error,source_frame_cleanup_error,world_frame_error,world_frame_cleanup_error;
 unsigned source_ffeb0_started,source_frame_aborting,source_frame_prepared;
 const void *low_pause_owner;
 unsigned low_pause_stage,low_pause_direction,low_pause_cleanup_stage;int low_pause_error,low_pause_cleanup_error;struct ssx3_sound_cancel_outcome low_pause_cancel;
 /* Native resumable ordered 10BEB0 gameplay prefix. */
 unsigned gameplay_frame_phase,gameplay_frame_index,gameplay_frame_pause_pending;int gameplay_frame_error;
 unsigned source_flash_state;
 int32_t flash_handle,flash_launch_handle;
 uint8_t flash_frame_active,flash_launch_started;
 int32_t flash_frame;
 struct ssx3_audio_event_retained flash_retained;
 struct ssx3_sound_bank_monitor *flash_monitor;
};
/* 10C8F0's zeroed allocation: failure retains constructing and all actual
 * published subobjects for the caller's real cleanup. */
int ssx3_native_sound_process_construct(struct ssx3_native_sound_process *,struct ssx3_process_callbacks *,struct ssx3_process_exit_callbacks *,struct ssx3_native_file_channel *,struct ssx3_game_services_owner *,struct ssx3_game_random *,const int *live_priority,const ssx3_native_output_settings *,int32_t constructor_mode);
/* 10A730: completion is explicit; a native failure retains its continuation. */
int ssx3_native_sound_context_start_gameplay_owned_continue(struct ssx3_native_sound_context *,struct ssx3_player_manager *,const void *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_sound_context_cancel_gameplay_start_owned_continue(struct ssx3_native_sound_context *,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_sound_context_start_gameplay(struct ssx3_native_sound_context *,struct ssx3_player_manager *,int *completed);
/* Abandon only the native continuation after a failed call; prior effects remain. */
int ssx3_native_sound_context_cancel_gameplay_start(struct ssx3_native_sound_context *);
int ssx3_native_sound_context_cancel_gameplay_start_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
/* 114230: actual named world bank selection; result is the source return. */
/* 10A0F0 WORLD/CROWD slot-5 admission only; the gameplay caller is separate. */
struct ssx3_player_reset_services;
int ssx3_native_sound_context_load_world(struct ssx3_native_sound_context *,const struct ssx3_player_reset_services *);
/* CC957 / 10C2F0, before the distinct CC962 / 10A590 World-bank close. */
int ssx3_native_sound_context_retire_gameplay(struct ssx3_native_sound_context *,int *consumed);
int ssx3_native_sound_context_retire_gameplay_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_sound_context_retire_world(struct ssx3_native_sound_context *,int *consumed);
int ssx3_native_sound_context_retire_world_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_sound_context_world_crowd(struct ssx3_native_sound_context *,int *loaded);
/*10A0F0's WORLD/MAIN slot0 only, not the complete gameplay Sound loader. */
int ssx3_native_sound_context_world_main(struct ssx3_native_sound_context *,int *loaded);
int ssx3_native_sound_context_world_board(struct ssx3_native_sound_context *,int *loaded);
/*10A459..4BB: actual WORLD/LAND slot10 used by jump/contact events. */
int ssx3_native_sound_context_world_land(struct ssx3_native_sound_context *,int *loaded);
/* 10A38E..3F0: authored WORLD/MOUNTAIN effect bank, slot 2. */
int ssx3_native_sound_context_world_mountain(struct ssx3_native_sound_context *,int *loaded);
int ssx3_native_sound_context_world_crowd_cancel(struct ssx3_native_sound_context *,int *consumed);
int ssx3_native_sound_context_world_bank(struct ssx3_native_sound_context *,const char *,int *game_result);
/* 10A4FE/10A518: ordered slot-3 and slot-12 fixed-buffer component. */
int ssx3_native_sound_context_prepare_world_buffers(struct ssx3_native_sound_context *);
int ssx3_native_sound_context_select_playlist(struct ssx3_native_sound_context *,unsigned,const int *live_priority);
int ssx3_native_sound_context_load_mix(struct ssx3_native_sound_context *,struct ssx3_native_file_channel *,const int *live_priority);
int ssx3_native_sound_context_update_initial(struct ssx3_native_sound_context *);
int ssx3_native_sound_context_frame(struct ssx3_native_sound_context *,float);
int ssx3_native_sound_world_frame(struct ssx3_native_sound_context *);
int ssx3_native_sound_frame_abort_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_sound_frame_abort(struct ssx3_native_sound_context *,int *);
int ssx3_native_sound_frame_prepare_retire_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_sound_frame_prepare_retire(struct ssx3_native_sound_context *,int *);
int ssx3_native_sound_world_frame_abort_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_sound_world_frame_abort(struct ssx3_native_sound_context *,int *);
/* 1194B0(reload=1): retire actual speech and language owners before reuse. */
int ssx3_native_sound_context_reload_language(struct ssx3_native_sound_context *);
int ssx3_native_sound_context_reload_language_attempt(struct ssx3_native_sound_context *,int *timer_wait);
int ssx3_native_sound_context_first_state_load(struct ssx3_native_sound_context *);
int ssx3_native_sound_context_first_state_stop_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_sound_context_first_state_stop(struct ssx3_native_sound_context *);
/* Only the actual process-wide Source teardown may call this; first-state
 * unload does not stop the shared audio owner or later-state callers. */
int ssx3_native_sound_context_stop_source(struct ssx3_native_sound_context *);
/* 10C9D3: zero/nonzero Player class selects the real process tuning cell. */
int ssx3_native_sound_speech_default_range(struct ssx3_native_sound_context *,uint8_t player_class,float *out);
int ssx3_native_sound_process_acquire_world_resource(struct ssx3_native_sound_process *);
int ssx3_native_sound_process_acquire_world_resource_attempt(struct ssx3_native_sound_process *,int *committed);
int ssx3_native_sound_process_release_world_resource(struct ssx3_native_sound_process *);
int ssx3_native_sound_process_release_world_resource_attempt(struct ssx3_native_sound_process *,int *committed);
int ssx3_native_sound_process_close(struct ssx3_native_sound_process *);
int ssx3_native_sound_process_close_continue(struct ssx3_native_sound_process *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_sound_context_acquire_player(struct ssx3_native_sound_context *);
int ssx3_native_sound_context_release_player(struct ssx3_native_sound_context *);
int ssx3_native_sound_context_acquire_avalanche(struct ssx3_native_sound_context *);
int ssx3_native_sound_context_release_avalanche(struct ssx3_native_sound_context *);
int ssx3_sound_gameplay_pause_owned_continue(struct ssx3_native_sound_context *,const void *,int,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_gameplay_pause_owned_abort_continue(struct ssx3_native_sound_context *,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_gameplay_pause(struct ssx3_native_sound_context *,int,int *);
int ssx3_sound_gameplay_pause_abort_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_gameplay_pause_abort(struct ssx3_native_sound_context *,int *);
#endif
