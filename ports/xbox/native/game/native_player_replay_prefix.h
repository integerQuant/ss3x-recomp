#ifndef SSX3_NATIVE_PLAYER_REPLAY_PREFIX_H
#define SSX3_NATIVE_PLAYER_REPLAY_PREFIX_H
struct ssx3_player;
struct ssx3_replay_frame;
int ssx3_player_replay_prefix_write(struct ssx3_player *,struct ssx3_replay_frame *);
int ssx3_player_replay_prefix_restore(struct ssx3_player *,struct ssx3_replay_frame *);
int ssx3_player_replay_prefix_original(struct ssx3_player *,struct ssx3_replay_frame *,struct ssx3_replay_frame *);
#endif
