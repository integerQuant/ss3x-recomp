#ifndef SSX3_NATIVE_WSCRIPT_PROCESS_H
#define SSX3_NATIVE_WSCRIPT_PROCESS_H
#include "services/process/runtime_cancel.h"
#include "gameplay/metrics/metrics.h"
#include "scripts/world/program.h"
enum ssx3_wscript_event_kind {SSX3_WSCRIPT_OBJECT=0x70000,SSX3_WSCRIPT_JUMP=0x70001,SSX3_WSCRIPT_LAND=0x70002,
 SSX3_WSCRIPT_TRICK=0x70003,SSX3_WSCRIPT_WIPEOUT=0x70004,SSX3_WSCRIPT_PLAYER_RESET=0x70005};
struct ssx3_wscript_event {enum ssx3_wscript_event_kind kind;union {struct ssx3_rider_trick_code trick;uint32_t object_handle;} value;};
/*167D30 queue subowner. Mission/VM construction and dispatch remain separate;
 * enqueue never fabricates delivery or discards an unhandled event. */
struct ssx3_grid_script_actor_services;struct ssx3_native_game_process_context;struct ssx3_native_gameplay_state;
struct ssx3_game_world_map_process;struct ssx3_grid_object;struct ssx3_player_impact;struct ssx3_world_contact;
struct ssx3_wscript_process {
struct ssx3_runtime_cancel course_initialize_cancel,course_restart_cancel;
  struct ssx3_runtime_cancel frame_cancel,challenge_failure_cancel;struct ssx3_wscript_event events[32];int32_t event_count;
 struct {int32_t read,write;struct {int32_t id,request,selection;} entries[16];} challenge_messages;
 unsigned challenge_ui_abort_active;int challenge_ui_abort_operation_error,challenge_ui_abort_cleanup_error;struct ssx3_ui_context *challenge_ui_abort_context;
 int challenge_ui_error;unsigned challenge_ui_stage,challenge_ui_stack_pending; /* retained native CBE60 continuation */
 int32_t challenge_ui_id,challenge_ui_selection;
 struct {unsigned stage,selection_owned;int error;int32_t id,selection,previous;struct ssx3_wscript_mission_node *node;} challenge_failure;
 struct {struct ssx3_native_sound_context *sound;struct ssx3_player_manager *manager;unsigned stage;int error;uint8_t quiet;} cancel_sound;
 struct {unsigned stage,preview;int32_t identifier;int error;} playback_request;
 int32_t frame_transition,frame_transition_subject;int frame_transition_error;unsigned frame_transition_stage;uint8_t frame_flags[5],frame_constructed;
 int32_t frame_flag_arguments[5][2]; /* 165D30..165DB0, live until next frame clear. */
 size_t frame_transition_section,frame_transition_record;
 int32_t frame_transition_saved_player;unsigned frame_transition_player_owned;
 struct {struct ssx3_wscript_event events[32];int32_t count,index;unsigned active,stage;int error;
  struct ssx3_wscript_mission_node *node,*next;} mission_frame;
 const struct ssx3_rider_trick_code *current_trick; /* Source +2A0, synchronous event payload */
 struct ssx3_game_world_map_process *map_process; /* Source +3D0 owner. */
 struct ssx3_grid_object *current_object; /* synchronous Source +294. */
 int32_t selected_player;const struct ssx3_player_impact *current_impact;const struct ssx3_world_contact *current_contact;
 unsigned actor_borrowers,paired_scope_borrowers,object_stop_borrowers;
 unsigned paired_section_borrowers[50];
 /* Synchronous native-dispatch loan; never outlives the invoking VM call. */
 const void *vm_native_owner;uint64_t vm_native_generation,vm_native_sequence;
 /* Native continuation for 167F50/166D80, retaining real partial effects. */
 const void *course_reset_owner;struct ssx3_native_game_process_context *course_reset_process;unsigned course_reset_kind,course_reset_pending,course_reset_clear_owned,course_reset_running;struct ssx3_sound_cancel_outcome course_reset_out;
 unsigned course_reset_stage;size_t course_reset_section,course_reset_record;int course_reset_error;unsigned course_exit_stage;size_t course_exit_section,course_exit_record;int course_exit_error;
 int32_t challenge_reset_selector,challenge_reset_value,challenge_reset_count,challenge_reset_values[64],course_reset_saved_player;
 unsigned challenge_enter_stage;size_t challenge_enter_section,challenge_enter_record;int challenge_enter_error;
 int native67_error;
 int collectible_error; /* partial 167930 effects remain terminal until course reset */
 const struct ssx3_grid_script_actor_services *actor_services;
 struct ssx3_wscript_program_catalog programs;size_t vm_depth;
 struct ssx3_wscript_vm_continuation *vm_continuation;unsigned vm_can_suspend;
 struct ssx3_wscript_mission_node *mission_standby,*mission_active,*mission_pending;
 int32_t mission_selector;
 struct ssx3_wscript_mission_node *mission_current;
 struct ssx3_wscript_mission_child *mission_child_current;};
/* 167F50/166D80: actual section/map/mission reset and section programs. */
int ssx3_wscript_course_initialize_owned_continue(struct ssx3_wscript_process *,struct ssx3_native_game_process_context *,const void *,unsigned,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_wscript_course_initialize_owned_abort_continue(struct ssx3_wscript_process *,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_wscript_course_restart_owned_abort_continue(struct ssx3_wscript_process *,struct ssx3_native_gameplay_state *,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_wscript_course_restart_programs_owned(struct ssx3_wscript_process *,const void *);
int ssx3_wscript_course_finish_exit_owned(struct ssx3_wscript_process *,const void *);
int ssx3_wscript_course_initialize(struct ssx3_wscript_process *,struct ssx3_native_game_process_context *);
int ssx3_wscript_course_initialize_lists(struct ssx3_wscript_process *,struct ssx3_native_game_process_context *);
int ssx3_wscript_course_initialize_finish(struct ssx3_wscript_process *,struct ssx3_native_game_process_context *);
int ssx3_wscript_course_restart_abort(struct ssx3_wscript_process *,struct ssx3_native_gameplay_state *);
int ssx3_wscript_course_restart_programs(struct ssx3_wscript_process *);
int ssx3_wscript_course_initialize_abort(struct ssx3_wscript_process *);
int ssx3_wscript_course_destroy_missions(struct ssx3_wscript_process *);
int ssx3_wscript_course_enter_challenges_owned(struct ssx3_wscript_process *,struct ssx3_native_gameplay_state *,const void *);
int ssx3_wscript_course_enter_challenges(struct ssx3_wscript_process *,struct ssx3_native_gameplay_state *);
int ssx3_wscript_course_exit_programs(struct ssx3_wscript_process *);
/* Final native continuation stores at the real Source course exit. */
int ssx3_wscript_course_finish_exit(struct ssx3_wscript_process *);
/* 166940: retire a real category after its earlier consumers. */
int ssx3_wscript_retire_category(struct ssx3_wscript_process *,uint32_t);
/* Retained VM/caller cursors must be joined before parent retirement. */
int ssx3_wscript_continuation_busy(const struct ssx3_wscript_process *);
int ssx3_wscript_bind_map(struct ssx3_wscript_process *,struct ssx3_game_world_map_process *);
int ssx3_wscript_unbind_map(struct ssx3_wscript_process *);
int ssx3_wscript_bind_actor_services(struct ssx3_wscript_process *,const struct ssx3_grid_script_actor_services *);
int ssx3_wscript_unbind_actor_services(struct ssx3_wscript_process *);
int ssx3_wscript_actor_acquire(struct ssx3_wscript_process *);
int ssx3_wscript_actor_release(struct ssx3_wscript_process *);
/* 1671E0: actual lane-5 lookup; selected programs retain the VM guard. */
int ssx3_wscript_execute_object_lane1(struct ssx3_wscript_process *,struct ssx3_grid_object *);
int ssx3_wscript_execute_selected(struct ssx3_wscript_process *,uint32_t);
int ssx3_wscript_execute_object_lane5(struct ssx3_wscript_process *,struct ssx3_grid_object *);
int ssx3_wscript_hud_height(struct ssx3_wscript_process *,struct ssx3_native_gameplay_state *,float *);
void ssx3_wscript_process_initialize_queue(struct ssx3_wscript_process *);
struct ssx3_grid_world;
/* 1680F0: complete frame for the currently backed empty-mission and no
 * transition domain. Other domains refuse before changing the event queue. */
int ssx3_wscript_process_frame(struct ssx3_wscript_process *,struct ssx3_grid_world *);
int ssx3_wscript_process_frame_abort(struct ssx3_wscript_process *);
int ssx3_wscript_process_frame_abort_continue(struct ssx3_wscript_process *,struct ssx3_sound_cancel_outcome *);
struct ssx3_player;struct ssx3_world_contact;struct ssx3_player_impact;struct ssx3_native_gameplay_state;
int ssx3_wscript_object_collision(struct ssx3_wscript_process *,struct ssx3_player *,const struct ssx3_world_contact *,const struct ssx3_player_impact *,struct ssx3_native_gameplay_state *);
int ssx3_wscript_process_enqueue_object(struct ssx3_wscript_process *,uint32_t);
int ssx3_wscript_process_enqueue_trick(struct ssx3_wscript_process *,const struct ssx3_rider_trick_code *);
int ssx3_wscript_process_enqueue_player_reset(struct ssx3_wscript_process *);
/*165640/165670:168840/169040 dispatch cases1/2 pass no payload to
 * their real VM methods. The two stale producer stack words are not game data. */
int ssx3_wscript_process_enqueue_jump(struct ssx3_wscript_process *);
int ssx3_wscript_process_enqueue_land(struct ssx3_wscript_process *);
/*1656D0:169040 case4 invokes the actual no-argument method+28. */
int ssx3_wscript_process_enqueue_wipeout(struct ssx3_wscript_process *);
int ssx3_wscript_course_initialize_abort_continue(struct ssx3_wscript_process *,struct ssx3_sound_cancel_outcome *);
int ssx3_wscript_course_restart_abort_continue(struct ssx3_wscript_process *,struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
#endif
