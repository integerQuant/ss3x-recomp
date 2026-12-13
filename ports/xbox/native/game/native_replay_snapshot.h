#ifndef SSX3_NATIVE_REPLAY_SNAPSHOT_H
#define SSX3_NATIVE_REPLAY_SNAPSHOT_H
#include "native_sound_cancel_outcome.h"
struct ssx3_native_gameplay_state;struct ssx3_replay_frame;struct ssx3_player;struct ssx3_game_view;
#include <stdint.h>
int ssx3_replay_snapshot_split(struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *,uint32_t *);
int ssx3_replay_snapshot_write(struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *);
struct ssx3_replay_snapshot_refresh {struct ssx3_native_gameplay_state *game;struct ssx3_player *nearby_owner;struct ssx3_game_view *view_owner;unsigned stage,index,view_started,cancel_running,cancelling;int error;struct ssx3_sound_cancel_outcome cancel;};
int ssx3_replay_snapshot_refresh(struct ssx3_replay_snapshot_refresh *,struct ssx3_native_gameplay_state *,int *);
int ssx3_replay_snapshot_refresh_abort(struct ssx3_replay_snapshot_refresh *);
int ssx3_replay_snapshot_refresh_abort_continue(struct ssx3_replay_snapshot_refresh *,struct ssx3_sound_cancel_outcome *);
#endif
