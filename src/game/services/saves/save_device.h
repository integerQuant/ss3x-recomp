#ifndef SSX3_NATIVE_SAVE_DEVICE_H
#define SSX3_NATIVE_SAVE_DEVICE_H
#include "platform/common/directory.h"
#include <stdint.h>
#include <stddef.h>
struct ssx3_native_save_device;
int ssx3_native_save_device_open(struct ssx3_native_save_device **,ssx3_host_directory save_dir_fd);
/* Operations are serialized by the owning actor. Close requires a terminal
 * operation or a prior cancellation and then joins the worker. */
int ssx3_native_save_local_signature(const void *,size_t,unsigned char [20]);
int ssx3_native_save_device_local(const struct ssx3_native_save_device *);
int ssx3_native_save_device_set_replays(struct ssx3_native_save_device *,int);
int ssx3_native_save_device_require_integrity(const struct ssx3_native_save_device *);
int ssx3_native_save_device_close(struct ssx3_native_save_device **);
/* True while an actual admitted operation remains owned through retirement. */
int ssx3_native_save_device_busy(const struct ssx3_native_save_device *);
int ssx3_native_save_device_mounted(const struct ssx3_native_save_device *,unsigned slot);
/* Native signing capability for an operation whose continuation writes a
 * signed payload. Directory, image and standalone delete operations remain
 * independently usable. */
int ssx3_native_save_device_require_signature(const struct ssx3_native_save_device *);
/* Synchronous save-directory and metadata admission. created reports a real
 * mkdir even if later metadata or cleanup fails. */
int ssx3_native_save_device_create_profile(struct ssx3_native_save_device *,const uint16_t *,int *created);
int ssx3_native_save_device_delete_profile(struct ssx3_native_save_device *,const uint16_t *);
/* Names and directory identifiers are borrowed only during the callback. */
typedef int (*ssx3_native_save_profile_fn)(void *,const uint16_t *,const char *);
int ssx3_native_save_device_enumerate(struct ssx3_native_save_device *,ssx3_native_save_profile_fn,void *);
struct ssx3_native_save_entry_files {
 unsigned modern;
 unsigned metadata_present,metadata_regular,image_present,image_regular,data_present,data_regular;
 uint64_t image_size,data_size,last_write_time;
};
int ssx3_native_save_device_inspect(struct ssx3_native_save_device *,const char *directory_name,
 struct ssx3_native_save_entry_files *);
typedef int (*ssx3_native_save_inspected_profile_fn)(void *,const uint16_t *,const char *,const struct ssx3_native_save_entry_files *);
/* Names and facts are borrowed for each callback, in actual enumeration order. */
int ssx3_native_save_device_enumerate_inspected(struct ssx3_native_save_device *,ssx3_native_save_inspected_profile_fn,void *);
int ssx3_native_save_device_folder_url(struct ssx3_native_save_device *,char *,size_t);
int ssx3_native_save_device_capacity(struct ssx3_native_save_device *,uint64_t *,uint64_t *);
/* Copies the authentic title signature key; never infer one from absence. */
int ssx3_native_save_device_set_signature_key(struct ssx3_native_save_device *,const unsigned char key[16]);
enum ssx3_native_save_direction { SSX3_SAVE_LOAD_DATA, SSX3_SAVE_STORE_DATA };
struct ssx3_native_save_retirement {int completed,operation_error,cleanup_error;};
struct ssx3_native_save_result { int native_error,progress_error; unsigned short_io,signature_checked,signature_valid,consumer_cancelled,published,legacy_port; size_t header_bytes,payload_bytes; };
/* Each callback borrows one immutable, actually admitted completed range.
 * Read output and context remain live until retirement. The worker waits for
 * delivery before its next admission or signature check. Return an errno to stop
 * the operation; committed ranges are never delivered a second time. */
typedef int (*ssx3_native_save_read_progress)(void *,size_t,const void *,size_t);
int ssx3_native_save_device_set_read_progress(struct ssx3_native_save_device *,ssx3_native_save_read_progress,void *);
typedef void (*ssx3_native_save_completion)(void *,const struct ssx3_native_save_result *);
/* Profile directory must already exist and the real title key must be set.
 * The HMAC suffix follows the payload. Caller retains output destinations and
 * callback context through retirement. Store snapshots the payload and returns its computed suffix. The
 * callback executes once on the polling or retiring actor after actual I/O.
 * Loads require explicit read admissions; begin_data does not admit a read. */
int ssx3_native_save_device_begin_data(struct ssx3_native_save_device *,const uint16_t *,
 enum ssx3_native_save_direction,void *header20,void *payload,size_t bytes,
 ssx3_native_save_completion,void *);
int ssx3_native_save_device_begin_conversion(struct ssx3_native_save_device *,const uint16_t *,
 const unsigned char [20],size_t);
/* The image must be the real loaded SaveImage.xbx bytes. This request
 * snapshots them and uses the same real worker/completion lifetime. */
int ssx3_native_save_device_begin_image(struct ssx3_native_save_device *,const uint16_t *,
 const void *,size_t,ssx3_native_save_completion,void *);
/* Suppresses callbacks that have not begun. accepted reports a cancellation
 * request against unfinished work, not proof the in-flight I/O was stopped. */
/* Admit one actual read of 1..0x10000 bytes, no larger than the remaining
 * payload. An outstanding admission returns EBUSY; terminal or cancelled
 * work returns EPIPE so the caller can poll its retained result. */
int ssx3_native_save_device_admit_read(struct ssx3_native_save_device *,size_t bytes);
/* A data write pauses after the payload is staged and any full 64 KiB chunks
 * have actually transferred. Source then admits the remaining flush and suffix.
 * Image writes do not have this data finalization stage. */
int ssx3_native_save_device_poll_write_stage(struct ssx3_native_save_device *,int *ready,int *terminal,struct ssx3_native_save_result *);
int ssx3_native_save_device_finish_write(struct ssx3_native_save_device *);
int ssx3_native_save_device_cancel_continue(struct ssx3_native_save_device *,int *,struct ssx3_native_save_retirement *);
int ssx3_native_save_device_retire_continue(struct ssx3_native_save_device *,struct ssx3_native_save_result *,struct ssx3_native_save_retirement *);
int ssx3_native_save_device_close_continue(struct ssx3_native_save_device **,struct ssx3_native_save_retirement *);
int ssx3_native_save_device_cancel(struct ssx3_native_save_device *,int *accepted);
int ssx3_native_save_device_poll(struct ssx3_native_save_device *,int *done,struct ssx3_native_save_result *);
int ssx3_native_save_device_retire(struct ssx3_native_save_device *,struct ssx3_native_save_result *);
/* Original 11F760 wraps the input addition in 32 bits. */
int32_t ssx3_native_save_required_blocks(int32_t payload_bytes);
uint64_t ssx3_native_save_available_blocks(uint64_t unit_bytes,uint64_t units);
uint64_t ssx3_native_save_local_blocks(uint64_t unit,uint32_t payload_bytes,uint64_t previous_bytes);
uint64_t ssx3_native_save_new_blocks(const struct ssx3_native_save_device *,uint32_t);
int ssx3_native_save_device_write_blocks(struct ssx3_native_save_device *,const uint16_t *,int32_t,uint64_t *);
/* Derive the original 12-character save directory from a NUL-terminated
 * UTF-16 profile name. The name remains owned by the caller. */
void ssx3_native_save_directory_name(const uint16_t *name,char result[13]);
/* Encode the original save metadata as UTF-16LE, excluding a terminator.
 * Returns the required size; writes only when the entire result fits. */
size_t ssx3_native_save_metadata(const uint16_t *name,int no_copy,void *out,size_t capacity);
#endif
