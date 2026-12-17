#ifndef SSX3_NATIVE_PRODUCTION_GAME_MODULE_H
#define SSX3_NATIVE_PRODUCTION_GAME_MODULE_H
struct ssx3_native_startup_state_context;
struct ssx3_native_gameplay_state;
int ssx3_gameplay_state_ready_to_stop(const struct ssx3_native_gameplay_state *);
#include "services/process/game_loop.h"
int ssx3_native_production_game_module_is(struct ssx3_native_game_state *);
/* Source-owned cancellation before or during activation. A queued/loading
 * module keeps its actual worker and backing until real completion/join;
 * start then observes the request. The flag remains until module consumption.
 * This neither cancels a worker task nor publishes a host-window close fact. */
int ssx3_native_production_game_module_cancel_activation(struct ssx3_native_game_state *);
struct ssx3_native_module_retirement_outcome { int operation_error,cleanup_error; unsigned completed; int frame_operation_error,other_operation_error; unsigned frame_host_cancelled; };
struct ssx3_native_game_state_result ssx3_native_production_game_module_abort_continue(struct ssx3_native_game_state *,struct ssx3_native_module_retirement_outcome *);
struct ssx3_native_game_state_result ssx3_native_production_game_module_abort(struct ssx3_native_game_state *);
/* E1A00 Source call. An allocation failure publishes NULL to process+74 and
 * loop.next, then still invokes the existing CDC90 owner. A partial failure
 * retains the queued module for the loop's real fatal cleanup. */
int ssx3_native_production_game_module_publish(struct ssx3_native_startup_state_context *);
#endif
