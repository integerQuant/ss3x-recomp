#ifndef SSX3_NATIVE_PLAYER_FOCUS_REPLAY_H
#define SSX3_NATIVE_PLAYER_FOCUS_REPLAY_H
#include "native_sound_cancel_outcome.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_player_focus_list;struct ssx3_grid_actor_change_queue;struct ssx3_grid_script_actor_services;struct ssx3_replay_frame;struct ssx3_grid_object;
struct ssx3_player_focus_replay_restore {
 struct ssx3_player_focus_list *focus;struct ssx3_grid_actor_change_queue *queue;struct ssx3_replay_frame *frame;
 struct ssx3_grid_object **objects;uint32_t *flags;size_t count,read;unsigned stage;int error;
};
int ssx3_player_focus_replay_write(const struct ssx3_player_focus_list *,const struct ssx3_grid_actor_change_queue *,struct ssx3_replay_frame *);
int ssx3_player_focus_replay_restore(struct ssx3_player_focus_replay_restore *,struct ssx3_player_focus_list *,struct ssx3_grid_actor_change_queue *,const struct ssx3_grid_script_actor_services *,struct ssx3_replay_frame *,int *);
int ssx3_player_focus_replay_abort(struct ssx3_player_focus_replay_restore *);
int ssx3_player_focus_replay_abort_continue(struct ssx3_player_focus_replay_restore *,struct ssx3_sound_cancel_outcome *);
#endif
