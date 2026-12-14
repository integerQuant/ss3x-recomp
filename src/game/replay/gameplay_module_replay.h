#ifndef SSX3_NATIVE_GAMEPLAY_MODULE_REPLAY_H
#define SSX3_NATIVE_GAMEPLAY_MODULE_REPLAY_H
#include "audio/process/sound_cancel_outcome.h"
#include "replay/gameplay_snapshot_prefix.h"
struct ssx3_native_gameplay_state;
struct ssx3_replay_frame;
struct ssx3_gameplay_module_replay_restore {
 struct ssx3_gameplay_snapshot_prefix prefix;
 struct ssx3_native_gameplay_state *game;
 struct ssx3_replay_frame *frame;
 unsigned stage,five_bound_here,special_bound_here,aborting,cancel_running;struct ssx3_sound_cancel_outcome cancel;
 int error;
};
int ssx3_gameplay_module_replay_preflight(struct ssx3_native_gameplay_state *,const struct ssx3_replay_frame *);
int ssx3_gameplay_module_replay_write(struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *);
int ssx3_gameplay_module_replay_prepare(struct ssx3_gameplay_module_replay_restore *,struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *,int *);
int ssx3_gameplay_module_replay_finish(struct ssx3_gameplay_module_replay_restore *,int *);
int ssx3_gameplay_module_replay_restore(struct ssx3_gameplay_module_replay_restore *,struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *,int *);
int ssx3_gameplay_module_replay_abort(struct ssx3_gameplay_module_replay_restore *);
int ssx3_replay_original_module(struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *,struct ssx3_replay_frame *);
int ssx3_gameplay_module_replay_abort_continue(struct ssx3_gameplay_module_replay_restore *,struct ssx3_sound_cancel_outcome *);
#endif
