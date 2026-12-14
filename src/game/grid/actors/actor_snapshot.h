#ifndef SSX3_NATIVE_GRID_ACTOR_SNAPSHOT_H
#define SSX3_NATIVE_GRID_ACTOR_SNAPSHOT_H
#include "grid/actors/script_actor_ops.h"
#include <stdint.h>
#include "audio/process/sound_cancel_outcome.h"
#include "replay/replay_frames.h"
struct ssx3_replay_frame;
struct ssx3_grid_actor_restore_plan;struct ssx3_grid_actor_snapshot_producer;
struct ssx3_grid_class4_actor;struct ssx3_grid_class9_actor;struct ssx3_grid_basic_actor;
struct ssx3_grid_disabled_actor;struct ssx3_grid_class0_actor;
struct ssx3_grid_hidden_paths;struct ssx3_player_rail;
struct ssx3_grid_actor_snapshot_restore {
 struct ssx3_grid_script_actor_services services;
 struct ssx3_replay_frame *frame;
 struct ssx3_grid_actor_restore_plan *plan;struct ssx3_replay_frame record_view;
 uint32_t plan_end;unsigned record_active,aborting;
 struct ssx3_grid_actor_snapshot_producer *producers;size_t producer_count,produced;
 struct ssx3_grid_class4_actor *partial_class4;struct ssx3_grid_class9_actor *partial_class9;struct ssx3_grid_basic_actor *partial_basic;
 struct ssx3_grid_disabled_actor *partial_class7,*partial_class8,*partial_class10,*partial_class11,*partial_class16,*partial_class19,*partial_class22;
 struct ssx3_grid_class0_actor *partial_class17;
 struct ssx3_grid_class5_actor *partial_class5;
 struct ssx3_grid_class14_actor *partial_class14;struct ssx3_grid_class15_actor *partial_class15;
 struct ssx3_grid_hidden_paths *partial_hidden_paths;
 struct ssx3_player_rail *partial_rail;
 int32_t count,restored;
 unsigned bucket,stage,flush_pending,flush_handed_off;
 int error;struct ssx3_sound_cancel_outcome cancel;unsigned cancel_running;
};
struct ssx3_grid_actor;
int ssx3_grid_actor_snapshot_supported(const struct ssx3_grid_actor *);
int ssx3_grid_actor_snapshot_bucket8_write(struct ssx3_grid_actor_process *,struct ssx3_replay_frame *,uint32_t *);
int ssx3_grid_actor_snapshot_bucket8_restore(struct ssx3_grid_actor_snapshot_restore *,const struct ssx3_grid_script_actor_services *,struct ssx3_replay_frame *,int *);
int ssx3_grid_actor_snapshot_write(struct ssx3_grid_actor_process *,unsigned,struct ssx3_replay_frame *,uint32_t *);
int ssx3_grid_actor_snapshot_restore_producers(struct ssx3_grid_actor_snapshot_restore *,const struct ssx3_grid_script_actor_services *,unsigned,struct ssx3_replay_frame *,int *);
int ssx3_grid_actor_snapshot_restore(struct ssx3_grid_actor_snapshot_restore *,const struct ssx3_grid_script_actor_services *,unsigned,struct ssx3_replay_frame *,int *);
int ssx3_grid_actor_snapshot_abort(struct ssx3_grid_actor_snapshot_restore *);
int ssx3_grid_actor_snapshot_abort_continue(struct ssx3_grid_actor_snapshot_restore *,struct ssx3_sound_cancel_outcome *);
#endif
