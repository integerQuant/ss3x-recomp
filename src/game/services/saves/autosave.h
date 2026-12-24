#ifndef SSX3_AUTOSAVE_H
#define SSX3_AUTOSAVE_H
struct ssx3_native_first_state_process;
struct ssx3_native_gameplay_state;
void ssx3_autosave_rider_reward(struct ssx3_native_gameplay_state *,int);
void ssx3_autosave_request(struct ssx3_native_first_state_process *);
void ssx3_autosave_update(struct ssx3_native_first_state_process *);
int ssx3_autosave_drain(struct ssx3_native_first_state_process *);
#endif
