#ifndef SSX3_NATIVE_GRID_BASIC_REPLAY_H
#define SSX3_NATIVE_GRID_BASIC_REPLAY_H
#include "native_grid_basic_replay_prefix.h"
struct ssx3_grid_replay_actor_stage {
 struct ssx3_grid_basic_replay_attachments attachments;
 unsigned attached,stage;
 int error;
};
struct ssx3_grid_world;struct ssx3_grid_basic_actor;struct ssx3_grid_script_actor_services;struct ssx3_replay_frame;
struct ssx3_grid_class4_attachments;struct ssx3_grid_class4_controller;struct ssx3_grid_actor;struct ssx3_grid_object;
int ssx3_grid_replay_attachments_write(const struct ssx3_grid_class4_attachments *,const struct ssx3_grid_object *,const struct ssx3_grid_world *,struct ssx3_replay_frame *);
int ssx3_grid_replay_attachments_restore_begin(struct ssx3_grid_class4_attachments **,struct ssx3_grid_class4_controller **,struct ssx3_grid_actor *,struct ssx3_grid_object *,const struct ssx3_grid_script_actor_services *,struct ssx3_replay_frame *,struct ssx3_grid_basic_replay_attachments *);
int ssx3_grid_replay_attachments_restore_finish(struct ssx3_grid_class4_attachments *,struct ssx3_grid_object *,const struct ssx3_grid_script_actor_services *,struct ssx3_replay_frame *,const struct ssx3_grid_basic_replay_attachments *);
int ssx3_grid_replay_attachments_restore(struct ssx3_grid_class4_attachments **,struct ssx3_grid_class4_controller **,struct ssx3_grid_actor *,struct ssx3_grid_object *,const struct ssx3_grid_script_actor_services *,struct ssx3_replay_frame *);
int ssx3_grid_basic_replay_write(const struct ssx3_grid_basic_actor *,const struct ssx3_grid_world *,struct ssx3_replay_frame *);
int ssx3_grid_basic_replay_restore_begin(struct ssx3_grid_basic_actor **,const struct ssx3_grid_script_actor_services *,unsigned,struct ssx3_replay_frame *,struct ssx3_grid_replay_actor_stage *);
int ssx3_grid_basic_replay_restore_finish(struct ssx3_grid_basic_actor *,const struct ssx3_grid_script_actor_services *,struct ssx3_replay_frame *,struct ssx3_grid_replay_actor_stage *);
int ssx3_grid_basic_replay_restore(struct ssx3_grid_basic_actor **,const struct ssx3_grid_script_actor_services *,unsigned,struct ssx3_replay_frame *);
#endif
