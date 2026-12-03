#ifndef SSX3_NATIVE_GRID_CHILD2_H
#define SSX3_NATIVE_GRID_CHILD2_H
#include "native_particle_curve.h"
#include <stdint.h>
struct ssx3_grid_particle_child;struct ssx3_grid_class4_attachments;
struct ssx3_native_game_process_context;struct ssx3_render_world;struct ssx3_grid_object;struct ssx3_renderer;
struct ssx3_grid_child2_parameters {struct ssx3_particle_emitter_parameters effect;int32_t part;float offset[3];};
int ssx3_grid_child2_attach(struct ssx3_grid_class4_attachments **,struct ssx3_native_game_process_context *,struct ssx3_render_world *,struct ssx3_grid_object *,const struct ssx3_grid_child2_parameters *);
int ssx3_grid_child2_frame(struct ssx3_grid_particle_child *);
int ssx3_grid_child2_draw(struct ssx3_grid_particle_child *,struct ssx3_renderer *);
int ssx3_grid_child2_status(const struct ssx3_grid_particle_child *,uint32_t *,int *,int *);
void ssx3_grid_child2_stop(struct ssx3_grid_particle_child *);
void ssx3_grid_child2_close(struct ssx3_grid_particle_child *);
struct ssx3_replay_frame;
int ssx3_grid_child2_replay_write(const struct ssx3_grid_particle_child *,struct ssx3_replay_frame *);
int ssx3_grid_child2_replay_restore(struct ssx3_grid_particle_child **,struct ssx3_native_game_process_context *,struct ssx3_render_world *,struct ssx3_grid_object *,struct ssx3_replay_frame *);
#endif
