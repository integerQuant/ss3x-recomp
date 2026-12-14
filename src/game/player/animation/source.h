#ifndef SSX3_NATIVE_ANIMATION_SOURCE_H
#define SSX3_NATIVE_ANIMATION_SOURCE_H
#include "player/animation/process.h"
#include "frontend/ui/file.h"
#include "services/process/runtime_cancel.h"
/* The source owns one decoded animation bank, file and real archive receipts.
 * Its process mapping/registry borrows outlive all source operations and cleanup;
 * the enclosing state joins actors before unloading this source. */
struct ssx3_animation_source {
 struct ssx3_animation_process *mapping;
 struct ssx3_animation_registry *registry;
 struct ssx3_animation_bank *bank;
 struct ssx3_ui_file file;
 struct ssx3_native_file_provider *archive;
 struct ssx3_native_file_request archive_request;
 struct ssx3_native_file_result archive_result;
 unsigned char archive_request_live;
 int archive_wait_error;
 unsigned char bank_published;
 int native_error,operation_error;
 struct ssx3_runtime_cancel retirement;
};
enum ssx3_animation_runtime_result {SSX3_ANIMATION_RUNTIME_OK,
 SSX3_ANIMATION_RUNTIME_INVALID,SSX3_ANIMATION_RUNTIME_NOMEM,
 SSX3_ANIMATION_RUNTIME_FILE,SSX3_ANIMATION_RUNTIME_DECODE,
 SSX3_ANIMATION_RUNTIME_BUSY,SSX3_ANIMATION_RUNTIME_NATIVE};
/* Zero-initialized fresh storage; repeated construction refuses owned state. */
int ssx3_animation_source_construct(struct ssx3_animation_source *,struct ssx3_animation_process *,struct ssx3_animation_registry *);
/* Release the actual process borrow only after bank/file/provider retirement.
 * A source with an unpublished or failed load still owns that borrow. */
enum ssx3_animation_runtime_result ssx3_animation_source_destruct(struct ssx3_animation_source *);
/* 80960/13300 differ in the actual authored member, not native decoder,
 * registry publication, real failure handling or ownership. */
enum ssx3_animation_runtime_result ssx3_animation_source_load(struct ssx3_animation_source *,struct ssx3_native_file_channel *,const int *live_priority,const char *member);
enum ssx3_animation_runtime_result ssx3_animation_source_unload(struct ssx3_animation_source *,struct ssx3_native_file_channel *);
enum ssx3_animation_runtime_result ssx3_animation_source_cleanup_archive(struct ssx3_animation_source *,struct ssx3_native_file_channel *);
int ssx3_animation_source_close_continue(struct ssx3_animation_source *,struct ssx3_native_file_channel *,struct ssx3_sound_cancel_outcome *);
#endif
