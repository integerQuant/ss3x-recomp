#ifndef SSX3_NATIVE_GAMEPLAY_REPLAY_SAVE_H
#define SSX3_NATIVE_GAMEPLAY_REPLAY_SAVE_H
struct ssx3_native_gameplay_state;struct ssx3_ui_context;struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_replay_save_open(struct ssx3_native_gameplay_state *,struct ssx3_ui_context **);
int ssx3_gameplay_records_save_register(struct ssx3_native_gameplay_state *,struct ssx3_ui_context **);
int ssx3_gameplay_records_save_is_context(const struct ssx3_ui_context *);
int ssx3_gameplay_records_save_owns_context(const struct ssx3_native_gameplay_state *,const struct ssx3_ui_context *);
int ssx3_gameplay_records_save_abort_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
int ssx3_gameplay_replay_save_pending(const struct ssx3_ui_context *);
int ssx3_gameplay_replay_save_is_context(const struct ssx3_ui_context *);
int ssx3_gameplay_replay_save_owns_context(const struct ssx3_native_gameplay_state *,const struct ssx3_ui_context *);
int ssx3_gameplay_replay_save_retire(struct ssx3_native_gameplay_state *,struct ssx3_ui_context *,int *);
int ssx3_gameplay_replay_save_retire_continue(struct ssx3_native_gameplay_state *,struct ssx3_ui_context *,struct ssx3_sound_cancel_outcome *);
#endif
