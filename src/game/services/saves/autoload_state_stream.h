#ifndef SSX3_NATIVE_AUTOLOAD_STATE_STREAM_H
#define SSX3_NATIVE_AUTOLOAD_STATE_STREAM_H
#include <stddef.h>
#include <stdint.h>
#include "services/saves/save_device.h"
struct ssx3_native_first_state_process;
/* Source owns the context and device until retire. The save backing belongs
 * to game services and remains available after an accepted load. */
struct ssx3_autoload_state_stream {
 struct ssx3_native_first_state_process *process;
 struct ssx3_native_save_device *device;
 uint8_t *bytes;
 size_t capacity,delivered,requested,last_range,pending_admission;
 unsigned char signature[20];
 unsigned active,committed,crc_declined,complete,cancel_requested,range_ready,branch_admitted;
 int callback_error;
 struct ssx3_native_save_retirement retirement;
 struct ssx3_native_save_result retired_result;
};
int ssx3_autoload_state_stream_begin(struct ssx3_autoload_state_stream *,
 struct ssx3_native_first_state_process *,struct ssx3_native_save_device *,const uint16_t *name,size_t capacity,int *native_error);
int ssx3_autoload_state_stream_poll(struct ssx3_autoload_state_stream *,int *done,
 struct ssx3_native_save_result *,int *native_error);
int ssx3_autoload_state_stream_cancel(struct ssx3_autoload_state_stream *,int *accepted,int *native_error);
int ssx3_autoload_state_stream_retire(struct ssx3_autoload_state_stream *,
 int discard_if_cancelled,struct ssx3_native_save_result *,int *native_error);
int ssx3_autoload_state_stream_cancel_continue(struct ssx3_autoload_state_stream *,int *,struct ssx3_native_save_retirement *);
int ssx3_autoload_state_stream_retire_continue(struct ssx3_autoload_state_stream *,int,struct ssx3_native_save_result *,struct ssx3_native_save_retirement *);
#endif
