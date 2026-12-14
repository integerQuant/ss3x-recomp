#ifndef SSX3_NATIVE_GAMEPLAY_SESSION_MAP_H
#define SSX3_NATIVE_GAMEPLAY_SESSION_MAP_H
struct ssx3_native_gameplay_state;
struct ssx3_ui_context;
int ssx3_gameplay_session_map_open(struct ssx3_native_gameplay_state *,struct ssx3_ui_context **);
int ssx3_gameplay_session_map_pending(const struct ssx3_ui_context *);
int ssx3_gameplay_session_map_abort(struct ssx3_ui_context *,int *consumed);
int ssx3_gameplay_session_map_retire(struct ssx3_ui_context *);
int ssx3_gameplay_session_map_is_context(const struct ssx3_ui_context *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_session_map_abort_continue(struct ssx3_ui_context *,struct ssx3_sound_cancel_outcome *);
#endif
