#ifndef SSX3_NATIVE_WSCRIPT_REPLAY_H
#define SSX3_NATIVE_WSCRIPT_REPLAY_H
struct ssx3_wscript_process;struct ssx3_replay_frame;
int ssx3_wscript_replay_write(struct ssx3_wscript_process *,struct ssx3_replay_frame *);
int ssx3_wscript_replay_restore(struct ssx3_wscript_process *,struct ssx3_replay_frame *);
#endif
