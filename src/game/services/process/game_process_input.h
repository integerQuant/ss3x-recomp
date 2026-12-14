#ifndef SSX3_NATIVE_GAME_PROCESS_INPUT_H
#define SSX3_NATIVE_GAME_PROCESS_INPUT_H
#include "services/process/game_loop.h"
#include "services/process/execution_manager.h"
#include "services/process/process_services.h"
#include "services/game/game_action_owner.h"
/* The game process owns this object across the original engine/input phases.
 * Renderer, assets, and other E1BA0/E1FB0 operations still run at their real
 * positions between these phases. Zero-initialize it before startup. It is
 * not a standalone game entry. */
struct ssx3_native_game_process_input {
 ssx3_startup_native_graphics *graphics;
 struct ssx3_native_process_services *services;
 struct ssx3_native_process_input *input;
 struct ssx3_native_game_loop loop;
 struct ssx3_native_game_action_owner actions;
 unsigned replay_published,controls_prepared,controls_open,replay_retired,session_detached,native_failure,run_completed;
 int retirement_error;
};
struct ssx3_native_game_process_input_result {
 int native_error;
 struct ssx3_native_input_lifecycle_outcome input_lifecycle;
 struct ssx3_native_execution_retirement worker_retirement;
 ssx3_native_graphics_outcome lifecycle;
 struct ssx3_native_process_input_outcome input;
 struct ssx3_native_file_result action_file;
};
int ssx3_native_game_process_engine_start(struct ssx3_native_game_process_input *,ssx3_startup_native_graphics *,struct ssx3_native_process_services *,struct ssx3_native_game_process_input_result *);
int ssx3_native_game_process_replay_open(struct ssx3_native_game_process_input *,uint32_t,uint32_t,uint32_t,struct ssx3_native_game_process_input_result *);
int ssx3_native_game_process_controls_prepare(struct ssx3_native_game_process_input *,struct ssx3_native_game_process_input_result *);
int ssx3_native_game_process_controls_open(struct ssx3_native_game_process_input *,struct ssx3_native_execution_task *,const int32_t *live_priority,struct ssx3_native_game_process_input_result *);
int ssx3_native_game_process_run(struct ssx3_native_game_process_input *,struct ssx3_native_game_state *,struct ssx3_native_game_process_input_result *);
/* Native-failure recovery may stop and join the actual worker before owner
 * teardown; on the ordinary path the timer stays live through E1FB0. */
int ssx3_native_game_process_abort_workers(struct ssx3_native_game_process_input *,struct ssx3_native_game_process_input_result *);
int ssx3_native_game_process_actions_close(struct ssx3_native_game_process_input *,struct ssx3_native_game_process_input_result *);
int ssx3_native_game_process_input_release(struct ssx3_native_game_process_input *,struct ssx3_native_game_process_input_result *);
int ssx3_native_game_process_engine_close(struct ssx3_native_game_process_input *,struct ssx3_native_game_process_input_result *);
#endif
