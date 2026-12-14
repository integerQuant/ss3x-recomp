#ifndef SSX3_NATIVE_PLAYER_LIFECYCLE_H
#define SSX3_NATIVE_PLAYER_LIFECYCLE_H
#include <stdint.h>
#include "audio/process/sound_cancel_outcome.h"
struct ssx3_player_human;
struct ssx3_player_computer;
struct ssx3_mission_rider;
struct ssx3_player;
/* Refuse WScript retirement while a real Player scope/reset can call it. */
int ssx3_player_wscript_retirement_ready(const struct ssx3_player *);
int ssx3_player_retiring_script_leave(const struct ssx3_player *);
int ssx3_player_gameplay_loan(const struct ssx3_player *);
int ssx3_player_quiesce_gameplay(struct ssx3_player *);
struct ssx3_native_gameplay_state;
struct ssx3_native_script_observer_registry;
struct ssx3_native_script_handler;
struct ssx3_native_sound_context;
struct ssx3_native_sound_process;
struct ssx3_game_services_owner;
struct ssx3_game_services_data;
struct ssx3_character_process;
struct ssx3_animation_assets;
struct ssx3_script_sound_resources;
struct ssx3_player_reset_services;
struct ssx3_native_file_channel;
struct ssx3_player_script_lifecycle_inputs;
struct ssx3_player_script;
int ssx3_player_script_owned(struct ssx3_player *,struct ssx3_player_script **);
int ssx3_player_causal_human(struct ssx3_player *,struct ssx3_player_human **);
struct ssx3_course_input_controller;struct ssx3_native_game_controls;
int ssx3_player_causal_literal(struct ssx3_player *,struct ssx3_course_input_controller **,struct ssx3_native_game_controls *,uint64_t *);
int ssx3_player_literal_read_legacy(struct ssx3_player *);
/* Bind Player-owned Source callback borrows at the actual observer entry. */
int ssx3_player_script_bind_owned(struct ssx3_player_script *);
void ssx3_player_script_unbind_owned(struct ssx3_player_script *);
struct ssx3_player_script_motion_inputs;
struct ssx3_native_game_action_owner;

/* Real Source-owned parents, established once at object creation. GameModule
 * supplies its actual World, PlayerManager and Replay; no menu actor or
 * class/category integer can substitute for one of these native identities.
 * The enclosing process keeps these parents until Player retirement finishes. */
struct ssx3_player_lifecycle_inputs {
 struct ssx3_native_gameplay_state *gameplay;
 struct ssx3_native_script_observer_registry *scripts;
 struct ssx3_native_sound_context *sound;
 struct ssx3_native_sound_process *sound_process;
 struct ssx3_game_services_owner *services;
 struct ssx3_game_services_data *service_data;
 struct ssx3_character_process *characters;
 struct ssx3_animation_assets *animation_assets;
 struct ssx3_script_sound_resources *script_sounds;
};
/* 19E80 allocates a distinct ComputerRider; partial construction retains
 * ownership and close consumes it only after the actual base owners retire. */
int ssx3_player_computer_create(struct ssx3_player_computer **,const struct ssx3_player_lifecycle_inputs *,int mode,int flag);
struct ssx3_player *ssx3_player_computer_player(struct ssx3_player_computer *);
int ssx3_player_computer_load(struct ssx3_player_computer *,struct ssx3_native_file_channel *,const struct ssx3_player_reset_services *,int *ready);
int ssx3_player_computer_close(struct ssx3_player_computer **);
int ssx3_player_computer_refresh_tuning(struct ssx3_player_computer *);
int ssx3_player_computer_bind_script(struct ssx3_player_computer *,const struct ssx3_player_script_lifecycle_inputs *,const struct ssx3_player_script_motion_inputs *);
struct ssx3_native_script_handler *ssx3_player_computer_script_handler(struct ssx3_player_computer *);
/* 11020 Human-derived Mission, with its own Player and Replay channel.
 * Factory 127E0 binds CourseInput's actual controller separately. */
int ssx3_player_mission_create(struct ssx3_mission_rider **,const struct ssx3_player_lifecycle_inputs *);
struct ssx3_player *ssx3_player_mission_player(struct ssx3_mission_rider *);
int ssx3_player_mission_load(struct ssx3_mission_rider *,struct ssx3_native_file_channel *,const struct ssx3_player_reset_services *,int *ready);
int ssx3_player_mission_load_progress(struct ssx3_mission_rider *,struct ssx3_native_file_channel *,const struct ssx3_player_reset_services *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_mission_bind_script(struct ssx3_mission_rider *,const struct ssx3_player_script_lifecycle_inputs *,const struct ssx3_player_script_motion_inputs *);
struct ssx3_native_script_handler *ssx3_player_mission_script_handler(struct ssx3_mission_rider *);
int ssx3_player_mission_close(struct ssx3_mission_rider **);
int ssx3_player_human_input_read_admit(const struct ssx3_player_human *);
/*139C0's fresh zero-filled Human backing, then24320/31130/1CC30 in source
 * order. On a partial native error *out retains its actual allocation until
 * close consumes it; never replay a partially performed constructor. */
int ssx3_player_human_create(struct ssx3_player_human **out,const struct ssx3_player_lifecycle_inputs *);
/*139C0 normal-input branch; its distinct recording/playback-device binding
 * branches still refuse. Human's channel RLE lives in native_player_input. */
int ssx3_player_human_bind_input(struct ssx3_player_human *,struct ssx3_native_game_action_owner *);
/* 139C0 reads the mapped port before constructing the Human and reads the
 * action scheme after constructing it. Both values are actual service reads. */
int ssx3_player_human_bind_input_values(struct ssx3_player_human *,struct ssx3_native_game_action_owner *,int32_t port,int32_t scheme);
struct ssx3_native_gameplay_state *ssx3_player_human_gameplay(const struct ssx3_player_human *);
int ssx3_player_human_lifecycle_inputs_borrow(const struct ssx3_player_human *,struct ssx3_player_lifecycle_inputs *);
/* Retains only the actual channel and reset inputs used by a prior load.
 * Both borrows remain subordinate to the live Human and its process parents. */
int ssx3_player_human_load_inputs_borrow(const struct ssx3_player_human *,struct ssx3_native_file_channel **,const struct ssx3_player_reset_services **);
/* Live retained Source Sound, for serialized Player control consumers. */
int ssx3_player_sound_binding(const struct ssx3_player *,struct ssx3_native_sound_context **);
/*3BE7C: actual kind0 getter and live category select the mutable lift cell. */
int ssx3_player_recovery_height(struct ssx3_player *,float *);
/*13FC70 over this Player's retained process/services and shared effect tuning.
 * This child operation does not execute or admit the enclosing Player frame.
 * A failed update retains its error until genuine Player retirement. */
int ssx3_player_update_special_effect(struct ssx3_player *);
/*36550 over the real retained character/stat/material/process owners. */
int ssx3_player_update_speed_limit(struct ssx3_player *);
/*2F040 over retained character/process/Sound/manager parents. Errors after
 * admission stay latched through actual Player retirement. */
int ssx3_player_apply_score_gain(struct ssx3_player *,float amount,unsigned mask);
struct ssx3_wscript_process;
/* 2F860: synchronous Script commands backed by this Human lifetime. */
int ssx3_player_wscript_command(struct ssx3_player *,struct ssx3_wscript_process *,int32_t,float);
/*2F5BF..2F5F2: actual Human virtual+40,34D00 ->2F040, retained owners. This
 * bounded operation does not execute/admit the whole2F5B0 bailout. */
int ssx3_player_apply_wipeout_score(struct ssx3_player *,float speed,int special,float *penalty);
/*35350/354F0/35450 over retained actual Sound/World Script/GameModule,
 * services and process reward owners. Native failures latch on Player input. */
int ssx3_player_finish_lean_score(struct ssx3_player *,float *contribution);
int ssx3_player_finish_wall_score(struct ssx3_player *,float *contribution);
int ssx3_player_finish_jump_score(struct ssx3_player *,unsigned stance,unsigned first,float *contribution);
int ssx3_player_finish_special_score(struct ssx3_player *,int32_t state,float *contribution);
int ssx3_player_finish_landing_score(struct ssx3_player *,int stance,int first,int air,int ground,float *contribution);
/*57360 after the actual retained kind3 getter. */
int ssx3_player_score_achievement(struct ssx3_player *,int32_t delta,int *out);
/*EF8F0/EF940 over the retained Replay/manager and live process tuning. */
int ssx3_player_finish_replay_statistics(struct ssx3_player *,unsigned successful);
/*2CD00 complete motion/Replay/WScript/scoring/score-gain order over the
 * retained native owners. Does not admit the enclosing input/frame dispatcher. */
int ssx3_player_launch(struct ssx3_player *,float charge);
/* Typed load caller over this Human's actual retained parents. Services refer
 * to their real process/subowners, not a second Player or frontend actor. */
int ssx3_player_human_load(struct ssx3_player_human *,struct ssx3_native_file_channel *,
 const struct ssx3_player_reset_services *,int *ready);
/* 23480 over the real active Script command, authored spawn, swept World
 * placement and Source lift. Missing scope/owner/NULL spawn still refuses. */
int ssx3_player_course_stream_position(const struct ssx3_player *,float position[4]);
/* Real loaded-gameplay bindings; the actual parents must outlive Player.
 * Rebinding an attached callback scope is refused. No handler is mocked. */
int ssx3_player_human_bind_script(struct ssx3_player_human *,const struct ssx3_player_script_lifecycle_inputs *,const struct ssx3_player_script_motion_inputs *);
/* Borrow the registered handler belonging to this live Human. */
struct ssx3_native_script_handler *ssx3_player_human_script_handler(struct ssx3_player_human *);
/*1CE30/19510/20B10. EBUSY retains real Sound/Script/GPU ownership. *out==NULL
 * means consumed, including a diagnostic returned after final retirement. */
int ssx3_player_human_close(struct ssx3_player_human **out);
/* Actual Player-retained 4BD20/4BB70 service operation. */
int ssx3_player_service_kind_access(struct ssx3_player *,unsigned kind,int *present);
int ssx3_player_start_trick_score(struct ssx3_player *,int32_t trick,float *out);
/*353F0: Player-bound actual air-score preview and partial reset. */
int ssx3_player_begin_air_score(struct ssx3_player *,uint8_t stance,float *out);
/* Actual 34850 child operation with the retained Player service parents. */
int ssx3_player_finish_submit_result(struct ssx3_player *);
int ssx3_player_metrics_finish_chain(struct ssx3_player *);
int ssx3_player_metrics_frame(struct ssx3_player *);
/* Actual 33E40 Player-owned award operation with explicit game arguments. */
int ssx3_player_award_special(struct ssx3_player *,int32_t kind,int32_t amount);
int ssx3_player_award_collectible_threshold(struct ssx3_player *,int32_t peak);
int ssx3_player_award_challenge(struct ssx3_player *,int32_t peak,int32_t amount);
struct ssx3_grid_object;
int ssx3_player_reset_to_script_object(struct ssx3_player *,struct ssx3_grid_object *);
int ssx3_player_reset_to_transform_object(struct ssx3_player *,struct ssx3_grid_object *);
int ssx3_player_human_close_continue(struct ssx3_player_human **,struct ssx3_sound_cancel_outcome *);
int ssx3_player_computer_close_continue(struct ssx3_player_computer **,struct ssx3_sound_cancel_outcome *);
int ssx3_player_mission_close_continue(struct ssx3_mission_rider **,struct ssx3_sound_cancel_outcome *);
int ssx3_player_quiesce_gameplay_continue(struct ssx3_player *,struct ssx3_sound_cancel_outcome *);
#endif
