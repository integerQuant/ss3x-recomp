#ifndef SSX3_NATIVE_GAMEPLAY_FINISHOV_H
#define SSX3_NATIVE_GAMEPLAY_FINISHOV_H
struct ssx3_native_gameplay_state;
struct ssx3_ui_context;
int ssx3_gameplay_finishov_is_context(const struct ssx3_ui_context *);
int ssx3_gameplay_finishov_retire_context(struct ssx3_native_gameplay_state *,struct ssx3_ui_context *);
int ssx3_gameplay_finishov_register(struct ssx3_native_gameplay_state *,unsigned);
#endif
