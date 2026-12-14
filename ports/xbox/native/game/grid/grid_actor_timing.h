#ifndef SSX3_NATIVE_GRID_ACTOR_TIMING_H
#define SSX3_NATIVE_GRID_ACTOR_TIMING_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_grid_actor_process;
struct ssx3_replay_frame;
struct ssx3_grid_collision_cache;
struct ssx3_grid_basic_actor;
struct ssx3_replay_timing_step;
struct ssx3_grid_basic_timing {
 unsigned script_due,crossing_due,started,endpoint_armed,step_seen,active;
 unsigned segment_count,receipt_count;
 float segments[16][2],receipts[17][2];
};
struct ssx3_grid_actor_timing {
 uint32_t bucket,source_class,source_id,has_object,object;
 uint32_t controller,pose_dirty,contact_rate,motion_rate,nodes;
 struct ssx3_grid_basic_timing *basic;
 float *values;
};
struct ssx3_grid_timing_image {
 uint64_t epoch,step,world_step,paused_ns;
 uint32_t legacy_tick,roster,next_id,next_class6_id;
 size_t count;
 struct ssx3_grid_actor_timing *actors;
 unsigned char *bodies;
 size_t body_size;
};
int ssx3_grid_basic_timing_capture(const struct ssx3_grid_basic_actor *,struct ssx3_grid_basic_timing *);
int ssx3_grid_basic_timing_restore(struct ssx3_grid_basic_actor *,const struct ssx3_grid_basic_timing *);
int ssx3_grid_timing_capture(struct ssx3_grid_actor_process *,const void *,const struct ssx3_replay_timing_step *,struct ssx3_grid_timing_image *);
int ssx3_grid_actor_physics_rejoin(struct ssx3_grid_actor_process *,const void *,const struct ssx3_replay_timing_step *,const struct ssx3_grid_timing_image *);
int ssx3_grid_timing_rebuilt(struct ssx3_grid_actor_process *,const struct ssx3_replay_timing_step *,const struct ssx3_grid_timing_image *);
int ssx3_grid_timing_restore(struct ssx3_grid_actor_process *,const void *,const struct ssx3_replay_timing_step *,const struct ssx3_grid_timing_image *,int);
int ssx3_grid_timing_encode(const struct ssx3_grid_timing_image *,const struct ssx3_replay_timing_step *,void **,size_t *);
int ssx3_grid_timing_decode(const void *,size_t,const struct ssx3_replay_timing_step *,struct ssx3_grid_timing_image *);
int ssx3_grid_timing_writing(const struct ssx3_grid_actor_process *,const struct ssx3_replay_frame *);
int ssx3_grid_timing_pack_bodies(struct ssx3_grid_timing_image *,struct ssx3_replay_frame *);
int ssx3_grid_timing_open_bodies(const struct ssx3_grid_timing_image *,struct ssx3_grid_collision_cache *,struct ssx3_replay_frame *);
void ssx3_grid_timing_close(struct ssx3_grid_timing_image *);
#endif
