#ifndef SSX3_NATIVE_SAVE_CREATION_H
#define SSX3_NATIVE_SAVE_CREATION_H
#include "services/saves/save_device.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_native_file_channel;
struct ssx3_native_async_file_load;
struct ssx3_native_save_creation_retirement {int completed,operation_error,cleanup_error;};
/* DD0B8/121C60/1205D0..120865: Source owns admission, the real file
 * channel loads the original image, and the real save worker writes it.
 * The process retains files/device through close. New directory effects
 * survive a later image failure, as in the original creation path. */
struct ssx3_native_save_creation {
 struct ssx3_native_file_channel *files;
 struct ssx3_native_save_device *device;
 struct ssx3_native_async_file_load *load;
 uint16_t name[260];
 unsigned char *image;
 size_t image_bytes;
 unsigned phase,kind,created,device_owned,cancel_requested,retire_stage,retire_running;
 int retire_operation_error,retire_error;
 struct ssx3_native_save_result result;
};
/* kind: replay=0, game/profile=1, settings=2. A zeroed/closed owner is
 * required. Admission captures the name; actual creation runs on update. */
int ssx3_native_save_creation_begin(struct ssx3_native_save_creation *,
 struct ssx3_native_file_channel *,struct ssx3_native_save_device *,const uint16_t *,unsigned kind);
/* done follows actual file/device retirement, including operation failure.
 * Operational errors are retained in result; a nonzero return retains an
 * owner whose native synchronization/cleanup has not completed. */
int ssx3_native_save_creation_update(struct ssx3_native_save_creation *,int *done);
int ssx3_native_save_creation_retire_continue(struct ssx3_native_save_creation *,struct ssx3_native_save_creation_retirement *);
int ssx3_native_save_creation_cancel_continue(struct ssx3_native_save_creation *,struct ssx3_native_save_creation_retirement *);
int ssx3_native_save_creation_cancel(struct ssx3_native_save_creation *);
int ssx3_native_save_creation_close(struct ssx3_native_save_creation *);
#endif
