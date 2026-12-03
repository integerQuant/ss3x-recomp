#ifndef SSX3_NATIVE_PLAYER_REPLAY_TRACK_H
#define SSX3_NATIVE_PLAYER_REPLAY_TRACK_H
struct ssx3_player;
struct ssx3_replay_frame;
int ssx3_player_replay_track_write(struct ssx3_player *,struct ssx3_replay_frame *);
int ssx3_player_replay_track_restore(struct ssx3_player *,struct ssx3_replay_frame *);
int ssx3_player_replay_finish_restore(struct ssx3_player *);
#endif
