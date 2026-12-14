#ifndef SSX3_NATIVE_GRID_SCHEDULER_H
#define SSX3_NATIVE_GRID_SCHEDULER_H
#include "grid/resources/descriptor.h"
/* Source-owned mutable group state and the decoded descriptor, not a copy of
 * original serialized object layouts. The enclosing actor serializes updates. */
struct ssx3_grid_group_state {uint32_t state;uint8_t pinned,reload_requested;float priority;
 int32_t last_request,retire_frame;};
struct ssx3_grid_scheduler {
 struct ssx3_grid_world *world;
 const struct ssx3_grid_descriptor *descriptor;
 struct ssx3_grid_group_state *groups;
 char *stream_path;
 int32_t expiration_ticks;
 uint16_t texture_base;
};
int ssx3_grid_scheduler_open(struct ssx3_grid_scheduler *,struct ssx3_grid_world *,
 const struct ssx3_grid_descriptor *,const char *,int32_t,uint16_t);
int ssx3_grid_scheduler_close(struct ssx3_grid_scheduler *);
int ssx3_grid_scheduler_request(struct ssx3_grid_scheduler *,size_t,float,int32_t);
int ssx3_grid_scheduler_pin(struct ssx3_grid_scheduler *,size_t,int);
int ssx3_grid_scheduler_unpin(struct ssx3_grid_scheduler *,size_t,int32_t);
/* 1A4B80: descriptor/section update occurs before this function. */
int ssx3_grid_scheduler_tick(struct ssx3_grid_scheduler *,int32_t);
int ssx3_grid_scheduler_refresh(struct ssx3_grid_scheduler *,int32_t);
int ssx3_grid_scheduler_pump(struct ssx3_grid_scheduler *);
#endif
