#ifndef SSX3_NATIVE_REPLAY_ORIGINAL_H
#define SSX3_NATIVE_REPLAY_ORIGINAL_H
struct ssx3_native_gameplay_state;struct ssx3_replay_frame;
int ssx3_replay_original_frame(struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *,struct ssx3_replay_frame *);
int ssx3_replay_original_module(struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *,struct ssx3_replay_frame *);
int ssx3_replay_original_players(struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *,struct ssx3_replay_frame *);
int ssx3_replay_original_actors(struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *,struct ssx3_replay_frame *);
int ssx3_replay_original_focus(struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *,struct ssx3_replay_frame *);
#endif
