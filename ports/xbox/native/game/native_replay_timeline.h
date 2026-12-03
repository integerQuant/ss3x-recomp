#ifndef SSX3_NATIVE_REPLAY_TIMELINE_H
#define SSX3_NATIVE_REPLAY_TIMELINE_H
#include "native_replay_restore.h"
#include "native_replay_saved.h"
#include "native_game_view_controller.h"
#include <stdint.h>
struct ssx3_native_replay;
struct ssx3_native_replay_seek {
 struct ssx3_replay_restore restore;
 struct ssx3_native_replay *owner;
 struct ssx3_native_gameplay_state *game;
 struct ssx3_replay_frame *frame;
 unsigned stage,input;
 int error;
};
struct ssx3_native_replay_timeline {
 struct ssx3_native_gameplay_state *game;struct ssx3_replay_frame *return_frame;
 struct ssx3_native_replay_seek seek;
 struct ssx3_native_replay_saved_restore saved;
 struct ssx3_game_view_replay_operation camera;
 size_t trigger_cursor;unsigned stage,view,abort_stage,abort_view,camera_damaged;int error,abort_error,selection;
};
int ssx3_native_replay_timeline_frame(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *);
int ssx3_native_replay_timeline_stop(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *,int *);
int ssx3_native_replay_timeline_abort(struct ssx3_native_replay *,int *);
int ssx3_native_replay_skip_simulation(const struct ssx3_native_replay *);
int ssx3_native_replay_select_frame(struct ssx3_native_replay *,struct ssx3_replay_frame *);
int ssx3_native_replay_seek_frame(struct ssx3_native_replay_seek *,struct ssx3_native_replay *,struct ssx3_native_gameplay_state *,struct ssx3_renderer *,struct ssx3_native_sound_context *,int *);
int ssx3_native_replay_seek_abort(struct ssx3_native_replay_seek *,int *);
#endif
