#ifndef SSX3_NATIVE_ASYNC_FILE_LOAD_H
#define SSX3_NATIVE_ASYNC_FILE_LOAD_H
#include "services/io/file_channel.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_native_async_file_load;
struct ssx3_native_async_file_retirement {int completed,operation_error,cleanup_error;};
int ssx3_native_async_file_stop_continue(struct ssx3_native_async_file_load *,int32_t *,struct ssx3_native_async_file_retirement *);
int ssx3_native_async_file_retire_continue(struct ssx3_native_async_file_load *,size_t *,struct ssx3_native_file_result *,struct ssx3_native_async_file_retirement *);
int ssx3_native_async_file_close_continue(struct ssx3_native_async_file_load **,struct ssx3_native_file_result *,struct ssx3_native_async_file_retirement *);
int ssx3_native_async_file_retirement_status(struct ssx3_native_async_file_load *,struct ssx3_native_async_file_retirement *);
/*OPEN captures an owned pathname as179CA0 does. The caller retains its
 * destination until join returns. The channel and
 * its designated actor outlive the operation. The caller serializes join and
 * release and stop. An orphaned request from failed callback installation
 * is waited only after stop returns, since pending cancellation does not
 * signal the channel completion event. */
int ssx3_native_async_file_start(struct ssx3_native_async_file_load **,struct ssx3_native_file_channel *,const char *,void *,size_t,struct ssx3_native_file_result *);
/* 175CB0: the real asynchronous SIZE callback allocates the destination.
 * Take the completed backing only after a successful join. */
int ssx3_native_async_file_start_allocated(struct ssx3_native_async_file_load **,struct ssx3_native_file_channel *,const char *,struct ssx3_native_file_result *);
int ssx3_native_async_file_take_buffer(struct ssx3_native_async_file_load *,unsigned char **,size_t *);
/* 1760D0: mark the chain stopped and request real cancellation of its
 * current cancellable child. A CLOSE remains owned and must still finish. */
int ssx3_native_async_file_stop(struct ssx3_native_async_file_load *,int *native_error);
/*1760D0 accepts the first stop with a live child OR before join admission,
 * including a completed unjoined chain. Already stopped or joined/no-child
 * returns -1. Native synchronization failure remains separate. */
int ssx3_native_async_file_stop_attempt(struct ssx3_native_async_file_load *,int32_t *game_result,int *native_error);
/* Nonblocking 175F80: the actual child chain has retired. */
int ssx3_native_async_file_is_done(struct ssx3_native_async_file_load *);
/* Native failures of the still-owned child/close chain are separate from
 * readiness. A retained failed CLOSE is actionable, never a completed read. */
int ssx3_native_async_file_poll(struct ssx3_native_async_file_load *,int *ready,struct ssx3_native_file_result *);
int ssx3_native_async_file_poll_progress(struct ssx3_native_async_file_load *,int *,int *,struct ssx3_native_file_result *);
/* True only after actual completion of a chain that was not stopped. */
int ssx3_native_async_file_can_publish(struct ssx3_native_async_file_load *);
/* Waits through the real open/read/close chain, including callback retirement.
 * The owner remains live on a host failure and may be joined again. */
int ssx3_native_async_file_join(struct ssx3_native_async_file_load *,size_t *,struct ssx3_native_file_result *);
/* 175FF0 callers which ignore a completed game file error still require the
 * actual child chain, callbacks and file to retire. This reports that outcome
 * separately; native admission/wait/unsupported failures never complete it. */
int ssx3_native_async_file_join_attempt(struct ssx3_native_async_file_load *,size_t *,struct ssx3_native_file_result *);
/*Actual child/callback/file retirement, including a failed operation. A
 * true result reports absence of those real loans; result still carries the
 * actual native/unsupported/file error and must be checked independently.
 * A retained child, file or callback never retires. No payload is admitted. */
int ssx3_native_async_file_retire_attempt(struct ssx3_native_async_file_load *,size_t *,struct ssx3_native_file_result *);
int ssx3_native_async_file_close(struct ssx3_native_async_file_load **,struct ssx3_native_file_result *);
#endif
