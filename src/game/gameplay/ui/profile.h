#ifndef SSX3_NATIVE_GAMEPLAY_PROFILE_H
#define SSX3_NATIVE_GAMEPLAY_PROFILE_H
struct ssx3_native_gameplay_state;
struct ssx3_ui_context;
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_profile_open(struct ssx3_native_gameplay_state *,struct ssx3_ui_context *,struct ssx3_ui_context **);
int ssx3_gameplay_profile_owns_context(const struct ssx3_native_gameplay_state *,const struct ssx3_ui_context *);
int ssx3_gameplay_profile_open_quit(struct ssx3_native_gameplay_state *,struct ssx3_ui_context *,unsigned,struct ssx3_ui_context **);
int ssx3_gameplay_profile_is_context(const struct ssx3_ui_context *);
int ssx3_gameplay_profile_abort_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
int ssx3_gameplay_profile_abort(struct ssx3_native_gameplay_state *);
#endif
