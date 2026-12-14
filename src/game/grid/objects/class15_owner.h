#ifndef SSX3_NATIVE_GRID_CLASS15_OWNER_H
#define SSX3_NATIVE_GRID_CLASS15_OWNER_H
#include "grid/actors/actor_binding.h"
#include "scene/spatial/spatial_query.h"
#include <stdint.h>
struct ssx3_replay_frame;struct ssx3_grid_script_actor_services;struct ssx3_grid_object;struct ssx3_render_world;
struct ssx3_grid_class15_actor {
 struct ssx3_grid_actor actor;struct ssx3_scene_spatial_lifetime lifetime;
 struct ssx3_grid_object *object;const struct ssx3_render_world *render;
 float magnitude,step[2],angle[2];uint8_t flags[8];
};
struct ssx3_grid_class15_parameters {int32_t target;float magnitude,step[2];int32_t flags[8],reserved;};
int ssx3_grid_class15_replay_write(const struct ssx3_grid_class15_actor *,struct ssx3_replay_frame *);
int ssx3_grid_class15_replay_restore(struct ssx3_grid_class15_actor **,const struct ssx3_grid_script_actor_services *,unsigned,struct ssx3_replay_frame *);
int ssx3_grid_class15_open(struct ssx3_grid_class15_actor **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,const struct ssx3_grid_class15_parameters *);
int ssx3_grid_class15_frame(struct ssx3_grid_class15_actor *);
int ssx3_grid_class15_close(struct ssx3_grid_class15_actor **);
int ssx3_grid_script_create_class15(const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,const struct ssx3_grid_class15_parameters *);
#endif
