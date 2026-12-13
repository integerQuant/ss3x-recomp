#ifndef SSX3_NATIVE_GRID_BASIC_REPLAY_PREFIX_H
#define SSX3_NATIVE_GRID_BASIC_REPLAY_PREFIX_H
#include <stdint.h>
struct ssx3_grid_basic_actor;struct ssx3_replay_frame;struct ssx3_grid_class4_attachments;
struct ssx3_grid_basic_replay_prefix {
 uint32_t type,id,object,flags;int32_t countdown;float blend;uint8_t suppress,attached;
};
struct ssx3_grid_basic_replay_attachments {uint32_t flags,controller_type,impulse_type,particle_count,spline_count;uint8_t particle_types[32];};
struct ssx3_grid_basic_replay_suffix {
 float position,previous_position,previous_a,previous_b;uint8_t changed;
 int16_t mode;uint8_t enabled,finished;int32_t delay;float step,lower,upper;
 uint32_t receipt_count;float receipts[17][2];
};
int ssx3_grid_basic_replay_write_prefix(const struct ssx3_grid_basic_actor *,struct ssx3_replay_frame *);
int ssx3_grid_replay_write_attachments_header(const struct ssx3_grid_class4_attachments *,struct ssx3_replay_frame *);
int ssx3_grid_basic_replay_write_attachments_header(const struct ssx3_grid_basic_actor *,struct ssx3_replay_frame *);
int ssx3_grid_basic_replay_write_suffix(const struct ssx3_grid_basic_actor *,struct ssx3_replay_frame *);
int ssx3_grid_basic_replay_read_attachments_header(struct ssx3_grid_basic_replay_attachments *,struct ssx3_replay_frame *);
int ssx3_grid_basic_replay_read_prefix(struct ssx3_grid_basic_replay_prefix *,struct ssx3_replay_frame *);
int ssx3_grid_basic_replay_read_suffix(struct ssx3_grid_basic_replay_suffix *,struct ssx3_replay_frame *);
struct ssx3_grid_script_actor_services;
int ssx3_grid_basic_replay_open(struct ssx3_grid_basic_actor **,const struct ssx3_grid_script_actor_services *,unsigned,const struct ssx3_grid_basic_replay_prefix *);
int ssx3_grid_basic_replay_finish(struct ssx3_grid_basic_actor *,const struct ssx3_grid_basic_replay_suffix *);
#endif
