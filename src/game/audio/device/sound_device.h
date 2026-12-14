#ifndef SSX3_NATIVE_SOUND_DEVICE_H
#define SSX3_NATIVE_SOUND_DEVICE_H
#include "audio/device/tick_owner.h"
#include "audio/mixer/voice_pool.h"
#include "audio/mixer/random.h"
#include "services/process/process_exit_callbacks.h"
#include "audio/effects/sound_effect_graph.h"
#include "scripts/sound/script_sound_bank.h"
#include "audio/banks/bank_notify.h"
#include <stddef.h>
struct ssx3_process_callbacks;
struct ssx3_native_strm_retirement;
struct ssx3_audio_buffers;
struct ssx3_native_audio_engine;
struct ssx3_audio_output_owner;
struct ssx3_audio_thread;
struct ssx3_audio_stream_registry;
struct ssx3_native_file_channel;
typedef void (*ssx3_sound_process_callback)(void *);
struct ssx3_sound_device {
 struct ssx3_audio_voice_process_state voice_process;
 /* Native configuration value corresponding to the audio init seed. The
  * original default is loader-zero-filled; retained separately from game
  * and speech RNG state. Configuration precedes device construction. */
 uint32_t random_seed;
 struct ssx3_audio_random random;
 struct ssx3_process_callbacks *callbacks;
 struct ssx3_process_exit_callbacks *exit_callbacks;
 struct ssx3_sound_effect_graph effect_graph;
 struct ssx3_audio_stream_registry *stream_registry;
 struct ssx3_script_sound_registry banks;
 struct ssx3_audio_bank_notifications notifications;
 /* 1956B0 publishes each live effect selection before applying it. */
 struct { int16_t kind; int8_t send; int32_t first,second; } software_effect,hardware_effect;
 struct ssx3_audio_buffers *buffers;
 struct ssx3_native_audio_engine *engine;
 struct ssx3_audio_output_owner *output;
 struct ssx3_audio_tick_owner tick;
 struct ssx3_audio_thread *thread;
 struct { ssx3_sound_process_callback callback;void *context; } process_hooks[8];
 signed char process_hook_count;
 int periodic_requested,periodic_installed,exit_installed,initialized,tick_initialized,construction_complete,shutdown_effects_done;
 unsigned shutdown_phase,shutdown_running,shutdown_started,shutdown_completed;size_t shutdown_slot,shutdown_bank_slot;
 int shutdown_operation_error,shutdown_error;
 unsigned shutdown_effect_phase;size_t shutdown_effect_slot;int shutdown_effect_error;
 unsigned bank_callback_installed;
 int priority_error,thread_error;
};
/* The process owns device storage and supplies its actual resolved output
 * settings. Begin performs 190F00's real registrations and 190C40's
 * native audio resources. On failure all acquired owners remain in device. */
int ssx3_sound_device_begin(struct ssx3_sound_device *,struct ssx3_process_callbacks *,struct ssx3_process_exit_callbacks *,struct ssx3_native_file_channel *,const ssx3_native_output_settings *);
/* The one process-owned 375A84 bank and listener owners. Borrowed. */
struct ssx3_script_sound_registry *ssx3_sound_device_banks(struct ssx3_sound_device *);
struct ssx3_audio_bank_notifications *ssx3_sound_device_notifications(struct ssx3_sound_device *);
/* Real 190E20 resource shutdown; process callback registrations retain the
 * process-owned device until the surrounding Source scheduler is retired. */
int ssx3_sound_device_shutdown_continue(struct ssx3_sound_device *,struct ssx3_native_strm_retirement *);
int ssx3_sound_device_shutdown(struct ssx3_sound_device *);
/* 1956B0 shutdown selection. Retains real partial effects on native error. */
int ssx3_sound_device_reset_effects(struct ssx3_sound_device *);
/* Called only after process exit dispatch and actor/scheduler joins. */
int ssx3_sound_device_dispose(struct ssx3_sound_device *);
#endif
