#ifndef SSX3_NATIVE_SCRIPT_ARCHIVE_SLOTS_H
#define SSX3_NATIVE_SCRIPT_ARCHIVE_SLOTS_H
#include "services/io/async_file_load.h"
#include "services/io/owned_archive.h"
#include "scripts/runtime/script_archive_publication.h"
#include "services/io/scene_backing.h"
#include <stdint.h>
struct ssx3_script_close_outcome {unsigned completed;int operation_error,cleanup_error;};
struct ssx3_native_script_archive_slot {
 struct ssx3_native_async_file_load *operation;
 struct ssx3_native_owned_archive *archive;
 struct ssx3_script_archive_publication *publication;
 unsigned char *unindexed;
 size_t unindexed_bytes;
 struct ssx3_scene_backing *borrowed_backing;
 size_t borrowed_offset,borrowed_bytes;
 int32_t number;
 int close_error,operation_error;
 unsigned close_stage;
 unsigned retiring,closing,joining,publishing,publication_incomplete; /* actor loans */
 char path[64];
 char publication_name[32];
};
struct ssx3_native_script_archive_slots {
 struct ssx3_native_file_channel *channel;
 struct ssx3_script_archive_record_pool records;
 struct ssx3_native_script_archive_slot slots[10];
 unsigned pending;
 int retire_error;
};
/* Zero-initialized F87E0 storage; F3B00 constructs one shared pool of
 * 0x100 actual records. */
int ssx3_native_script_archive_slots_open(struct ssx3_native_script_archive_slots *,struct ssx3_native_file_channel *,int *native_error);
int ssx3_native_script_archive_slots_close(struct ssx3_native_script_archive_slots *,int *native_error);
/* F9200/FA360/F7B80: retain the real path and operation until retirement.
 * The caller-buffer branch acquires backing before READ. The caller excludes
 * all other writes/reuse from admission through the final archive reader. */
int ssx3_native_script_archive_begin(struct ssx3_native_script_archive_slots *,int32_t,struct ssx3_native_script_archive_slot **,struct ssx3_native_file_result *);
int ssx3_native_script_archive_begin_buffer(struct ssx3_native_script_archive_slots *,int32_t,struct ssx3_scene_backing *,size_t offset,size_t capacity,struct ssx3_native_script_archive_slot **,struct ssx3_native_file_result *);
/* F9DE0/F7AC0: synchronous main archive uses slot 0 and source key 0. */
int ssx3_native_script_archive_begin_main(struct ssx3_native_script_archive_slots *,struct ssx3_native_file_result *);
/* F8B40: slot 1 is selected explicitly and receives its course-named archive. */
int ssx3_native_script_archive_begin_course(struct ssx3_native_script_archive_slots *,const char *,struct ssx3_native_file_result *);
/* Join the real operation and decode its retained bytes. The result is not
 * yet published into F7760's script/animation/sound owners. */
int ssx3_native_script_archive_join(struct ssx3_native_script_archive_slots *,struct ssx3_native_script_archive_slot *,struct ssx3_native_file_result *,int *native_error);
/* F7CC0 publishes its indexed root in source traversal order. The same live
 * animation and source-key owners must outlive every retry and close. A
 * native failure retains installed leaf owners for retry or cleanup. */
int ssx3_native_script_archive_publish(struct ssx3_native_script_archive_slots *,struct ssx3_native_script_archive_slot *,struct ssx3_animation_assets *,struct ssx3_script_sound_resources *,struct ssx3_native_startup_script_index *,const int32_t *source_key,int *native_error);
/* Connected F7CC0 operation: real file join, index, then publication. */
int ssx3_native_script_archive_finish(struct ssx3_native_script_archive_slots *,struct ssx3_native_script_archive_slot *,struct ssx3_animation_assets *,struct ssx3_script_sound_resources *,struct ssx3_native_startup_script_index *,const int32_t *source_key,struct ssx3_native_file_result *,int *native_error);
/* F7BF0: stop and join an actual pending operation, or remove its published
 * root through F3B80 before releasing the backing. */
int ssx3_native_script_archive_close_continue(struct ssx3_native_script_archive_slots *,struct ssx3_native_script_archive_slot *,struct ssx3_native_file_result *,struct ssx3_script_close_outcome *);
int ssx3_native_script_archive_close(struct ssx3_native_script_archive_slots *,struct ssx3_native_script_archive_slot *,struct ssx3_native_file_result *,int *native_error);
#endif
