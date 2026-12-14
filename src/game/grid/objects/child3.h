#ifndef SSX3_NATIVE_GRID_CHILD3_H
#define SSX3_NATIVE_GRID_CHILD3_H
#include <stdint.h>
struct ssx3_grid_particle_child;struct ssx3_grid_class4_attachments;struct ssx3_native_game_process_context;
struct ssx3_grid_object;struct ssx3_renderer;
struct ssx3_grid_child3_parameters {int32_t target,icon,part;float color[4],size;int32_t angular_step,reserved;};
int ssx3_grid_child3_attach(struct ssx3_grid_class4_attachments **,struct ssx3_native_game_process_context *,struct ssx3_grid_object *,const struct ssx3_grid_child3_parameters *);
void ssx3_grid_child3_frame(struct ssx3_grid_particle_child *);
int ssx3_grid_child3_draw(struct ssx3_grid_particle_child *,struct ssx3_renderer *);
struct ssx3_replay_frame;
int ssx3_grid_child3_replay_write(const struct ssx3_grid_particle_child *,struct ssx3_replay_frame *);
int ssx3_grid_child3_replay_restore(struct ssx3_grid_particle_child **,struct ssx3_native_game_process_context *,struct ssx3_grid_object *,struct ssx3_replay_frame *);
#endif
