#ifndef NATIVE_AUDIO_VOICE_FILTER_H
#define NATIVE_AUDIO_VOICE_FILTER_H
#include <stddef.h>
#include <stdint.h>
/* One owner per mono voice. Serialize calls with playback and destruction.
 * The coefficient mapping follows the title's SDK. Filter sound is a
 * reference-model approximation; original hardware behavior is unverified. */
typedef struct native_voice_filter native_voice_filter;
native_voice_filter *native_voice_filter_create(void);
void native_voice_filter_destroy(native_voice_filter *);
/* Reset filter history; retain the current settings. */
int native_voice_filter_reset(native_voice_filter *);
/* Six title Source DWORDs: {1,0,cutoff,0xffff,0,0}; all-zero selects
 * bypass and retains history. NULL reapplies the
 * previous accepted setting without clearing history; before initial set it
 * fails. Unsupported forms fail before altering settings or history. */
int native_voice_filter_set(native_voice_filter *,const uint32_t settings[6]);
/* Normalized mono floating-point samples, processed in place; filtered output
 * is clamped to [-1,1] as in the reference voice path, not internal history. No caller
 * buffers are retained. Rejects nonfinite input before modifying samples. */
int native_voice_filter_process(native_voice_filter *,float *samples,size_t count);
#endif
