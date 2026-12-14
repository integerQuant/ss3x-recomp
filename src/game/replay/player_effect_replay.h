#ifndef SSX3_NATIVE_PLAYER_EFFECT_REPLAY_H
#define SSX3_NATIVE_PLAYER_EFFECT_REPLAY_H
struct ssx3_player_effect_process;
struct ssx3_replay_frame;
int ssx3_player_effect_replay_write(struct ssx3_player_effect_process *,struct ssx3_replay_frame *);
int ssx3_player_effect_replay_restore(struct ssx3_player_effect_process *,struct ssx3_replay_frame *);
#endif
