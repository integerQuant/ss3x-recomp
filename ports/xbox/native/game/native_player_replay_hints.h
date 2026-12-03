#ifndef SSX3_NATIVE_PLAYER_REPLAY_HINTS_H
#define SSX3_NATIVE_PLAYER_REPLAY_HINTS_H
struct ssx3_player;
struct ssx3_gameplay_world;
struct ssx3_replay_frame;
int ssx3_player_replay_hints_write(struct ssx3_player *,struct ssx3_gameplay_world *,struct ssx3_replay_frame *);
int ssx3_player_replay_hints_restore(struct ssx3_player *,struct ssx3_gameplay_world *,struct ssx3_replay_frame *);
#endif
