#ifndef SSX3_NATIVE_LOADING_SOUND_H
#define SSX3_NATIVE_LOADING_SOUND_H
#include <stdint.h>
struct ssx3_native_game_audio;
/* One D8390/D7130 operation and its admitted native launch. The high-level
 * sound owner still owns the published +5E58 handle and its real monitor. */
struct ssx3_native_loading_sound {
 struct ssx3_native_game_audio *audio;
 int32_t accepted_handle;
 unsigned attempted,monitor_admitted,unresolved_partial;
 int start_error;
};
int ssx3_native_loading_sound_start(struct ssx3_native_loading_sound *,struct ssx3_native_game_audio *,int *);
int ssx3_native_loading_sound_stop(struct ssx3_native_loading_sound *,int *);
#endif
