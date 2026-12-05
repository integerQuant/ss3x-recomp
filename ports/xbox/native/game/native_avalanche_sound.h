#ifndef SSX3_NATIVE_AVALANCHE_SOUND_H
#define SSX3_NATIVE_AVALANCHE_SOUND_H
#include "native_avalanche_owner.h"
#include "native_sound_context.h"
#include "native_audio_event.h"
#include "native_sound_inherited.h"
struct ssx3_native_sound_context;
/* Actual Sound-owned shared 115680/114EF0 state. The receiver and dynamic
 * attachment must remain alive until the real monitor drops the callback. */
struct ssx3_avalanche_sound {
 struct ssx3_avalanche_owner *avalanche;
 struct ssx3_avalanche_sound_aggregate aggregate;
 struct ssx3_sound_context_attachment attachment;
 int32_t selected_player,handle,count;
 int32_t last_slots[3];
 struct ssx3_native_sound_context *sound;
 struct ssx3_audio_event_retained launch_retained;
 struct ssx3_sound_bank_monitor *launch_monitor;
 int32_t frame,launch_handle;
 int launch_error,launch_cleanup_error,retirement_error,retire_operation_error,retire_cleanup_error;
 struct ssx3_sound_callback_reset callback_reset;
 uint8_t launch_active,frame_active,launch_started,end_phase,start_committed,pending_io;
};
int ssx3_avalanche_sound_begin(struct ssx3_avalanche_sound *,struct ssx3_native_sound_context *,struct ssx3_avalanche_owner *);
int ssx3_avalanche_sound_end(struct ssx3_avalanche_sound *);
int ssx3_avalanche_sound_end_continue(struct ssx3_avalanche_sound *,int *);
struct ssx3_sound_monitor_callback_result ssx3_avalanche_sound_update(void *,struct ssx3_sound_bank_monitor *,float);
#endif
