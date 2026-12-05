#ifndef SSX3_NATIVE_GAMEPLAY_CHALLENGE_UI_H
#define SSX3_NATIVE_GAMEPLAY_CHALLENGE_UI_H
struct ssx3_native_gameplay_state;
/* CBE60 challenge-message branch, after the existing C6460 tick. */
int ssx3_gameplay_challenge_ui_tick(struct ssx3_native_gameplay_state *);
struct ssx3_ui_context;
int ssx3_gameplay_challenge_ui_open_pause(struct ssx3_native_gameplay_state *,struct ssx3_ui_context **);
int ssx3_gameplay_challenge_ui_is_context(const struct ssx3_ui_context *);
int ssx3_gameplay_challenge_ui_abort(struct ssx3_native_gameplay_state *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_challenge_ui_abort_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
#endif
