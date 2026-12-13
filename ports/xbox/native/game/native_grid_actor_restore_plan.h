#ifndef SSX3_NATIVE_GRID_ACTOR_RESTORE_PLAN_H
#define SSX3_NATIVE_GRID_ACTOR_RESTORE_PLAN_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_replay_frame;struct ssx3_grid_actor_restore_plan;
struct ssx3_grid_actor_restore_record {
 uint32_t offset,bytes,source_id,object;
 size_t source_ordinal;
 unsigned source_class,has_object,produces_clones,controller_type;
};
int ssx3_grid_actor_restore_plan_inspect(const unsigned char *,uint32_t,const uint32_t *,size_t,
 struct ssx3_grid_actor_restore_record *,size_t,uint32_t *);
int ssx3_grid_actor_restore_plan_open(struct ssx3_replay_frame *,unsigned,struct ssx3_grid_actor_restore_plan **);
size_t ssx3_grid_actor_restore_plan_producer_count(const struct ssx3_grid_actor_restore_plan *);
size_t ssx3_grid_actor_restore_plan_count(const struct ssx3_grid_actor_restore_plan *);
uint32_t ssx3_grid_actor_restore_plan_end(const struct ssx3_grid_actor_restore_plan *);
int ssx3_grid_actor_restore_plan_record(const struct ssx3_grid_actor_restore_plan *,size_t,struct ssx3_grid_actor_restore_record *);
int ssx3_grid_actor_restore_plan_saved_record(const struct ssx3_grid_actor_restore_plan *,size_t,struct ssx3_grid_actor_restore_record *);
int ssx3_grid_actor_restore_plan_bind_saved_record(const struct ssx3_grid_actor_restore_plan *,size_t,struct ssx3_replay_frame *);
int ssx3_grid_actor_restore_plan_bind_record(const struct ssx3_grid_actor_restore_plan *,size_t,struct ssx3_replay_frame *);
int ssx3_grid_actor_restore_plan_close(struct ssx3_grid_actor_restore_plan **);
#endif
