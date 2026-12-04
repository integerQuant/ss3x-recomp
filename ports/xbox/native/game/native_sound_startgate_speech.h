#ifndef SSX3_NATIVE_SOUND_STARTGATE_SPEECH_H
#define SSX3_NATIVE_SOUND_STARTGATE_SPEECH_H
#include "native_sound_cancel_outcome.h"
struct ssx3_native_sound_context;
/* 118930, as called by the session-1 arm of 1146A0. Retains the actual
 * scheduler/voice operation on native error; completed means all its Source
 * effects have executed. It does not perform the enclosing 1146A0. */
int ssx3_sound_startgate_session_speech(struct ssx3_native_sound_context *,int *completed);
/* Native fatal cleanup of the 118930 continuation. Accepted speech effects
 * remain owned by the normal scheduler, voice, monitor and timer owners. */
int ssx3_sound_startgate_session_speech_cancel(struct ssx3_native_sound_context *,int *completed);
int ssx3_sound_startgate_session_speech_cancel_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
#endif
