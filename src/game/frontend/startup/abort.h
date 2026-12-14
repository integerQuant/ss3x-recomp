#ifndef SSX3_NATIVE_FIRST_STATE_ABORT_H
#define SSX3_NATIVE_FIRST_STATE_ABORT_H
#include "services/process/game_loop.h"
struct ssx3_native_first_state;
/* Source-only fatal-process teardown after the actual loading worker joined.
 * Retains the state and its exact partial owners on failure. Partial audio
 * loading remains owned by the enclosing sound process until its close. */
struct ssx3_native_game_state_result ssx3_native_first_state_abort_for_process_close(
 struct ssx3_native_first_state *);
#endif
