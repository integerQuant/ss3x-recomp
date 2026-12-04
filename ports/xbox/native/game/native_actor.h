#ifndef SSX3_NATIVE_ACTOR_H
#define SSX3_NATIVE_ACTOR_H
#include <stdint.h>
struct ssx3_native_actor;
typedef void (*ssx3_native_apc_fn)(void *);
struct ssx3_native_actor_operation {
 struct ssx3_native_actor *actor;
 struct ssx3_native_actor_operation *previous;
 const void *scope;
};
int ssx3_native_actor_operation_begin(struct ssx3_native_actor *,struct ssx3_native_actor_operation *,const void *);
int ssx3_native_actor_operation_current(const struct ssx3_native_actor *,const struct ssx3_native_actor_operation *);
int ssx3_native_actor_operation_end(struct ssx3_native_actor_operation *);
struct ssx3_native_actor_transfer {struct ssx3_native_actor *actor;};
int ssx3_native_actor_transfer_begin(struct ssx3_native_actor *,struct ssx3_native_actor_transfer *);
int ssx3_native_actor_transfer_end(struct ssx3_native_actor_transfer *);
int ssx3_native_actor_transfer_call(struct ssx3_native_actor_transfer *,void (*)(void *),void *,int *);
int ssx3_native_actor_scope_begin_operation(struct ssx3_native_actor *,const void *,struct ssx3_native_actor_operation *);
int ssx3_native_actor_scope_begin(struct ssx3_native_actor *,const void *);
int ssx3_native_actor_scope_end(struct ssx3_native_actor *,const void *);
int ssx3_native_actor_scope_suspended(const struct ssx3_native_actor *);
int ssx3_native_actor_scope_current(const struct ssx3_native_actor *,const void *);
int ssx3_native_actor_call_scoped(struct ssx3_native_actor *,const void *,void (*)(void *),void *,int *);
/* Created on its actual owning thread. APC contexts are owned by their
 * submitter until callback delivery or the actual owning thread exits. */
int ssx3_native_actor_open(struct ssx3_native_actor **,int *native_error);
int ssx3_native_actor_is_current(const struct ssx3_native_actor *);
struct ssx3_native_actor *ssx3_native_actor_current(void);
int ssx3_native_actor_call(struct ssx3_native_actor *,void (*)(void *),void *,int *);
int ssx3_native_actor_service_calls(struct ssx3_native_actor *,int *);
int ssx3_native_actor_service_current(int *);
int ssx3_native_actor_call_active(const struct ssx3_native_actor *);
int ssx3_native_actor_queue_apc(struct ssx3_native_actor *,ssx3_native_apc_fn,void *,int *native_error);
int ssx3_native_actor_alert(struct ssx3_native_actor *,int *native_error);
/* Alertable17AD50: deliver an actual queued APC and consume real alerts.
 * Zero yields; one waits a millisecond, restarting its interval on an alert. */
int ssx3_native_actor_delay_zero(struct ssx3_native_actor *,int *native_error);
int ssx3_native_actor_delay_one_ms(struct ssx3_native_actor *,int *native_error);
int ssx3_native_actor_delay_ms(struct ssx3_native_actor *,unsigned,int *native_error);
/* Called at actual thread exit after concurrent submitters and callbacks join;
 * undelivered APC nodes are discarded as part of that real termination. */
struct ssx3_native_actor_close_outcome { int cleanup_error; unsigned completed,admission_blocked; };
int ssx3_native_actor_close_continue(struct ssx3_native_actor **,int *native_error,struct ssx3_native_actor_close_outcome *);
int ssx3_native_actor_close(struct ssx3_native_actor **,int *native_error);
#endif
