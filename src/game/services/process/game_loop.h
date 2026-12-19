#ifndef SSX3_NATIVE_GAME_LOOP_H
#define SSX3_NATIVE_GAME_LOOP_H
#include "input/process_input.h"
#include "services/process/process_callbacks.h"
#include <stdint.h>
#include <stdatomic.h>
struct ssx3_native_game_state;
/* These are the source game's actual virtual state methods. The state owns its
 * task until the execution manager really retires the pending work. */
/* ready/draw return the original low-byte value. Destroy reports whether
 * it actually consumed the owner even if a later native cleanup failed. */
struct ssx3_native_game_state_result {int native_error;unsigned char value,consumed,stopped;};
struct ssx3_native_game_state_timing_result {int native_error;unsigned completed,pending;};
enum ssx3_native_game_deadline_mode {SSX3_DEADLINE_NONE,SSX3_DEADLINE_PHYSICS,SSX3_DEADLINE_REPLAY_STEP,SSX3_DEADLINE_REPLAY_ROW,SSX3_DEADLINE_STARTING,SSX3_DEADLINE_SEEDED,SSX3_DEADLINE_SUSPENDED};
struct ssx3_native_game_state_ops {
 struct ssx3_native_game_state_result (*destroy)(struct ssx3_native_game_state *);
 struct ssx3_native_game_state_result (*stop)(struct ssx3_native_game_state *);
 struct ssx3_native_game_state_result (*ready)(struct ssx3_native_game_state *);
 struct ssx3_native_game_state_result (*start)(struct ssx3_native_game_state *);
 struct ssx3_native_game_state_result (*update)(struct ssx3_native_game_state *);
 struct ssx3_native_game_state_result (*draw)(struct ssx3_native_game_state *);
 int (*deadline)(struct ssx3_native_game_state *,uint64_t *,int *,uint64_t *);
 struct ssx3_native_game_state_timing_result (*physics)(struct ssx3_native_game_state *);
 int (*present)(struct ssx3_native_game_state *,uint64_t *,int *);
};
struct ssx3_native_game_state {
 struct ssx3_native_execution_task task;
 const struct ssx3_native_game_state_ops *ops;
 /* Borrowed from the actual process callback owner before task submission.
  * This designates the Source owner; the load task executes on its own worker.
  * The process actor outlives this state and any partial-error cleanup. */
 struct ssx3_native_actor *source_actor;
};
struct ssx3_native_game_transition {
 _Atomic float value,previous,target,duration,reference_target,delta,inverse_duration;
 _Atomic uint32_t start_frame;
};
int ssx3_native_game_transition_update(struct ssx3_native_game_transition *,_Atomic uint32_t *,_Atomic float *,int *native_error);
void ssx3_native_game_transition_begin(struct ssx3_native_game_transition *,float duration);
void ssx3_native_game_transition_set_target(struct ssx3_native_game_transition *,float,_Atomic uint32_t *);
struct ssx3_native_game_loop {
 struct ssx3_native_first_state_process *frontend;
 struct ssx3_native_process_input *input;
 struct ssx3_native_execution_manager *execution;
 struct ssx3_process_callbacks *callbacks;
 struct ssx3_native_game_state *current,*next;
 struct ssx3_native_game_transition transition;
 _Atomic uint32_t game_updates;
 int32_t frequency,max_updates;
 float scale,rate,rate_weight;_Atomic float tick_interval;
 unsigned char draw_policy;
 uint32_t mode;
 /* Borrowed host-close fact, owned by the title through worker retirement. */
 const atomic_int *host_close;
 unsigned host_cancelled;
 void (*input_sample_observer)(void *);
 void *input_sample_observer_context;
 void (*input_observer)(void *);
 void *input_observer_context;
};
/* Constructs the real source transition and enters its real loop. The owner
 * supplies already-loaded game states, shared process callbacks, and the
 * source input/execution owner. This is inactive until its transition and
 * source game-state owners are linked and independently reviewed. */
int ssx3_native_game_loop_init(struct ssx3_native_game_loop *,struct ssx3_native_process_input *,struct ssx3_process_callbacks *);
int ssx3_native_game_loop_attach_execution(struct ssx3_native_game_loop *);
int ssx3_native_game_loop_begin(struct ssx3_native_game_loop *,struct ssx3_native_game_state *,int *native_error);
int ssx3_native_game_loop_frame(struct ssx3_native_game_loop *,int *running,int *native_error);
int ssx3_native_game_loop_run(struct ssx3_native_game_loop *,struct ssx3_native_game_state *,int *native_error);
#endif
