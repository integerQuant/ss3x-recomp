#ifndef SSX3_NATIVE_GAMEPLAY_SNAPSHOT_PREFIX_H
#define SSX3_NATIVE_GAMEPLAY_SNAPSHOT_PREFIX_H
#include "native_sound_cancel_outcome.h"
struct ssx3_native_gameplay_state;
struct ssx3_replay_frame;
struct ssx3_surface_effect_snapshot_restore;
struct ssx3_gameplay_snapshot_prefix {
 struct ssx3_native_gameplay_state *game;
 struct ssx3_replay_frame *frame;
 struct ssx3_surface_effect_snapshot_restore *surface;
 unsigned stage,aborting,cancel_running;struct ssx3_sound_cancel_outcome cancel;
 int error;
};
int ssx3_gameplay_snapshot_prefix_write(struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *);
int ssx3_gameplay_snapshot_prefix_prepare(struct ssx3_gameplay_snapshot_prefix *,struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *,int *);
int ssx3_gameplay_snapshot_prefix_finish(struct ssx3_gameplay_snapshot_prefix *,int *);
int ssx3_gameplay_snapshot_prefix_restore(struct ssx3_gameplay_snapshot_prefix *,struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *,int *);
int ssx3_gameplay_snapshot_prefix_abort(struct ssx3_gameplay_snapshot_prefix *);
int ssx3_gameplay_snapshot_prefix_abort_continue(struct ssx3_gameplay_snapshot_prefix *,struct ssx3_sound_cancel_outcome *);
#endif
