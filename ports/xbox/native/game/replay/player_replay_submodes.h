#ifndef SSX3_NATIVE_PLAYER_REPLAY_SUBMODES_H
#define SSX3_NATIVE_PLAYER_REPLAY_SUBMODES_H
struct ssx3_player;
struct ssx3_replay_frame;
struct ssx3_renderer;
struct ssx3_player_effects_process;
int ssx3_player_replay_submodes_write(struct ssx3_replay_frame *,struct ssx3_player *);
int ssx3_player_replay_submodes_read(struct ssx3_replay_frame *,struct ssx3_player *,struct ssx3_renderer *,const struct ssx3_player_effects_process *);
#endif
