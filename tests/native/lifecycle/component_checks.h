#ifndef SSX3_LIFECYCLE_COMPONENT_CHECKS_H
#define SSX3_LIFECYCLE_COMPONENT_CHECKS_H
#include "runtime/audio/output_settings.h"
#include "startup/graphics.h"
#include <stddef.h>
#include <stdint.h>

struct ssx3_command_banks;
struct ssx3_course_progress;
struct ssx3_game_configuration;
struct ssx3_game_mode_selection;
struct ssx3_game_random;
struct ssx3_game_services_data;
struct ssx3_game_services_owner;
struct ssx3_map_texture_catalog;
struct ssx3_native_file_channel;
struct ssx3_native_file_provider;
struct ssx3_native_file_request;
struct ssx3_native_first_state;
struct ssx3_native_game_action_owner;
struct ssx3_native_game_process_context;
struct ssx3_native_game_scheduler;
struct ssx3_native_process_services;
struct ssx3_native_sound_context;
struct ssx3_native_timer_service;
struct ssx3_renderer;
struct ssx3_renderer_process;

int ssx3_test_grid_edges(void);
int ssx3_test_grid_emitters(void);
int ssx3_test_grid_setting(struct ssx3_renderer_process *,
 const void *,size_t,const void *,size_t,const void *,size_t,
 const void *,size_t,const void *,size_t,const void *,size_t,
 const void *,size_t,const void *,size_t,const void *,size_t,
 const void *,size_t,const void *,size_t,const void *,size_t,
 const void *,size_t,const void *,size_t,const void *,size_t,
 const void *,size_t,const void *,size_t);
int ssx3_test_grid_stream(struct ssx3_renderer_process *,struct ssx3_native_file_channel *,struct ssx3_native_game_scheduler *,const void *,size_t,const void *,size_t,struct ssx3_course_progress *,const void *,size_t,struct ssx3_game_services_owner *,struct ssx3_command_banks *,const struct ssx3_game_mode_selection *);
int ssx3_test_player_speech_loan(struct ssx3_native_sound_context *,struct ssx3_command_banks *,const struct ssx3_game_mode_selection *,const int *,struct ssx3_game_services_data *,struct ssx3_native_game_action_owner *,int score_scope);
int ssx3_test_grid_metadata(struct ssx3_renderer_process *,
 const void *,size_t,const void *,size_t,const void *,size_t,const void *,size_t,
 const void *,size_t,const void *,size_t,const void *,size_t,const void *,size_t);
int ssx3_test_grid_metadata_complete(struct ssx3_renderer_process *,
 const void *,size_t,const void *,size_t,const void *,size_t,const void *,size_t,
 const void *,size_t,const void *,size_t,const void *,size_t);
int ssx3_test_grid_light(struct ssx3_renderer_process *,const void *,size_t,
 const void *,size_t,const void *,size_t);
int ssx3_test_grid_property(struct ssx3_renderer_process *,
 const void *,size_t,const void *,size_t,const void *,size_t,const void *,size_t,
 const void *,size_t,const void *,size_t,const void *,size_t,const void *,size_t,
 const void *,size_t,const void *,size_t);
int ssx3_test_loader30_fatal_verified(void);
int ssx3_test_fe_bonus(struct ssx3_native_first_state *,struct ssx3_command_banks *);
int ssx3_test_fe_profile(struct ssx3_native_first_state *,struct ssx3_command_banks *,uint8_t);
int ssx3_test_loading_frontend(struct ssx3_native_first_state *);
int ssx3_test_alt_frontend(struct ssx3_native_first_state *,struct ssx3_renderer_process *);
int ssx3_test_fe_save_load(struct ssx3_native_first_state *,struct ssx3_command_banks *,struct ssx3_renderer_process *);
int ssx3_test_character_actor(struct ssx3_native_first_state *,struct ssx3_command_banks *,
 int (*)(struct ssx3_native_first_state *,struct ssx3_renderer_process *,struct ssx3_native_file_provider *,void *),void *,int score_scope);
int ssx3_test_exact_menu_influences(struct ssx3_renderer *);
int ssx3_test_fe_controller_options_session(struct ssx3_native_first_state *,struct ssx3_command_banks *,struct ssx3_renderer_process *,struct ssx3_game_services_data *,ssx3_startup_native_graphics *,struct ssx3_native_timer_service *,uint32_t,int (*)(struct ssx3_native_first_state *,struct ssx3_renderer_process *,void *),void *,struct ssx3_native_process_services *,int,const void *,size_t);
int ssx3_test_fe_sound_options(struct ssx3_native_first_state *,struct ssx3_command_banks *,struct ssx3_renderer_process *);
int ssx3_test_fe_hud_options(struct ssx3_native_first_state *,struct ssx3_command_banks *,struct ssx3_renderer_process *);
int ssx3_test_hud47_options_producer(struct ssx3_native_first_state *);
int ssx3_test_fe_audio_purchase(struct ssx3_native_first_state *);
int ssx3_test_fe_credits(struct ssx3_native_first_state *,struct ssx3_command_banks *,struct ssx3_renderer_process *);
int ssx3_test_fe_game_options(struct ssx3_native_first_state *,struct ssx3_command_banks *);
int ssx3_test_fe_character_setup(struct ssx3_native_first_state *,struct ssx3_command_banks *,struct ssx3_renderer_process *,const struct ssx3_map_texture_catalog *,struct ssx3_native_file_provider *);
int ssx3_test_loader30_backend_verified(void);
int ssx3_test_audio46_first_state_stop(struct ssx3_native_sound_context *);
int ssx3_test_local_storage(const char *);
int ssx3_test_save_device(struct ssx3_native_file_channel *);
int ssx3_test_replay_storage(const char *);
int ssx3_test_movie_audio(struct ssx3_native_file_channel *);
int ssx3_test_audio_ownership(void);
int ssx3_test_sequence_audio(struct ssx3_native_file_channel *,struct ssx3_native_game_scheduler *,const ssx3_native_output_settings *);
int ssx3_test_dynamic_audio_begin(struct ssx3_native_file_channel *,struct ssx3_native_game_scheduler *,struct ssx3_game_services_owner *,struct ssx3_game_random *,const int *,const ssx3_native_output_settings *,int (*)(struct ssx3_native_sound_context *,void *),void *);
int ssx3_test_dynamic_audio_retire_script(void);
int ssx3_test_dynamic_audio_retire_data(void);
int ssx3_test_dynamic_audio_finish(void);
int ssx3_test_group_audio(struct ssx3_native_file_channel *,struct ssx3_native_game_scheduler *,
 struct ssx3_game_services_owner *,struct ssx3_game_random *,const int *,const ssx3_native_output_settings *,
 int (*)(struct ssx3_native_sound_context *,void *),void *);
int ssx3_test_save_context(struct ssx3_native_file_channel *,struct ssx3_game_services_owner *);
int ssx3_test_player_input_codec(void);
int ssx3_test_pose_snapshot(void);
int ssx3_test_morph_snapshot(void);
int ssx3_test_contact_order(void);
int ssx3_test_fresh_query(void);
int ssx3_test_player_step_time(void);
int ssx3_test_player_board_time(void);
int ssx3_test_player_animation_timing(void);
int ssx3_test_player_boost_time(void);
int ssx3_test_player_wall_time(void);
int ssx3_test_player_decay_time(void);
int ssx3_test_control_snapshot(void);
int ssx3_test_snapshot_input_packets(void);
int ssx3_test_input_delivery(void);
int ssx3_test_results_return(void);
int ssx3_test_replay_input_origin(void);
int ssx3_test_world_step_time(void);
int ssx3_test_computer_intent(void);
int ssx3_test_causal_baseline(void);
int ssx3_test_causal_owner_retirement(void);
int ssx3_test_basic_motion_receipt(void);
int ssx3_test_menu_physics_pose(void);
int ssx3_test_input_notifications(void);
int ssx3_test_air_controls(const char *,unsigned);
int ssx3_test_physics_epoch(void);
int ssx3_test_video_preferences(void);
int ssx3_test_player_pose_rejoin(void);
int ssx3_test_file_job_join(struct ssx3_native_file_channel *files,
 struct ssx3_native_file_request *q,int *error);
int ssx3_test_mapgfx_provider(struct ssx3_native_file_channel *files);
int ssx3_test_async_files(struct ssx3_native_file_channel *files);
int ssx3_test_save_records(struct ssx3_game_services_owner *services,
 struct ssx3_game_services_data *data,struct ssx3_game_configuration *configuration);
int ssx3_test_effect_buckets(struct ssx3_native_game_process_context *process);
#endif
