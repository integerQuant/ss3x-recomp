#ifndef SSX3_NATIVE_GRID_ACTOR_SNAPSHOT_H
#define SSX3_NATIVE_GRID_ACTOR_SNAPSHOT_H
#include "native_grid_script_actor_ops.h"
#include <stdint.h>
struct ssx3_replay_frame;
struct ssx3_grid_class4_actor;struct ssx3_grid_class9_actor;struct ssx3_grid_basic_actor;
struct ssx3_grid_disabled_actor;struct ssx3_grid_class0_actor;
struct ssx3_grid_actor_snapshot_restore {
 struct ssx3_grid_script_actor_services services;
 struct ssx3_replay_frame *frame;
 struct ssx3_grid_class4_actor *partial_class4;struct ssx3_grid_class9_actor *partial_class9;struct ssx3_grid_basic_actor *partial_basic;
 struct ssx3_grid_disabled_actor *partial_class8,*partial_class10,*partial_class11,*partial_class16;
 struct ssx3_grid_class0_actor *partial_class17;
 int32_t count,restored;
 unsigned bucket,stage;
 int error;
};
int ssx3_grid_actor_snapshot_bucket8_write(struct ssx3_grid_actor_process *,struct ssx3_replay_frame *,uint32_t *);
int ssx3_grid_actor_snapshot_bucket8_restore(struct ssx3_grid_actor_snapshot_restore *,const struct ssx3_grid_script_actor_services *,struct ssx3_replay_frame *,int *);
int ssx3_grid_actor_snapshot_write(struct ssx3_grid_actor_process *,unsigned,struct ssx3_replay_frame *,uint32_t *);
int ssx3_grid_actor_snapshot_restore(struct ssx3_grid_actor_snapshot_restore *,const struct ssx3_grid_script_actor_services *,unsigned,struct ssx3_replay_frame *,int *);
int ssx3_grid_actor_snapshot_abort(struct ssx3_grid_actor_snapshot_restore *);
#endif
