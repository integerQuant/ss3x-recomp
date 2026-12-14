#ifndef SSX3_NATIVE_UI_SOUND_OWNER_H
#define SSX3_NATIVE_UI_SOUND_OWNER_H
#include "frontend/ui/engine.h"
struct ssx3_native_game_audio;
/* The first-state actor owns this object from 80D07 until the real UIEngine
 * sound-owner teardown. Audio manager is the live process-owned manager. */
struct ssx3_native_ui_sound_owner {
 struct ssx3_ui_sound base;struct ssx3_native_game_audio **audio;
};
void ssx3_native_ui_sound_construct(struct ssx3_native_ui_sound_owner *,struct ssx3_native_game_audio **);
/* Actual 10FDD0 operation. This is deliberately unresolved until the real
 * game audio command/slot and playback owners are converted together. */
int ssx3_native_game_audio_submit_ui_event(struct ssx3_native_game_audio *,uint32_t event,int *native_error);
#endif
