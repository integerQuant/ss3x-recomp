#ifndef SSX3_NATIVE_SOUND_GAMEPLAY_MODE_H
#define SSX3_NATIVE_SOUND_GAMEPLAY_MODE_H
#include <stdint.h>
struct ssx3_native_sound_context;
/* Native continuation retained by the 10C110 caller alongside its real
 * Sound loan. Zero-initialize and do not reuse until completed or aborted. */
struct ssx3_sound_gameplay_mode_op {unsigned phase,kind,music_owned,music_pending;int error,cleanup_error;int32_t mode;uint64_t mask;};
int ssx3_sound_gameplay_set_output_mode(struct ssx3_native_sound_context *,struct ssx3_sound_gameplay_mode_op *,int32_t,int *completed);
int ssx3_sound_gameplay_set_request_list(struct ssx3_native_sound_context *,struct ssx3_sound_gameplay_mode_op *,uint64_t,int *completed);
#endif
