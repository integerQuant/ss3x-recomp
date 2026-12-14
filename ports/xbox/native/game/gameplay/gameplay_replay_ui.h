#ifndef SSX3_NATIVE_GAMEPLAY_REPLAY_UI_H
#define SSX3_NATIVE_GAMEPLAY_REPLAY_UI_H
struct ssx3_native_gameplay_state;struct ssx3_ui_context;
int ssx3_gameplay_replay_ui_abort(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_replay_ui_register(struct ssx3_native_gameplay_state *,struct ssx3_ui_context **);
int ssx3_gameplay_replay_ui_is_context(const struct ssx3_ui_context *);
int ssx3_gameplay_replay_ui_pending(const struct ssx3_ui_context *);
int ssx3_gameplay_replay_ui_retire(struct ssx3_native_gameplay_state *,struct ssx3_ui_context *,int *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_replay_ui_retire_continue(struct ssx3_native_gameplay_state *,struct ssx3_ui_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_gameplay_replay_ui_abort_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
#endif
