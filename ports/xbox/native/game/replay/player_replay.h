#ifndef SSX3_NATIVE_PLAYER_REPLAY_H
#define SSX3_NATIVE_PLAYER_REPLAY_H
struct ssx3_player;
struct ssx3_gameplay_world;
struct ssx3_replay_frame;
struct ssx3_renderer;
struct ssx3_player_effects_process;
int ssx3_player_replay_write(struct ssx3_player *,struct ssx3_gameplay_world *,struct ssx3_replay_frame *);
int ssx3_player_replay_restore(struct ssx3_player *,struct ssx3_gameplay_world *,struct ssx3_replay_frame *,struct ssx3_renderer *,const struct ssx3_player_effects_process *);
#endif
