#ifndef SSX3_NATIVE_GAMEPLAY_PAUSE_OPTIONS_H
#define SSX3_NATIVE_GAMEPLAY_PAUSE_OPTIONS_H
struct ssx3_native_gameplay_state;
struct ssx3_ui_context;
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_pause_options_open(struct ssx3_native_gameplay_state *,struct ssx3_ui_context **);
int ssx3_gameplay_pause_options_is_context(const struct ssx3_ui_context *);
int ssx3_gameplay_pause_options_retire_continue(struct ssx3_ui_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_gameplay_pause_options_retire(struct ssx3_ui_context *);
#endif
