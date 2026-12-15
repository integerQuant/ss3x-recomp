#ifndef SSX3_NATIVE_GAMEPLAY_CHOICE_H
#define SSX3_NATIVE_GAMEPLAY_CHOICE_H
#include "audio/process/sound_cancel_outcome.h"
struct ssx3_native_gameplay_state;
struct ssx3_ui_context;
int ssx3_gameplay_pause_open(struct ssx3_native_gameplay_state *,struct ssx3_ui_context **);
int ssx3_gameplay_choice_register(struct ssx3_native_gameplay_state *,unsigned,struct ssx3_ui_context **);
int ssx3_gameplay_choice_waits_for_frame(const struct ssx3_ui_context *);
int ssx3_gameplay_choice_is_context(const struct ssx3_ui_context *);
int ssx3_gameplay_pause_sound_resume_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
int ssx3_gameplay_pause_abort(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_choice_retire(struct ssx3_native_gameplay_state *,struct ssx3_ui_context *);
int ssx3_gameplay_pause_abort_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
int ssx3_gameplay_choice_retire_continue(struct ssx3_native_gameplay_state *,struct ssx3_ui_context *,struct ssx3_sound_cancel_outcome *);
#endif
