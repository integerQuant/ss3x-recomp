#ifndef SSX3_NATIVE_INPUT_ENGINE_H
#define SSX3_NATIVE_INPUT_ENGINE_H
#include "services/process/engine_tick.h"
#include <pthread.h>
#include <stdatomic.h>
#include "input/replay_input.h"
/* Process owns the live replay pointer and serializes replacement against the
 * actual timer worker. Native input failures retain their complete outcome. */
struct ssx3_native_input_engine {
 struct ssx3_native_engine_tick engine;
 struct ssx3_native_replay_input **current_replay;pthread_mutex_t *replay_lock;
 atomic_uint capture_admitted;
 struct ssx3_native_controller_result input_failure;
};
void ssx3_native_input_engine_init(struct ssx3_native_input_engine *,struct ssx3_native_replay_input **,pthread_mutex_t *);
/* Close admission before joining an actual in-flight sample. Timer/event
 * ownership remains live until the process stops its execution manager. */
void ssx3_native_input_engine_retire_capture(struct ssx3_native_input_engine *);
#endif
