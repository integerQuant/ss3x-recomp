#ifndef SSX3_NATIVE_GAMEPLAY_LODGE_PROMPT_H
#define SSX3_NATIVE_GAMEPLAY_LODGE_PROMPT_H
struct ssx3_native_gameplay_state;
struct ssx3_ui_context;
int ssx3_gameplay_lodge_prompt_is_context(const struct ssx3_ui_context *);
int ssx3_gameplay_lodge_prompt_open(struct ssx3_native_gameplay_state *,struct ssx3_ui_context **);
int ssx3_gameplay_lodge_prompt_retire(struct ssx3_ui_context *);
int ssx3_gameplay_lodge_prompt_abort(struct ssx3_ui_context *,int *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_lodge_prompt_abort_continue(struct ssx3_ui_context *,struct ssx3_sound_cancel_outcome *);
#endif
