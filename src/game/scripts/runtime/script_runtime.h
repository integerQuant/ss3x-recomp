#ifndef SSX3_NATIVE_SCRIPT_RUNTIME_H
#define SSX3_NATIVE_SCRIPT_RUNTIME_H
#include "scripts/runtime/script_arena.h"
#include "scripts/runtime/script_course.h"
#include "scripts/runtime/script_observer.h"
#include "scripts/runtime/script_scope.h"
#include "services/startup/startup_script_index.h"
#include "scripts/runtime/script_program_resource.h"
#include "player/state/script_markers.h"
#include <stdint.h>
#include <stdatomic.h>
struct ssx3_native_script_command;
struct ssx3_native_script_context;
struct ssx3_script_close_outcome;
struct ssx3_native_script_archive_slots;
struct ssx3_script_selection_services;
/* Program loaders publish native command definitions; no serialized offsets
 * or guest pointers survive in this task interface. */
struct ssx3_native_script_scope_definition {const struct ssx3_native_script_command *commands;size_t command_count;};
struct ssx3_native_script_program {const struct ssx3_native_script_scope_definition *scopes;uint8_t scope_count;};
struct ssx3_native_script_task_scope {const struct ssx3_native_script_scope_definition *definition;struct ssx3_script_program_scope *native_definition;struct ssx3_script_program_command *current_command;size_t command_index;struct ssx3_native_script_scope values;unsigned ready;};
struct ssx3_native_script_task {
 uint32_t index;
 int32_t script_id,control_a,control_b;
 float time_scale;
 const struct ssx3_native_script_program *program;
 struct ssx3_native_script_object *program_owner;
 struct ssx3_native_script_context *context;
 struct ssx3_native_script_task_scope *scopes;
 struct ssx3_native_script_lease scope_lease;
 uint8_t scope_count;
 float scheduled_time;
 unsigned scheduled_state; /* 0 idle/pending, 1 initializing, 3 running, 4 final update, 5 closing/retry */
 int32_t pause_count; /* F2680/F2690 task+2c nesting. */
 uint32_t pending_steps; /* F2430 task+38, wrapping INC. */
 unsigned updating,stop_requested,resetting; /* F28E0 callback and F2810 stop. */
 int scheduled_error,retire_operation_error,retire_cleanup_error;
 unsigned retiring,retire_running; /* Whole-task close has begun; only cleanup retry is admitted. */
 struct ssx3_native_script_task *next,*previous;
};
struct ssx3_native_script_descriptor {
 int32_t roles[3],view;
 struct ssx3_native_script_descriptor *next;
};
struct ssx3_native_script_context {
 struct ssx3_native_script_task *task;
 struct ssx3_native_script_descriptor *descriptor;
 uint32_t ordinal;
 unsigned active,started,cleanup_pending,source_ref,retire_phase,automatic_retirement,stopping;
 unsigned source_state; /* F3360 loaded 2, F3400 pending 3, F3790 running 4, paused 5. */
 uint8_t context_option,task_option;
 int32_t source_slot,pending_source_slot;
 int retire_error,retire_operation_error;
 int prepare_error; /* native failure after F3360/F3070 committed state */
 float pending_time_scale; /* F3500 context+18; transferred by F3070. */
 struct ssx3_native_script_task *retiring_task;
};
/* Source actor owns the F2EB0/F3950 task/pool domain. The complete F87E0
 * process script subsystem has additional native handler owners. */
struct ssx3_native_script_runtime {
 struct ssx3_native_startup_script_index index;
 struct ssx3_native_script_arena arena;
 struct ssx3_script_course course; /* F87E0 metadata and channel ownership. */
 struct ssx3_native_script_lease task_pool_lease;
 struct ssx3_native_script_task *tasks,*free_tasks,*active_tasks,*pending_task;
 struct ssx3_native_script_context contexts[16];
 struct ssx3_native_script_descriptor *descriptors,*free_descriptors;
 int channel_close_error,channel_close_operation_error;
 unsigned closing;int close_operation_error,close_cleanup_error;
 unsigned module_stage; /* F9DE0 partial construction; FB530 owns retirement. */
 unsigned module_key_active; /* F3D40 has not returned to F7AC0's sentinel store. */
 struct ssx3_native_script_observer_registry observers;
 struct ssx3_native_script_archive_slots *archives;
 struct ssx3_player_script_markers markers;
 const struct ssx3_script_selection_services *frame_services; /* synchronous callback loan */
 struct ssx3_native_file_channel *channel;
 _Atomic(int32_t) input_gate; /* F87E0+548, signed frame counter. */
 _Atomic(int32_t) execution_phase; /* F87E0+544: constructor2, FA1A0/F7FA0 writers. */
 unsigned initialized,slots_open;
 unsigned phase_borrowers; /* selected GameModule phase loan */
 unsigned world_marker_borrowers; /* World stream retains the marker table. */
 struct ssx3_native_gameplay_state *channel_owner; /* actual F9DE0 caller */
};
void ssx3_native_script_runtime_construct(struct ssx3_native_script_runtime *);
int ssx3_native_script_context_attach_task(struct ssx3_native_script_context *,struct ssx3_native_script_task *);
int ssx3_native_script_context_detach_task(struct ssx3_native_script_context *);
/* F75A0 loads the index first, then F2EB0 constructs the task arena and
 * count-sized slot table. Errors retain all previously acquired owners. */
int ssx3_native_script_runtime_open(struct ssx3_native_script_runtime *,struct ssx3_native_file_channel *,const int *live_priority,int *native_error);
/* F0A80/F2510: transfer a free task, allocate and initialize its native
 * program scopes, then link it active. Program ownership outlives the task. */
int ssx3_native_script_task_acquire(struct ssx3_native_script_runtime *,const struct ssx3_native_script_program *,struct ssx3_native_script_task **,int *native_error);
/* F0A80/F2510 over the published native program object. */
int ssx3_native_script_task_acquire_object(struct ssx3_native_script_runtime *,struct ssx3_native_script_object *,struct ssx3_native_script_task **,int *native_error);
/* F1C70/F1F00 for a task with the constructor-default observer owner.
 * Only handlers with their real attachment and update bodies are admitted. */
int ssx3_native_script_task_scope_begin(struct ssx3_native_script_runtime *,struct ssx3_native_script_task *,size_t scope_index,size_t command_index,int *native_error);
/* The Source actor holds its already-admitted live task through this call. */
int ssx3_native_script_task_scope_update(struct ssx3_native_script_task *,size_t scope_index,float time,float elapsed,unsigned char *animated,uint32_t *changed,int *native_error);
/* F3310/F0A60 component frame: caller is the real serialized frame owner.
 * Runs admitted task controls/frames, then checks pending contexts for
 * already-published objects. F8A10 publication is a separate Source call;
 * the FC0C0 enclosing module is not implemented. */
struct ssx3_character_process; struct ssx3_game_services_data; struct ssx3_render_world; struct ssx3_native_sound_context;
struct ssx3_script_selection_services {
 const struct ssx3_player_manager *players;
 const struct ssx3_character_process *characters;
 const struct ssx3_game_services_data *service_data;
 struct ssx3_render_world *render;
 struct ssx3_native_sound_context *sound;
};
/* Caller owns these real services throughout this serialized call and callbacks. */
int ssx3_native_script_runtime_frame(struct ssx3_native_script_runtime *,const struct ssx3_script_selection_services *,int *native_error);
/* F34D0/F8AE0 and F3310 under an enclosing channel frame's service loan. */
int ssx3_native_script_context_dispatch(struct ssx3_native_script_runtime *,unsigned,int *,int *);
int ssx3_native_script_runtime_frame_current(struct ssx3_native_script_runtime *,int *);
/* F2410 stores a Source task seek and clears queued single-steps. */
int ssx3_native_script_task_queue_seek(struct ssx3_native_script_task *,int32_t target,int *native_error);
/* F2430 queues one Source task single-step. */
int ssx3_native_script_task_queue_step(struct ssx3_native_script_task *,int *native_error);
/* F0E00/F2BE0: release admitted scope values in source order. */
struct ssx3_sound_cancel_outcome;
int ssx3_native_script_task_release_continue(struct ssx3_native_script_runtime *,struct ssx3_native_script_task *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_script_task_release(struct ssx3_native_script_runtime *,struct ssx3_native_script_task *,int *native_error);
/* Empty and partially initialized real owners can close. Active task,
 * context or registered-object teardown remains explicitly unadmitted until
 * its concrete script object handlers have been converted. */
int ssx3_native_script_runtime_close_continue(struct ssx3_native_script_runtime *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_script_runtime_close(struct ssx3_native_script_runtime *,int *native_error);
/* F3360 loaded-program branch, followed by F35xx actual retirement. The
 * real F87E0 archive-slot owner remains live across this context. */
struct ssx3_player_manager;
/* F8D90/F3360 acquires a descriptor and creates the loaded context.
 * F8E50/F3400 then writes the view and starts the task. */
int ssx3_native_script_prepare_loaded(struct ssx3_native_script_runtime *,const struct ssx3_player_manager *,size_t,const int32_t roles[3],struct ssx3_native_script_context **,int *);
/* FAD40/F3360: a missing program retains the real async archive request. */
int ssx3_native_script_prepare(struct ssx3_native_script_runtime *,const struct ssx3_player_manager *,size_t,const int32_t roles[3],struct ssx3_native_script_context **,int *);
/* F3070, invoked by F36E0 after completed publications have been pumped. */
int ssx3_native_script_context_poll(struct ssx3_native_script_runtime *,struct ssx3_native_script_context *,int *);
/* F3460 stops an active task without discarding its loaded context. */
int ssx3_native_script_context_stop_task(struct ssx3_native_script_runtime *,unsigned ordinal,int *native_error);
/* F3660/F3690 on an actual attached context task. */
int ssx3_native_script_context_pause(struct ssx3_native_script_runtime *,unsigned ordinal,int *native_error);
int ssx3_native_script_context_resume(struct ssx3_native_script_runtime *,unsigned ordinal,int *native_error);
/* F3500: result is Source acceptance; native_error reports ownership refusal. */
int ssx3_native_script_context_set_time_scale(struct ssx3_native_script_runtime *,unsigned ordinal,float rate,int *native_error);
int ssx3_native_script_selection_masks(const struct ssx3_script_selection_services *,const struct ssx3_native_script_descriptor *,uint32_t masks[21],int *);
int ssx3_native_script_start_loaded(struct ssx3_native_script_runtime *,struct ssx3_native_script_context *,int32_t view,uint8_t context_option,uint8_t task_option,int *);
void ssx3_native_script_retain_close_result(struct ssx3_native_script_runtime *,const struct ssx3_script_close_outcome *);
int ssx3_native_script_stop_loaded_continue(struct ssx3_native_script_runtime *,struct ssx3_native_script_context *,struct ssx3_script_close_outcome *);
int ssx3_native_script_stop_loaded(struct ssx3_native_script_runtime *,struct ssx3_native_script_context *,int *);
#endif
