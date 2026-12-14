#ifndef SSX3_NATIVE_STRM_OWNER_H
#define SSX3_NATIVE_STRM_OWNER_H
#include "services/io/file_channel.h"
#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdatomic.h>

/* One real source-file ring and its live segment allocations. Segment memory
 * remains owned by the ring until the deferred audio callback returns it. */
struct ssx3_native_strm;
struct ssx3_native_strm_io;
struct ssx3_scene_backing;
struct ssx3_native_strm_file_entry {
 struct ssx3_native_strm_file_entry *next;
 char *path;
 int32_t offset;
 uint32_t stop_tag;
 size_t segment_refs,external_refs;
 bool completed,canceled,cancel_active,cancel_running;int cleanup_error;
 struct ssx3_scene_backing *memory;
 size_t memory_offset,memory_size,memory_cursor;
};
struct ssx3_native_strm_segment {
 struct ssx3_native_strm *owner;
 struct ssx3_native_strm_file_entry *file;
 struct ssx3_native_strm_segment *next,*route_next;
 uint8_t *bytes;
 size_t extent;
 size_t pins;
 uint32_t tag;
 bool returned,handed_out,reclaimed;
};
struct ssx3_native_strm_route {
 uint32_t mask,value;
 int target;
 struct ssx3_native_strm_segment *first,*last;
};
struct ssx3_native_strm {
 struct ssx3_native_file_channel *channel;
 struct ssx3_native_file *file;
 pthread_mutex_t lock;
 pthread_cond_t changed;
 struct ssx3_native_strm_io *active,*orphan,*joining;
 unsigned launchers,callbacks,calls;
 struct ssx3_native_file_result failure;
 struct ssx3_native_strm_file_entry *first_file,*last_file,*current_file;
 unsigned file_count,file_capacity;
 uint8_t *ring;
 size_t ring_size,read_at,parse_at,free_at;
 size_t inflight_bytes,min_read;
 size_t segment_pins;
 struct ssx3_native_strm_segment *first_segment,*last_segment;
 struct ssx3_native_strm_route routes[16];
 unsigned route_count,output_count;
 uint32_t stop_tag,threshold,produced;
 int32_t file_at;
 unsigned state;
 unsigned char priority,normal_priority,boost_priority;
 bool boosted,stopping,condition_destroyed;
 const char *pending_path;
 char *open_path;
 int native_error,pending_error;_Atomic int cleanup_error;
 unsigned retirement_kind,retirement_running,reset_complete;
 struct ssx3_native_file_result cleanup_failure;
};
struct ssx3_native_strm_retirement {int completed,pending_io,operation_error,cleanup_error;};
int ssx3_native_strm_segment_return_continue(struct ssx3_native_strm_segment *,struct ssx3_native_strm_retirement *);
int ssx3_native_strm_close_continue(struct ssx3_native_strm **,struct ssx3_native_file_result *,struct ssx3_native_strm_retirement *);
int ssx3_native_strm_reset_continue(struct ssx3_native_strm *,struct ssx3_native_strm_retirement *);
int ssx3_native_strm_reset_join_io_continue(struct ssx3_native_strm *,struct ssx3_native_strm_retirement *);
int ssx3_native_strm_cancel_owned_continue(struct ssx3_native_strm *,struct ssx3_native_strm_file_entry *,struct ssx3_native_strm_retirement *);
int ssx3_native_strm_join_cleanup(struct ssx3_native_strm *,bool *);
int ssx3_native_strm_retirement_status(struct ssx3_native_strm *,struct ssx3_native_strm_retirement *);
/* Returns one admitted segment and resumes actual file work when the original
 * ring is waiting for capacity. No completion is synthesized. */
int ssx3_native_strm_segment_return(struct ssx3_native_strm_segment *);
int ssx3_native_strm_segment_pin(struct ssx3_native_strm_segment *);
/* A committed pin remains owned even if the subsequent unlock fails. */
int ssx3_native_strm_segment_pin_attempt(struct ssx3_native_strm_segment *,bool *committed);
int ssx3_native_strm_segment_unpin(struct ssx3_native_strm_segment *);
/* A committed unpin consumes the loan even if the subsequent unlock fails. */
int ssx3_native_strm_segment_unpin_attempt(struct ssx3_native_strm_segment *,bool *committed);
int ssx3_native_strm_take(struct ssx3_native_strm *,unsigned,struct ssx3_native_strm_segment **);
int ssx3_native_strm_finished(struct ssx3_native_strm *,unsigned,bool *);
int ssx3_native_strm_fill(struct ssx3_native_strm *);
int ssx3_native_strm_open(struct ssx3_native_strm **,struct ssx3_native_file_channel *,size_t,unsigned,const struct ssx3_native_strm_route *,unsigned,unsigned);
int ssx3_native_strm_enqueue_file(struct ssx3_native_strm *,const char *,int32_t,uint32_t);
int ssx3_native_strm_enqueue_file_attempt(struct ssx3_native_strm *,const char *,int32_t,uint32_t,bool *committed);
/* 177E20: retain the real immutable allocation from admission through the
 * last returned span. Offset is inside the allocation. */
int ssx3_native_strm_enqueue_memory(struct ssx3_native_strm *,struct ssx3_scene_backing *,size_t,uint32_t,bool *committed);
/* A real queued request owns its identity until explicit release. Cancel is
 * retryable: EAGAIN means actual I/O, callbacks, or handed-out spans remain. */
int ssx3_native_strm_enqueue_owned(struct ssx3_native_strm *,const char *,int32_t,uint32_t,
 struct ssx3_native_strm_file_entry **);
int ssx3_native_strm_cancel_owned(struct ssx3_native_strm *,struct ssx3_native_strm_file_entry *);
int ssx3_native_strm_release_owned(struct ssx3_native_strm *,struct ssx3_native_strm_file_entry **);
int ssx3_native_strm_start(struct ssx3_native_strm *);
/* 178750 reset: retains the stream and joins the real current request. */
int ssx3_native_strm_reset(struct ssx3_native_strm *,bool *complete);
/* Join only real file-worker completion, retaining caller serialization. */
int ssx3_native_strm_reset_join_io(struct ssx3_native_strm *,bool *complete);
/* Join one actual worker request/callback; reports whether that owner existed. */
int ssx3_native_strm_join_worker(struct ssx3_native_strm *,bool *joined);
int ssx3_native_strm_status(struct ssx3_native_strm *,struct ssx3_native_file_result *);
int ssx3_native_strm_set_threshold(struct ssx3_native_strm *,uint32_t);
/* After the sound actor and deferred segment callbacks have joined and close
 * has stopped this owner, release unread spans with the ring itself. */
int ssx3_native_strm_discard_stopped(struct ssx3_native_strm *);
int ssx3_native_strm_enable_boost(struct ssx3_native_strm *);
/* Stop and join external callers before close. EBUSY/EAGAIN retain the owner;
 * callback loans and real file completion must retire before retry. */
int ssx3_native_strm_close(struct ssx3_native_strm **,struct ssx3_native_file_result *);
/* pending identifies actual worker-owned close progress, never other EBUSY. */
int ssx3_native_strm_close_attempt(struct ssx3_native_strm **,struct ssx3_native_file_result *,bool *pending);
/* Internal native file request. The caller retains path/destination and the
 * owner until completion has been retired. No owner lock may be held. */
int ssx3_native_strm_submit_open(struct ssx3_native_strm *,const char *,unsigned char);
int ssx3_native_strm_submit_read(struct ssx3_native_strm *,int32_t,void *,size_t,unsigned char);
int ssx3_native_strm_submit_close(struct ssx3_native_strm *,unsigned char);
/* Reaps a submitted request whose completion registration failed; caller
 * serializes this operation with shutdown. */
int ssx3_native_strm_reap_orphan(struct ssx3_native_strm *);
int ssx3_native_strm_reset_handoff_error(struct ssx3_native_strm *,struct ssx3_native_strm_retirement *);
int ssx3_native_strm_reap_orphan_continue(struct ssx3_native_strm *,struct ssx3_native_strm_retirement *);
#endif
