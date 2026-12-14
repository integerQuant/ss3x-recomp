#ifndef SSX3_NATIVE_EXECUTION_MANAGER_H
#define SSX3_NATIVE_EXECUTION_MANAGER_H
#include "services/process/engine_tick.h"
#include "services/process/timer_service.h"
#include <stdint.h>
struct ssx3_native_execution_manager;
struct ssx3_native_actor;
/* The actual task owner initializes native_error to zero; a failed native
 * operation records its real error before the worker publishes completion. */
struct ssx3_native_execution_task {void (*run)(struct ssx3_native_execution_task *);int native_error;};
/* Owner supplies its live engine and one shared timer service. Task objects
 * stay live until the real worker completes and acknowledges them. */
int ssx3_native_execution_manager_open(struct ssx3_native_execution_manager **,struct ssx3_native_timer_service *,struct ssx3_native_engine_tick *,int32_t frequency,int *native_error);
/* Execute a real native resource operation on its Source owner. Source may
 * call directly; only this manager's currently running worker task can post.
 * The actual task and context stay alive until Source has returned. */
int ssx3_native_execution_manager_call_source(struct ssx3_native_execution_manager *,void (*)(void *),void *,int *native_error);
int ssx3_native_execution_manager_service_callback(struct ssx3_native_execution_manager *,int *native_error);
int ssx3_native_execution_manager_submit(struct ssx3_native_execution_manager *,struct ssx3_native_execution_task *,int *native_error);
struct ssx3_native_execution_task *ssx3_native_execution_manager_pending(struct ssx3_native_execution_manager *);
/* True only on this manager's worker during this exact task's real run. */
int ssx3_native_execution_manager_is_running_task(struct ssx3_native_execution_manager *,const struct ssx3_native_execution_task *);
/* True after Source begins genuine worker shutdown. */
int ssx3_native_execution_manager_stopping(struct ssx3_native_execution_manager *);
/* Borrowed only within the exact worker task run; never retain past return. */
struct ssx3_native_actor *ssx3_native_execution_manager_task_actor(struct ssx3_native_execution_manager *,const struct ssx3_native_execution_task *);
int ssx3_native_execution_manager_status(struct ssx3_native_execution_manager *);
int ssx3_native_execution_manager_wait(struct ssx3_native_execution_manager *,int *native_error);
enum ssx3_native_execution_wait_reason {SSX3_EXECUTION_WAIT_ACK,SSX3_EXECUTION_WAIT_DEADLINE,SSX3_EXECUTION_WAIT_CANCELLED};
int ssx3_native_execution_manager_wait_until(struct ssx3_native_execution_manager *,uint64_t,enum ssx3_native_execution_wait_reason *,int *native_error);
int ssx3_native_execution_manager_stop_timer(struct ssx3_native_execution_manager *,int *native_error);
/* Join the actual worker and retain manager storage until task owners retire.
 * Returns success when joined; *native_error retains any worker failure. */
struct ssx3_native_execution_pump_outcome { int operation_error,cleanup_error; };
struct ssx3_native_execution_retirement { int operation_error,cleanup_error; unsigned completed; };
int ssx3_native_execution_manager_quiesce_typed(struct ssx3_native_execution_manager *,int (*pump)(void *,int *,struct ssx3_native_execution_pump_outcome *),void *,int *native_error,struct ssx3_native_execution_retirement *);
int ssx3_native_execution_manager_quiesce_continue(struct ssx3_native_execution_manager *,int (*pump)(void *,int *),void *,int *native_error,struct ssx3_native_execution_retirement *);
int ssx3_native_execution_manager_quiesce(struct ssx3_native_execution_manager *,int (*pump)(void *,int *),void *,int *native_error);
int ssx3_native_execution_manager_close_continue(struct ssx3_native_execution_manager **,int *native_error,struct ssx3_native_execution_retirement *);
int ssx3_native_execution_manager_close(struct ssx3_native_execution_manager **,int *native_error);
#endif
