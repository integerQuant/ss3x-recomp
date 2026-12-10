#ifndef SSX3_NATIVE_PROCESS_STATE_RETIREMENT_H
#define SSX3_NATIVE_PROCESS_STATE_RETIREMENT_H
struct ssx3_native_game_process_input;
struct ssx3_native_first_state_process;
struct ssx3_native_game_state;
struct ssx3_native_execution_manager;
struct ssx3_native_process_state_retirement {
 struct ssx3_native_game_process_input *engine;
 struct ssx3_native_first_state_process *frontend;
 struct ssx3_native_execution_manager *execution;
 struct ssx3_native_game_state *current;
 unsigned stage,current_stopped,complete;
 int consumed_error,operation_error,cleanup_error;
 int module_frame_operation_error,module_other_operation_error;
 unsigned module_frame_host_cancelled;
};
int ssx3_native_process_state_retirement_continue(struct ssx3_native_process_state_retirement *,
 struct ssx3_native_game_process_input *,struct ssx3_native_first_state_process *,int *);
int ssx3_native_process_state_retirement_close(struct ssx3_native_process_state_retirement *);
#endif
