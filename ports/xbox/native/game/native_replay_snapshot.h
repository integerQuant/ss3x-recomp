#ifndef SSX3_NATIVE_REPLAY_SNAPSHOT_H
#define SSX3_NATIVE_REPLAY_SNAPSHOT_H
struct ssx3_native_gameplay_state;struct ssx3_replay_frame;
int ssx3_replay_snapshot_write(struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *);
struct ssx3_replay_snapshot_refresh {struct ssx3_native_gameplay_state *game;unsigned stage,index;int error;};
int ssx3_replay_snapshot_refresh(struct ssx3_replay_snapshot_refresh *,struct ssx3_native_gameplay_state *,int *);
int ssx3_replay_snapshot_refresh_abort(struct ssx3_replay_snapshot_refresh *);
#endif
