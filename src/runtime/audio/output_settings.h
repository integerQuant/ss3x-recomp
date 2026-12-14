#ifndef SSX3_NATIVE_AUDIO_OUTPUT_SETTINGS_H
#define SSX3_NATIVE_AUDIO_OUTPUT_SETTINGS_H
#include "runtime/audio/mix.h"
#include <stddef.h>
#include <stdint.h>
typedef struct {uint32_t speaker;native_audio_mix_settings mix;} ssx3_native_output_settings;
enum {SSX3_OUTPUT_OK=0,SSX3_OUTPUT_INVALID=-1,SSX3_OUTPUT_UNSUPPORTED=-2};
/* Sources: 253164, 1818FE, 25E174..25E2EC and the immutable 24-DWORD USA
 * EP tail at 389EA0. query_status is the actual signed NTSTATUS from query 9;
 * on failure its audio_flags output is ignored, just as 1818FE uses zero.
 * speaker_override is actual 273B30, not the resolved 273B2C. Connector is
 * the actual logical AV value and is applied only if the query path is used.
 * Only the fully supported analog mono/stereo startup branches are admitted.
 * No output is changed on failure. */
int ssx3_native_output_settings_resolve(uint32_t speaker_override,
 int32_t query_status,uint32_t audio_flags,uint32_t connector,
 const uint32_t *ep_tail,size_t tail_words,ssx3_native_output_settings *out);
#endif
