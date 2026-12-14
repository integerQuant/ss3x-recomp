#ifndef SSX3_NATIVE_REPLAY_SAVED_H
#define SSX3_NATIVE_REPLAY_SAVED_H
#include "audio/process/sound_cancel_outcome.h"
#include "replay/replay_restore.h"
struct ssx3_native_replay;
struct ssx3_native_replay_saved_restore {
 struct ssx3_replay_restore restore;
 struct ssx3_replay_timed_seek *timed;
 struct ssx3_replay_restore_scope scope;struct ssx3_replay_restore_scope *scope_loan;unsigned owns_scope;
 struct ssx3_native_replay *owner;
 struct ssx3_native_gameplay_state *game;
 struct ssx3_replay_frame *frame;
 void (*on_restored)(void *,struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *,unsigned);void *observer_context;
 struct ssx3_sound_cancel_outcome cancel;unsigned cancel_running,cancelling;
 unsigned stage,frame_loan;
 int error;
};
int ssx3_native_replay_save_frame(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *);
int ssx3_native_replay_restore_saved(struct ssx3_native_replay_saved_restore *,struct ssx3_native_replay *,struct ssx3_native_gameplay_state *,struct ssx3_renderer *,struct ssx3_native_sound_context *,int *);
int ssx3_native_replay_restore_saved_pending(const struct ssx3_native_replay_saved_restore *);
int ssx3_native_replay_restore_saved_abort(struct ssx3_native_replay_saved_restore *,int *);
int ssx3_native_replay_restoring_saved(const struct ssx3_native_replay *,const struct ssx3_replay_frame *);
int ssx3_native_replay_restore_saved_abort_continue(struct ssx3_native_replay_saved_restore *,struct ssx3_sound_cancel_outcome *);
#endif
