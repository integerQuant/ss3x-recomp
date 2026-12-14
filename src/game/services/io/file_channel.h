#ifndef SSX3_NATIVE_FILE_CHANNEL_H
#define SSX3_NATIVE_FILE_CHANNEL_H
#include "media/image_fs.h"
#include <stddef.h>
#include <stdint.h>

struct ssx3_native_file_channel;
struct ssx3_native_file_worker;
struct ssx3_process_callbacks;
struct ssx3_native_file;
struct ssx3_native_file_request;
/* A blocking owner may admit only the actual request it is joining when a
 * priority scope otherwise prevents its worker from reaching that request. */
struct ssx3_native_file_dependency { struct ssx3_native_file_worker *worker;struct ssx3_native_file_request *request; };
int ssx3_native_file_dependency_begin(struct ssx3_native_file_channel *,struct ssx3_native_file_request *,struct ssx3_native_file_dependency *);
int ssx3_native_file_dependency_end(struct ssx3_native_file_channel *,struct ssx3_native_file_dependency *);

struct ssx3_native_file_provider;
typedef void (*ssx3_native_file_completion)(struct ssx3_native_file_request *, void *);
/* The process-owned 176D40 file-failure notification. Replacement/removal
 * refuses while the old callback is executing, retaining its context. */
typedef void (*ssx3_native_file_failure_notification)(void *);
int ssx3_native_file_set_failure_notification(struct ssx3_native_file_channel *,
 ssx3_native_file_failure_notification,void *,unsigned,
 ssx3_native_file_failure_notification *,void **,unsigned *,int *installed);
int ssx3_native_file_restore_failure_notification(struct ssx3_native_file_channel *,
 ssx3_native_file_failure_notification,void *,ssx3_native_file_failure_notification,void *,unsigned,int *restored);
enum ssx3_native_file_job { SSX3_NATIVE_FILE_OPEN, SSX3_NATIVE_FILE_SIZE,
 SSX3_NATIVE_FILE_READ, SSX3_NATIVE_FILE_CLOSE, SSX3_NATIVE_FILE_MOUNT_BIGF,
 SSX3_NATIVE_FILE_UNMOUNT };
enum ssx3_native_file_status { SSX3_NATIVE_FILE_OK, SSX3_NATIVE_FILE_NOT_FOUND,
 SSX3_NATIVE_FILE_INVALID, SSX3_NATIVE_FILE_RESOURCE, SSX3_NATIVE_FILE_IO,
 SSX3_NATIVE_FILE_UNSUPPORTED, SSX3_NATIVE_FILE_STOPPED, SSX3_NATIVE_FILE_PRIORITY,
 SSX3_NATIVE_FILE_CANCELLED };
struct ssx3_native_file_result {
 enum ssx3_native_file_status status;
 int native_error;
 ssx3_image_fs_outcome source;
 struct ssx3_native_file *file;
 struct ssx3_native_file_provider *provider;
 uint64_t size;
 size_t transferred;
 /* Cancellation is separate from actual effects/results. An active OPEN
  * may still produce a real file that its owner must close. */
 unsigned cancelled;
};
/* Inputs and callback context remain live until completion. Request storage
 * remains live through every concurrent wait and callback, including after
 * callback-side retirement; its native owner joins these uses before freeing.
 * READ is a single
 * actual operation with the signed input offset
 * and length clamped to the subfile extent. The
 * channel, mounted filesystem, registered providers and open file objects have
 * one shared owner. Retirement is separate from waiting for completion. */
struct ssx3_native_file_request {
 enum ssx3_native_file_job job;
 unsigned char priority;
 union { struct { const char *path; } open;
         struct { struct ssx3_native_file *file; } size;
         struct { struct ssx3_native_file *file; int32_t offset; void *buffer; size_t bytes; } read;
         struct { struct ssx3_native_file *file; } close;
         struct { const char *path, *prefix; } mount;
         struct { struct ssx3_native_file_provider *provider; } unmount; } input;
 ssx3_native_file_completion completion;
 void *context;
 struct ssx3_native_file_result result;
 /* Channel-owned between submit and retirement. */
 struct ssx3_native_file_request *next;
 /* NULL selects the original process default device. Other values are
  * genuine admitted native device-worker owners, never guest indices. */
 struct ssx3_native_file_worker *worker;
 struct ssx3_native_file *retained_file;
 uint32_t key;
 unsigned state;
 unsigned cancel_requested;
};
int ssx3_native_file_channel_open(struct ssx3_native_file_channel **, ssx3_image_fs *,
 struct ssx3_process_callbacks *,struct ssx3_native_file_result *);
/* Additional workers are attached only for an actual native file-device
 * owner and its real mounted filesystem. Stop and join all submitting and
 * scope-entering callers before close; requests, waiters, files and scopes
 * must retire before the worker or channel is closed. */
int ssx3_native_file_worker_open(struct ssx3_native_file_channel *,struct ssx3_native_file_worker **,ssx3_image_fs *,struct ssx3_native_file_result *);
int ssx3_native_file_worker_close(struct ssx3_native_file_worker **,struct ssx3_native_file_result *);
/* Synchronous 179800 provider-entry lookup, size read and entry release.
 * NULL worker selects the real default device; a missing path is reported. */
int ssx3_native_file_path_info(struct ssx3_native_file_channel *,struct ssx3_native_file_worker *,const char *,uint32_t *,struct ssx3_native_file_result *);
int ssx3_native_file_submit(struct ssx3_native_file_channel *,struct ssx3_native_file_request *);
/* 179770: reorder only a request still in its actual worker's pending queue.
 * A running, completed or retired request is left alone. The caller owns a
 * request lifetime loan throughout this call. */
int ssx3_native_file_reprioritize(struct ssx3_native_file_channel *,struct ssx3_native_file_request *,unsigned char,int *changed);
enum ssx3_native_file_cancel_outcome {
 SSX3_NATIVE_FILE_CANCEL_UNCHANGED,SSX3_NATIVE_FILE_CANCEL_PENDING,
 SSX3_NATIVE_FILE_CANCEL_ACTIVE
};
/* 179270. Cancel OPEN/SIZE/READ/MOUNT, preserving real effects if already
 * executing. CLOSE/UNMOUNT and completed requests are unchanged. A pending
 * cancellation invokes its installed callback immediately on this actor;
 * that callback may retire/free the request. An active request completes on
 * its real worker. Keep storage alive through retirement in either case.
 * Cancellation does not synthesize the worker's completion event: a waiter
 * already blocked on that event is not woken merely by pending cancellation.
 * The async operation observes its real cancellation callback and joins all
 * remaining child ownership before releasing its storage. */
int ssx3_native_file_cancel(struct ssx3_native_file_channel *,
 struct ssx3_native_file_request *,enum ssx3_native_file_cancel_outcome *);
/* Install after submit; a completed request calls back on the installing actor. */
int ssx3_native_file_set_completion(struct ssx3_native_file_channel *,
 struct ssx3_native_file_request *,ssx3_native_file_completion,void *);
/* Completion is visible before its callback; retire separately joins the
 * callback before caller storage can be reused, unless the callback itself
 * retires its own request. Unmount retirement frees its
 * detached provider after the owning actor has retired all subfile readers. */
struct ssx3_native_file_wait_outcome {int completed,retired,operation_error,cleanup_error,legacy_error;};
int ssx3_native_file_wait_continue(struct ssx3_native_file_channel *,struct ssx3_native_file_request *,struct ssx3_native_file_wait_outcome *);
int ssx3_native_file_wait(struct ssx3_native_file_channel *,struct ssx3_native_file_request *,int *native_error);
int ssx3_native_file_is_designated_actor(struct ssx3_native_file_channel *);
struct ssx3_native_file_pump_outcome { int operation_error,cleanup_error; };
int ssx3_native_file_pump_actor_continue(struct ssx3_native_file_channel *,int *native_error,struct ssx3_native_file_pump_outcome *);
int ssx3_native_file_pump_actor(struct ssx3_native_file_channel *,int *native_error);
struct ssx3_native_file_retire_outcome {int completed,worker_error,cleanup_error;struct ssx3_native_file_result request_result;};
int ssx3_native_file_retire_continue(struct ssx3_native_file_channel *,struct ssx3_native_file_request *,struct ssx3_native_file_retire_outcome *);
int ssx3_native_file_retire(struct ssx3_native_file_channel *,struct ssx3_native_file_request *);
/* 17A100: serialized recursive scope; a lower current threshold refuses
 * entry, otherwise restore it and wake the worker after the actual callback. */
typedef int (*ssx3_native_file_scope_fn)(void *,int);
int ssx3_native_file_priority_scope(struct ssx3_native_file_channel *,int,
 ssx3_native_file_scope_fn,void *);
int ssx3_native_file_worker_priority_scope(struct ssx3_native_file_worker *,int,
 ssx3_native_file_scope_fn,void *);
/* Requires no live callers, requests, file handles or registered providers; joins actual worker. */
int ssx3_native_file_channel_close(struct ssx3_native_file_channel **,struct ssx3_native_file_result *);
#endif
