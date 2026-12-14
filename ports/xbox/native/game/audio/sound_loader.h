#ifndef SSX3_NATIVE_SOUND_LOADER_H
#define SSX3_NATIVE_SOUND_LOADER_H
#include "services/file_channel.h"
#include "audio/sound_cancel_outcome.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_native_async_file_load;
struct ssx3_script_sound_effects;
struct ssx3_script_sound_effect;
struct ssx3_sound_effect_buffer;
/* FC700's four correlated six-element source queues and actual in-flight
 * request; the path strings are owned by the sound loader. */
struct ssx3_sound_load_queue { int32_t *items; size_t read,write; };
struct ssx3_sound_loader {
 struct ssx3_sound_load_queue effect,source,kind,options;
 char paths[6][64];
 struct ssx3_native_async_file_load *request;
 struct ssx3_sound_effect_buffer *request_buffer; /* retained until actual close */
 unsigned char *destination;size_t destination_size;
 int active;
 struct ssx3_native_file_channel *files;
 struct ssx3_script_sound_effects *effects;
 size_t path_cursor,completed_bytes;
 unsigned start_phase,finish_phase,discard_queued,request_allocated;
 int start_error,prepare_error,operation_error,cleanup_error,remove_error,remove_operation_error,finish_error,finish_cleanup_error;
 struct ssx3_script_sound_effect *preparing;
 unsigned remove_active,remove_running;int32_t remove_effect;
 unsigned char *pending_buffer;
 int32_t pending_bank;
 struct ssx3_native_file_result file_result;
 /* Real FCB40 partial operation, retained across native failures. */
 unsigned cancel_phase,restart_pending;
 int32_t cancel_effect,cancel_source,cancel_kind,cancel_status,cancel_result;
};
/* Zero-initialized enclosing owner; partial allocations remain for close. */
int ssx3_sound_loader_construct(struct ssx3_sound_loader *);
/*FC990 stores all correlated inputs, preserving the original full-queue
 * decline and path rotation. Native errors retain any actual admitted work. */
int ssx3_sound_loader_enqueue(struct ssx3_sound_loader *,struct ssx3_script_sound_effects *,
 struct ssx3_native_file_channel *,int32_t effect,const char *path,int32_t kind,int32_t options,int *queued);
/*FDBC0/FDC10: same-file query, actual pending cancellation, then the
 * synchronous retained-file load or Source-correlated asynchronous request. */
int ssx3_sound_loader_load_effect_file(struct ssx3_sound_loader *,struct ssx3_script_sound_effects *,
 struct ssx3_native_file_channel *,size_t,const char *path,int priority,int32_t options,int synchronous,int *admitted);
/*FD000 polls the actual read, publishes/removes/copies real bank backing,
 * invokes the concrete completion and starts the next live queued request. */
int ssx3_sound_loader_update(struct ssx3_sound_loader *);
/*FCCD0/FCB40: retire the real active read and completion target, discard
 * all remaining correlated queues and free scratch backing after the join. */
int ssx3_sound_loader_quiesce_continue(struct ssx3_sound_loader *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_loader_retire_continue(struct ssx3_sound_loader *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_loader_remove_effect_continue(struct ssx3_sound_loader *,struct ssx3_script_sound_effects *,int32_t,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_loader_quiesce(struct ssx3_sound_loader *);
int ssx3_sound_loader_retire(struct ssx3_sound_loader *);
/* FCD30 removes matching pending effect records in source queue order.
 * A live matching load needs its real cancellation and completion effects;
 * the retained queue is not treated as completed when those are unavailable. */
int ssx3_sound_loader_remove_effect(struct ssx3_sound_loader *,struct ssx3_script_sound_effects *,int32_t effect);
int ssx3_sound_loader_ready_to_close(const struct ssx3_sound_loader *);
/*Close refuses every actual pending request, bank transfer or queued load. */
int ssx3_sound_loader_close(struct ssx3_sound_loader *);
#endif
