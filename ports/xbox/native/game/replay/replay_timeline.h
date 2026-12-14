#ifndef SSX3_NATIVE_REPLAY_TIMELINE_H
#define SSX3_NATIVE_REPLAY_TIMELINE_H
#include "audio/sound_cancel_outcome.h"
#include "replay/replay_restore.h"
#include "replay/replay_saved.h"
#include "gameplay/game_view_controller.h"
#include <stdint.h>
struct ssx3_native_replay;
struct ssx3_native_replay_seek {
 struct ssx3_replay_timed_seek *timed;
 struct ssx3_replay_timed_state *displaced;
 struct ssx3_replay_restore restore;
 struct ssx3_replay_restore_scope scope;struct ssx3_replay_restore_scope *scope_loan;
 struct ssx3_native_replay *owner;
 struct ssx3_native_gameplay_state *game;
 struct ssx3_replay_frame *frame;
 struct ssx3_sound_cancel_outcome cancel;unsigned cancel_running,cancelling;
 unsigned stage,input,frame_loan,owns_scope;
 int error;
};
struct ssx3_native_replay_timeline {
 struct ssx3_native_gameplay_state *game;struct ssx3_replay_frame *return_frame,*target;
 struct ssx3_replay_restore_scope scope;struct ssx3_replay_restore_scope *scope_loan;unsigned owns_scope;
 struct ssx3_native_replay_seek seek;
 struct ssx3_native_replay_saved_restore saved;
 struct ssx3_game_view_replay_operation camera;
 size_t trigger_cursor;uint32_t tick;unsigned timed_return;
 const void *stop_owner,*begin_owner;
 int32_t entry_state;
 unsigned recovering_loop,kind,stage,view,abort_stage,abort_view,abort_frame_view,abort_music_stage,camera_damaged,highlight,no_music,action,frame_step,music_entered,music_attempt,music_leave,trigger_published,resume_record,redraw_remaining;
 struct ssx3_sound_cancel_outcome cancel;unsigned cancel_running,cancelling;
 int error,abort_error,selection;int32_t final_state,old_state;
};
int ssx3_native_replay_paused_views(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *);
int ssx3_native_replay_request_loop(struct ssx3_native_replay *);
int ssx3_native_replay_poll_controls(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *,unsigned,int *,int *);
int ssx3_native_replay_controls_abort(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *,int *);
int ssx3_native_replay_controls_exit_complete(struct ssx3_native_replay *);
int ssx3_native_replay_timeline_begin_owned(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *,const void *,struct ssx3_replay_frame *,unsigned,unsigned,int32_t);
int ssx3_native_replay_timeline_begin_pending(const struct ssx3_native_replay *,const struct ssx3_native_gameplay_state *,const void *);
int ssx3_native_replay_timeline_begin_retained(const struct ssx3_native_replay *,const struct ssx3_native_gameplay_state *,const void *);
int ssx3_native_replay_timeline_begin_abort_continue(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_replay_timeline_begin(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *,unsigned,unsigned,int32_t);
int ssx3_native_replay_timeline_frame(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *);
int ssx3_native_replay_timeline_stop_continue(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *,const void *,int *,int *);
int ssx3_native_replay_timeline_stop_retained(const struct ssx3_native_replay *,const struct ssx3_native_gameplay_state *,const void *);
int ssx3_native_replay_timeline_stop(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *,int *);
int ssx3_native_replay_timeline_abort(struct ssx3_native_replay *,int *);
int ssx3_native_replay_skip_simulation(const struct ssx3_native_replay *);
int ssx3_native_replay_select_frame(struct ssx3_native_replay *,struct ssx3_replay_frame *);
int ssx3_native_replay_seek_frame(struct ssx3_native_replay_seek *,struct ssx3_native_replay *,struct ssx3_native_gameplay_state *,struct ssx3_renderer *,struct ssx3_native_sound_context *,int *);
int ssx3_native_replay_seek_abort(struct ssx3_native_replay_seek *,int *);
int ssx3_native_replay_timeline_abort_continue(struct ssx3_native_replay *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_replay_controls_abort_continue(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_replay_seek_abort_continue(struct ssx3_native_replay_seek *,struct ssx3_sound_cancel_outcome *);
#endif
