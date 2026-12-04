#ifndef SSX3_NATIVE_WSCRIPT_CHALLENGE_SOUND_H
#define SSX3_NATIVE_WSCRIPT_CHALLENGE_SOUND_H
#include <stdint.h>
#include "native_sound_cancel_outcome.h"
struct ssx3_wscript_process;
int ssx3_wscript_challenge_cancel_sound(struct ssx3_wscript_process *,uint8_t);
int ssx3_wscript_challenge_cancel_sound_abort(struct ssx3_wscript_process *);
int ssx3_wscript_challenge_cancel_sound_abort_continue(struct ssx3_wscript_process *,struct ssx3_sound_cancel_outcome *);
#endif
