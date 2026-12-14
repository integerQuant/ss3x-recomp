#ifndef SSX3_NATIVE_REPLAY_RESTORE_H
#define SSX3_NATIVE_REPLAY_RESTORE_H
#include "audio/sound_cancel_outcome.h"
#include "replay/gameplay_module_replay.h"
#include "services/actor.h"
#include "grid/avalanche_snapshot.h"
#include "rendering/grid_crowd2d.h"
#include "grid/grid_actor_snapshot.h"
#include "replay/player_focus_replay.h"
#include "replay/replay_snapshot.h"
struct ssx3_native_sound_context;struct ssx3_renderer;struct ssx3_native_actor;
struct ssx3_replay_restore_scope {
 struct ssx3_native_gameplay_state *game;
 struct ssx3_native_actor *actor;
 const void *owner;
 int (*cancel)(void *,struct ssx3_sound_cancel_outcome *);
 void *cancel_context;
 struct ssx3_replay_timed_seek *timed_seek;
 const struct ssx3_replay_frame *timed_frame;
 unsigned restore_users,cancelling,views_only;
};
enum ssx3_replay_source_frame {SSX3_REPLAY_SOURCE_STREAM=1,SSX3_REPLAY_SOURCE_UI,SSX3_REPLAY_SOURCE_SIMULATION};
int ssx3_replay_restore_frame_enter(struct ssx3_native_gameplay_state *,struct ssx3_native_actor_operation *,enum ssx3_replay_source_frame);
int ssx3_replay_restore_frame_leave(struct ssx3_native_gameplay_state *,struct ssx3_native_actor_operation *);
int ssx3_replay_restore_admit_frame(const struct ssx3_native_gameplay_state *);
int ssx3_replay_view_scope_begin(struct ssx3_replay_restore_scope *,struct ssx3_native_gameplay_state *,const void *);
int ssx3_replay_restore_scope_begin(struct ssx3_replay_restore_scope *,struct ssx3_native_gameplay_state *,const void *);
int ssx3_replay_restore_scope_set_cancel(struct ssx3_replay_restore_scope *,int (*)(void *,struct ssx3_sound_cancel_outcome *),void *);
int ssx3_replay_restore_scope_cancel(struct ssx3_replay_restore_scope *,int *);
int ssx3_replay_restore_scope_end(struct ssx3_replay_restore_scope *);
int ssx3_replay_restore_scope_current(const struct ssx3_native_gameplay_state *);
int ssx3_replay_restore_scope_call(struct ssx3_replay_restore_scope *,void (*)(void *),void *,int *);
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
 struct ssx3_replay_restore_scope scope;
 struct ssx3_replay_restore_scope *scope_loan;
 struct ssx3_sound_cancel_outcome cancel;unsigned cancel_running;
 unsigned pending,stage,frame_loan,aborting,crowd_started,crowd3d_started,effects_started,queries_retired,surface_retire,actor_domain;
 int error;
};
int ssx3_replay_restore_continue(struct ssx3_replay_restore *,struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *,struct ssx3_renderer *,struct ssx3_native_sound_context *,int *);
int ssx3_replay_restore_continue_scoped(struct ssx3_replay_restore *,struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *,struct ssx3_renderer *,struct ssx3_native_sound_context *,struct ssx3_replay_restore_scope *,int *);
int ssx3_replay_restore_pending(const struct ssx3_replay_restore *);
int ssx3_replay_restore_abort(struct ssx3_replay_restore *,int *);
int ssx3_replay_restore_scope_cancel_continue(struct ssx3_replay_restore_scope *,struct ssx3_sound_cancel_outcome *);
int ssx3_replay_restore_abort_continue(struct ssx3_replay_restore *,struct ssx3_sound_cancel_outcome *);
#endif
