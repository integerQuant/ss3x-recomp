#ifndef SSX3_NATIVE_FIRST_STATE_SOUND_H
#define SSX3_NATIVE_FIRST_STATE_SOUND_H
#include "frontend/ui_sound_owner.h"
/* 80CED–80D12: a genuine failed allocation selects the source fallback.
 * The native process owns the live manager pointer slot throughout UI use. */
int ssx3_native_first_state_sound_install(struct ssx3_ui_engine *,struct ssx3_native_ui_sound_owner **,struct ssx3_native_game_audio **,int *native_error);
/* Actual UIEngine destruction releases the installed object. A mismatched
 * owner is retained for its real owner rather than freed speculatively. */
int ssx3_native_first_state_sound_close(struct ssx3_ui_engine *,struct ssx3_native_ui_sound_owner **,int *native_error);
#endif
