#ifndef SSX3_NATIVE_GAMEPLAY_REPLAY_RECORDING_H
#define SSX3_NATIVE_GAMEPLAY_REPLAY_RECORDING_H
struct ssx3_native_gameplay_state;
/* CCD5A/CCD60: called by GameModule loader after +34 publication. */
int ssx3_native_gameplay_initialize_replay_recording(struct ssx3_native_gameplay_state *);
#endif
