#ifndef SSX3_NATIVE_PLAYER_MANAGER_H
#define SSX3_NATIVE_PLAYER_MANAGER_H
#include "audio/process/sound_cancel_outcome.h"
#include "player/manager/cancel.h"
#include "player/manager/animation.h"
#include "player/physics/computer_receipt.h"
#include "physics/ground/ground_receipt.h"
#include "player/state/focus.h"
#include <stdint.h>
#include "physics/routes/track_data.h"
struct ssx3_ai_paths;struct ssx3_player;struct ssx3_computer_rider;struct ssx3_mission_rider;
struct ssx3_renderer;struct ssx3_native_gameplay_state;struct ssx3_game_services_owner;
struct ssx3_player_human;struct ssx3_player_computer;
/*1AA30/1A470: actual DangerMan identifiers and its native free-list backing.
 * Other hazard data is reconstructed with its eventual game consumers; no
 * packed Xbox links or address identity survives in these allocations. */
struct ssx3_danger_secondary {int32_t identifier,severity;uint32_t references;struct ssx3_danger_secondary *next;};
struct ssx3_danger_hazard {float radius,lifetime,position[3];};
struct ssx3_danger_manager {
 struct ssx3_runtime_cancel frame_cancel;
 int32_t identifiers[64];uint32_t states[64];struct ssx3_danger_hazard hazards[64];
 struct ssx3_danger_secondary secondary[64],*free_list,*active;
 uint32_t count,group_count[6],group_state[6],group_timer[6],flags; /* +70C/+710, six stride-12 groups */
 uint32_t avalanche_count; /* Source +708; gameplay state, not a native loan. */
 unsigned avalanche_borrowers; /* Native nodes retain this owner for 137970. */
 int registration_error; /* native failure after Source slot publication, cleared by 1A470 */
 unsigned frame_stage,frame_slot,frame_index,frame_remaining; /* resumable native 1AA80 */
 struct ssx3_gameplay_world *frame_world; /* native World loan while paused */
 struct ssx3_grid_actor_process *frame_actors;
 struct ssx3_grid_world *frame_grid;
 struct ssx3_grid_dynamic_object_pool *frame_dynamic;
 void *context;
};
struct ssx3_player_reset_services;struct ssx3_player_lifecycle_inputs;
struct ssx3_native_game_action_owner;struct ssx3_native_file_channel;
struct ssx3_course_input_controller;struct ssx3_native_ui_controller;
struct ssx3_player_manager;
#include "player/physics/step_time.h"
#include "replay/player_domain_timing.h"
#include "frontend/ui/input.h"
#include "player/presentation/menu_physics_pose.h"
struct ssx3_native_control_snapshot;
struct ssx3_player_step {
 struct ssx3_player_step_time time;
 uint64_t cutoff_ns,deadline_sequence;
 struct ssx3_native_physics_stamp stamp;
 struct ssx3_menu_physics_pose poses[6];struct ssx3_menu_mesh_scene *pose_scenes[6];
 struct {const struct ssx3_native_ui_controller *binding;struct ssx3_native_ui_controller captured;struct ssx3_native_control_snapshot *snapshot;} inputs[6];
 unsigned stage,index,count,frame_active,executing,fresh_queries;int error;uint32_t tick;uint64_t contact_sequence;
 struct ssx3_player_manager *manager;struct ssx3_player *roster[6],*players[6],*humans[2],*computers[5],*computer_actors[5];
 struct ssx3_mission_rider *mission;int32_t player_count,human_count,computer_count,computer_actor_count,mission_count;
};
struct ssx3_player_manager {
 struct ssx3_player_manager_cancellations cancellations;
 struct ssx3_player_computer_receipt computer_receipts[6];
 struct ssx3_player_ground_receipt ground_receipts[6];
 struct ssx3_native_actor_operation *frame_operation;
 unsigned frame_executing,contact_dispatching,physics_tick_present;
 uint32_t last_physics_tick;uint64_t contact_sequence,contact_completed,physics_generation;
 uint64_t physics_epoch,physics_steps,physics_since_legacy;
 uint64_t literal_inputs_cancelled,deferred_controls_cancelled;
 struct ssx3_player_domain_timing domain_timing;
 struct { unsigned active,stage,index,phase,count,prefix_done,paused,domain,physics_only,pose_proven,pose_boundary,animation_selected,step_rate,error_cleanup; uint64_t pose_count; int error; uint32_t tick; const void *domain_owner; struct ssx3_player *roster[6]; } frame;
 struct ssx3_player *players[6],*humans[2];
 struct ssx3_player_human *owned_humans[2];
 /* Native common views supplied by concrete AI constructors. Script target
  * resolution needs the real Player, not a derived-layout cast/getter stub. */
 struct ssx3_player *computers[5],*computer_actors[5];
 struct ssx3_player_computer *owned_computers[5],*owned_computer_actors[5];
 struct {unsigned kind,stage;int32_t first_count,first_total,next,remaining,character;int failure,cleanup_error;} phase_construct;
 unsigned phase_retire_kind,phase_retire_index;int phase_retire_error;const void *phase_retire_owner;
 unsigned shutdown_stage,shutdown_index;int shutdown_error;
 /* Native continuation for12710/11E30, not Source state. */
 unsigned course_reset_stage,course_reset_index,course_reset_kind;int course_reset_error;const void *course_reset_owner;struct ssx3_sound_cancel_outcome course_reset_out;
 unsigned transition_reset_stage; const void *transition_reset_owner; /* native 13980 continuation */
 int32_t source_90;unsigned phase_rebuild_stage,phase_append_stage,mission_construct_running,mission_retire_running;const void *mission_retire_owner,*mission_construct_owner,*phase_rebuild_owner;struct ssx3_game_services_owner *mission_construct_services,*phase_rebuild_services;unsigned phase_rebuild_pending,phase_rebuild_running,phase_construction_cancel_running;int phase_rebuild_error;struct ssx3_sound_cancel_outcome phase_rebuild_out;
 struct ssx3_mission_rider *mission_riders[1];
 struct {
  unsigned stage,error_is_cleanup;int error,cleanup_error;int32_t selection;
  struct ssx3_mission_rider *owner;
  struct ssx3_course_input_controller *input_loan;
  struct ssx3_native_ui_controller *input;
 } mission_construct; /* native127E0 continuation; not a published Mission */
 int32_t player_count,human_count,computer_count,computer_actor_count,mission_count;
 uint8_t computer_active,computer_actor_active,mission_active;
 uint8_t state_flag_15,state_flag_8c; /* Source +15/+8C; D4C50 writes these. */
 int32_t state,previous_state,current_phase,previous_phase;
 int32_t source_20,source_24; /*D0D6B/D0D89 actual participants. */
 int vibration_error;
 int32_t ranking_kind; /*Source+74, constructed0 by13780. */
 const char *state_name;
 struct ssx3_player_focus_list *focus;
 struct ssx3_danger_manager *danger;
 struct ssx3_player_animation_source animation;
 struct ssx3_native_gameplay_state *gameplay;
 struct ssx3_ai_paths *ai_paths; /* Actual singleton binding. */
 unsigned ai_paths_world_borrowers,actor_registry_borrowers,sound_start_borrowers;
 uint32_t tick; /* Actual live PlayerManager+0C, not renderer frame count. */
 int32_t state_ticks; /*+10; real state-time producer remains in manager update. */
 int32_t state_three_field_b4; /* Source state3 +4, cleared by 15600. */
 int32_t source_18,source_1c; /* 12710 reset. */
 uint8_t trace_race,trace_finish;
 uint8_t state_flag_14,state_flag_8d; /* 13860 reset. */
 unsigned state3_prefix_stage;int state3_prefix_error,proximity_failure;
 struct ssx3_native_sound_context *proximity_rank_launch,*proximity_queue_evict;
 struct {unsigned stage,index,phase;int error;} state3_preframe;
 struct {unsigned stage,index;int error;} state3_input;
 struct {unsigned stage,index;int error;} state3_control;
 struct {unsigned stage,index;int error;} state3_animation;
 struct ssx3_player_step state3_pose_frame;
 struct {unsigned stage,index;int error;} state3_effect_frame;
 struct {unsigned stage,index,query_active,aborting;int error;struct ssx3_sound_cancel_outcome cancel;} state3_post_effects;
 struct {unsigned stage,index;int error;} state3_wake_frame;
 struct {unsigned stage,index;int error;} state3_spark_frame;
 struct {unsigned active,phase,index,count;int error;struct ssx3_player *roster[6];} state3_physics_effects;
 struct {unsigned stage;int error;} state3_through_physics_effects;
 struct {unsigned stage,index,finish_stage;uint8_t finish_speech;int error; float nearest[4],separation,travelled;
  uint32_t previous_count,region_index,threshold_index;float previous_remaining;
  struct ssx3_player_track_region previous_regions[12];} state3_course_progress;
 /* Native continuation for the source 13860/139C0 load, including a
  * constructed Human published in players[] before its synchronous load. */
 struct {unsigned stage,index,count,cancelling;int failure,cleanup_error;int32_t controller;
  const struct ssx3_player_reset_services *reset;
  const struct ssx3_player_lifecycle_inputs *parents;
  struct ssx3_native_game_action_owner *actions;
  struct ssx3_animation_runtime *runtime;
  struct ssx3_native_file_channel *files;const int *priority;
 } populated_init;
 unsigned empty_init_complete;int empty_init_failure,empty_frame_failure; /* native operation admission. */
 unsigned constructed;
 int construction_error;
};
/*13780 initializes actual owned Focus/Danger objects, not any Player or
 * readiness. Fresh storage is zero-initialized by the native owning caller. */
int ssx3_player_manager_construct(struct ssx3_player_manager *,struct ssx3_native_gameplay_state *);
int ssx3_player_manager_draw(struct ssx3_player_manager *);
void ssx3_player_shadow_reset_view(struct ssx3_renderer *);
int ssx3_player_manager_close(struct ssx3_player_manager *);
/*14030 initializes actual six-way relations after Player publication. The
 *full manager load/sensing caller remains distinct. */
int ssx3_player_manager_initialize_proximity(struct ssx3_player_manager *);
/*13110/13190 on the real computer/computer-actor arrays. Reads the real renderer
 * frame; this does not advance a process or Player clock. */
int ssx3_player_manager_clear_frame_gate(struct ssx3_player_manager *,int actors);
int ssx3_player_manager_course_reset_inputs(struct ssx3_player_manager *,struct ssx3_player_reset_services *);
int ssx3_player_manager_commit_and_reset_metrics(struct ssx3_player_manager *,struct ssx3_game_services_owner *,unsigned *,unsigned *);
/* 13930 (ranking=0) / 13940 (ranking=1), real 12710 and optional 11E30. */
int ssx3_player_manager_reset_for_course(struct ssx3_player_manager *,struct ssx3_game_services_owner *,int ranking);
int ssx3_player_manager_reset_for_course_owned_continue(struct ssx3_player_manager *,struct ssx3_game_services_owner *,int,const void *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_manager_cancel_course_reset_owned_continue(struct ssx3_player_manager *,const void *,struct ssx3_sound_cancel_outcome *);
/* 12710(1), called after 13980's Focus/Danger and manager-state writes. */
int ssx3_player_manager_reset_all_for_transition(struct ssx3_player_manager *,struct ssx3_game_services_owner *);
int ssx3_player_manager_reset_all_for_transition_attempt(struct ssx3_player_manager *,struct ssx3_game_services_owner *,int *pending);
/* 13980(3), including actual Focus/Danger clear and 12710(1). */
int ssx3_player_manager_transition_reset(struct ssx3_player_manager *,struct ssx3_game_services_owner *);
int ssx3_player_manager_transition_reset_attempt(struct ssx3_player_manager *,struct ssx3_game_services_owner *,int *);
int ssx3_player_manager_transition_reset_owned_attempt(struct ssx3_player_manager *,struct ssx3_game_services_owner *,const void *,int *);
/* Join any real reset abort before releasing the owning Script/World. */
int ssx3_player_manager_cancel_course_reset(struct ssx3_player_manager *);
/* 11360: run 26910 once on the first not-yet-loaded Player. */
int ssx3_player_manager_load_first_pending(struct ssx3_player_manager *);
int ssx3_player_manager_players_loaded(const struct ssx3_player_manager *,int *ready);
int ssx3_player_manager_frame_gate_ready(const struct ssx3_player_manager *,int actor,int *ready);
int ssx3_player_manager_retire_computers_for_phase(struct ssx3_player_manager *,int actor);
struct ssx3_game_services_owner;
int ssx3_player_manager_rebuild_computers(struct ssx3_player_manager *,struct ssx3_game_services_owner *);
int ssx3_player_manager_rebuild_computers_owned_continue(struct ssx3_player_manager *,struct ssx3_game_services_owner *,const void *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_manager_cancel_phase_construction_owned_continue(struct ssx3_player_manager *,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_manager_append_actors(struct ssx3_player_manager *,struct ssx3_game_services_owner *,int32_t target);
/* Native error cleanup for an interrupted 13C60/12910 constructor batch.
 * A nonzero return may accompany completion when a consumed destructor
 * reports a diagnostic; phase_construct.kind==0 is the consumed receipt. */
int ssx3_player_manager_cancel_phase_construction(struct ssx3_player_manager *);
int ssx3_player_manager_set_ranking(struct ssx3_player_manager *,int32_t);
void ssx3_player_manager_bind_state(struct ssx3_player_manager *,int32_t);
void ssx3_player_manager_set_state(struct ssx3_player_manager *,int32_t);
uint32_t ssx3_player_manager_tick(const struct ssx3_player_manager *);
/*139C0's loaded-Human publication/ownership transfer only, not the remaining
 * selection/setup, replay codec or full manager load coordinator. */
int ssx3_player_manager_adopt_human(struct ssx3_player_manager *,struct ssx3_player_human **);
/* Retire the last published Human through its real resumable destructor. */
int ssx3_player_manager_shutdown_roster(struct ssx3_player_manager *,struct ssx3_game_services_owner *,struct ssx3_native_file_channel *);
int ssx3_player_manager_retire_human(struct ssx3_player_manager *,unsigned);
/*127E0. A partial constructor retains its real child and error until abort.
 * No Mission/common roster publication is fabricated before the Source writes. */
int ssx3_player_manager_construct_mission(struct ssx3_player_manager *,struct ssx3_game_services_owner *,int *completed);
int ssx3_player_manager_construct_mission_owned(struct ssx3_player_manager *,struct ssx3_game_services_owner *,const void *,int *,int *);
int ssx3_player_manager_construct_mission_owned_progress(struct ssx3_player_manager *,struct ssx3_game_services_owner *,const void *,int *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_manager_construct_mission_abort_owned_continue(struct ssx3_player_manager *,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_manager_construct_mission_abort(struct ssx3_player_manager *);
int ssx3_player_manager_retire_mission(struct ssx3_player_manager *);
int ssx3_player_manager_update_vibration(struct ssx3_player_manager *);
struct ssx3_sound_cancel_outcome;
int ssx3_player_manager_cancel_course_reset_continue(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *);
struct ssx3_sound_cancel_outcome;
int ssx3_player_manager_cancel_phase_construction_continue(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_manager_retire_computers_for_phase_continue(struct ssx3_player_manager *,int,struct ssx3_sound_cancel_outcome *);
int ssx3_player_manager_retire_computers_for_phase_owned_continue(struct ssx3_player_manager *,int,const void *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_manager_retire_computers_for_phase_join_owned_continue(struct ssx3_player_manager *,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_manager_construct_mission_abort_continue(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_manager_retire_mission_continue(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_manager_retire_mission_owned_continue(struct ssx3_player_manager *,const void *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_manager_retire_mission_join_owned_continue(struct ssx3_player_manager *,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_manager_shutdown_roster_continue(struct ssx3_player_manager *,struct ssx3_game_services_owner *,struct ssx3_native_file_channel *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_manager_retire_human_continue(struct ssx3_player_manager *,unsigned,struct ssx3_sound_cancel_outcome *);
#endif
