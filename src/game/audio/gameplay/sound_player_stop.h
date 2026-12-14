#ifndef SSX3_NATIVE_SOUND_PLAYER_STOP_H
#define SSX3_NATIVE_SOUND_PLAYER_STOP_H
#include "audio/process/sound_clock.h"
#include "audio/process/sound_cancel_outcome.h"
struct ssx3_native_sound_context;struct ssx3_player;
/* 109930 is the original RET 4: it does not register a synthetic subject. */
void ssx3_sound_player_attach(struct ssx3_native_sound_context *,struct ssx3_player *);
/* Actual 110350 operation; caller owns this state until it is consumed. */
struct ssx3_sound_player_stop {unsigned cursor,phase;int first_error;struct ssx3_sound_cancel_outcome outcome;};
struct ssx3_sound_clock_callback_result ssx3_sound_player_clock_callback(void *,struct ssx3_sound_clock_entry *);
int ssx3_sound_player_stop(struct ssx3_native_sound_context *,struct ssx3_player *,
 struct ssx3_sound_player_stop *,int *completed);
struct ssx3_sound_cancel_outcome;
int ssx3_sound_player_stop_continue(struct ssx3_native_sound_context *,struct ssx3_player *,struct ssx3_sound_player_stop *,struct ssx3_sound_cancel_outcome *);
#endif
