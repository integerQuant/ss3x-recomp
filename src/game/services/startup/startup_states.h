#ifndef SSX3_NATIVE_STARTUP_STATES_H
#define SSX3_NATIVE_STARTUP_STATES_H
#include "services/process/game_loop.h"
struct ssx3_native_process_startup;
struct ssx3_native_first_state_process;
struct ssx3_native_game_start_services;
/* Borrowed genuine process owners. The context and all three objects remain
 * alive through both loading states, their worker, and partial-error cleanup.
 * The process Source actor serializes state and loop publication; E2170 runs
 * only on the execution manager's real worker. */
struct ssx3_native_startup_state_context {
 struct ssx3_native_process_startup *startup;
 struct ssx3_native_first_state_process *frontend;
 struct ssx3_native_game_start_services *services;
};
/* Actual D7730 draw body shared by the real startup and loading predecessors. */
struct ssx3_native_game_state_result ssx3_native_startup_state_draw(struct ssx3_native_startup_state_context *);
/* Actual E1A40 publication, shared by startup and frontend loading. */
int ssx3_native_startup_frontend_publish(struct ssx3_native_startup_state_context *,int *native_error);
/* D7AB0 allocation/constructor only. This does not submit a task, run a
 * startup harness or choose another entry. The actual process caller gives
 * the result to its original game-loop entry. Leave inactive until the
 * concrete E2170 service body and first-state methods are complete. */
int ssx3_native_prestart_construct(struct ssx3_native_game_state **,
 struct ssx3_native_startup_state_context *,int *native_error);
#endif
