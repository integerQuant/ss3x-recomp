#ifndef SSX3_NATIVE_GAMEPLAY_SIMULATION_FRAME_H
#define SSX3_NATIVE_GAMEPLAY_SIMULATION_FRAME_H
struct ssx3_native_gameplay_state;
int ssx3_gameplay_simulation_frame(struct ssx3_native_gameplay_state *,int *);
int ssx3_gameplay_simulation_frame_abort(struct ssx3_native_gameplay_state *,int *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_simulation_frame_abort_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
#endif
