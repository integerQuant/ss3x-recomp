#ifndef SSX3_NATIVE_AUDIO_BANK_REMOVE_H
#define SSX3_NATIVE_AUDIO_BANK_REMOVE_H
#include <stdint.h>
struct ssx3_script_sound_registry;
struct ssx3_audio_voice_pool;
struct ssx3_audio_bank_notifications;
struct ssx3_audio_bank_remove_result { int native_error; int32_t game_result; unsigned committed,partial,absent; };
/* Complete one actual 18DE50 bank operation. A native error after channel
 * retirement makes the registry terminal until its owner performs cleanup;
 * it must not retry against subsequently published channels. */
struct ssx3_audio_bank_remove_result ssx3_audio_bank_remove(struct ssx3_script_sound_registry *,struct ssx3_audio_voice_pool *,struct ssx3_audio_bank_notifications *,int32_t slot);
#endif
