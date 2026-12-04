#ifndef SSX3_NATIVE_SOUND_STARTGATE_H
#define SSX3_NATIVE_SOUND_STARTGATE_H
#include "native_sound_cancel_outcome.h"
struct ssx3_native_sound_context;
int ssx3_sound_startgate(struct ssx3_native_sound_context *,int *completed);
int ssx3_sound_startgate_owned_continue(struct ssx3_native_sound_context *,const void *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_startgate_owned_cancel_continue(struct ssx3_native_sound_context *,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_startgate_pending(struct ssx3_native_sound_context *,int *pending);
/* Native fatal unwind; completed is the cleanup receipt, not Source success. */
int ssx3_sound_startgate_cancel(struct ssx3_native_sound_context *,int *completed);
int ssx3_sound_startgate_cancel_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
#endif
