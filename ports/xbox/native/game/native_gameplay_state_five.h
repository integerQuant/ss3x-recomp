#ifndef SSX3_NATIVE_GAMEPLAY_STATE_FIVE_H
#define SSX3_NATIVE_GAMEPLAY_STATE_FIVE_H
struct ssx3_native_gameplay_state;
int ssx3_gameplay_state_five_can_bind(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_five_bind(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_five_unbind(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_five_enter(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_five_update(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_five_exit(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_five_abort(struct ssx3_native_gameplay_state *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_state_five_abort_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
#endif
