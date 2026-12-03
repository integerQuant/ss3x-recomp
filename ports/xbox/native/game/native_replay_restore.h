#ifndef SSX3_NATIVE_REPLAY_RESTORE_H
#define SSX3_NATIVE_REPLAY_RESTORE_H
#include "native_gameplay_module_replay.h"
#include "native_avalanche_snapshot.h"
#include "native_grid_crowd2d.h"
#include "native_grid_actor_snapshot.h"
#include "native_player_focus_replay.h"
#include "native_replay_snapshot.h"
struct ssx3_native_sound_context;struct ssx3_renderer;
struct ssx3_replay_restore {
 struct ssx3_native_gameplay_state *game;
 struct ssx3_replay_frame *frame;
 struct ssx3_native_sound_context *sound;
 struct ssx3_renderer *renderer;
 struct ssx3_gameplay_module_replay_restore module;
 struct ssx3_avalanche_restore avalanche;
 struct ssx3_grid_crowd2d_restore crowd;
 struct ssx3_grid_actor_snapshot_restore actors;
 struct ssx3_player_focus_replay_restore focus;
 struct ssx3_replay_snapshot_refresh refresh;
 unsigned stage,frame_loan,aborting,crowd3d_started,effects_started;
 int error;
};
int ssx3_replay_restore_continue(struct ssx3_replay_restore *,struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *,struct ssx3_renderer *,struct ssx3_native_sound_context *,int *);
int ssx3_replay_restore_abort(struct ssx3_replay_restore *,int *);
#endif
