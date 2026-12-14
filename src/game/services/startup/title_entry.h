#ifndef SSX3_NATIVE_TITLE_ENTRY_H
#define SSX3_NATIVE_TITLE_ENTRY_H
#include "platform/common/directory.h"
#include "startup/graphics.h"
#include "platform/common/video_preferences.h"
#include "runtime/audio/output_settings.h"
#include "media/image_fs.h"
#include <stddef.h>
#include <stdint.h>

struct ssx3_native_title_entry;
/* Actual host-owned inputs; each borrowed allocation survives until close.
 * The caller opens the real mounted image and authenticates the USA executable.
 * Audio is the real decoded process/platform setting, not a fixture. */
struct ssx3_native_title_inputs {
 ssx3_image_fs *filesystem;
 const void *executable;size_t executable_bytes;
 const unsigned char *settings;size_t settings_bytes;
 /* Open configured save directory; -1 means no capability was supplied.
  * The caller retains the descriptor until the title entry is closed. */
 ssx3_host_directory save_dir_fd;
 /* Borrow a real 16-byte key through close, or NULL/0 when unavailable.
  * Actual signed save operations then fail with ENOKEY. */
 const uint8_t *save_signature_key;size_t save_signature_key_bytes;
 const uint8_t *save_platform_key;size_t save_platform_key_bytes;
 const ssx3_native_output_settings *audio;
 size_t geometry_slots;
 uint32_t refresh,duration;
 int32_t argc;const char *const *argv;
 ssx3_native_graphics_options graphics;
 struct ssx3_host_graphics_configuration initial_display;
 struct ssx3_host_video_preferences video_preferences;unsigned video_preferences_loaded;
};
struct ssx3_native_title_status {
 int source_finished,source_error,cleanup_error;
 ssx3_native_graphics_outcome graphics_error;
 ssx3_native_graphics_outcome graphics_retirement_error;
 int host_cancelled;
};
/* MAIN creates the real window/graphics owner and the real Source thread.
 * No game state is selected here: 2061F0/E1BA0 create it on Source. */
int ssx3_native_title_entry_open(struct ssx3_native_title_entry **,
 const struct ssx3_native_title_inputs *,int *native_error);
/* MAIN pumps real graphics and presents an actual completed readback. */
int ssx3_native_title_entry_pump(struct ssx3_native_title_entry *,
 struct ssx3_native_title_status *,int *native_error);
/* MAIN samples before pumping and waits afterward; real graphics requests
 * wake the wait, while SDL and independent GPU work retain a 1 ms bound. */
int ssx3_native_title_entry_work_sequence(struct ssx3_native_title_entry *,uint64_t *,int *native_error);
int ssx3_native_title_entry_idle_wait(struct ssx3_native_title_entry *,uint64_t,int *native_error);
/* Ask the still-live Source owner to retry its actual cleanup after a failure.
 * This never invents state destruction or a graphics completion. */
int ssx3_native_title_entry_retry_cleanup(struct ssx3_native_title_entry *,int *native_error);
/* Requires a finished Source and retired native resources. */
int ssx3_native_title_entry_close(struct ssx3_native_title_entry **,int *native_error);
#endif
