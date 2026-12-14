#ifndef SSX3_NATIVE_GRID_CHILD1_REPLAY_H
#define SSX3_NATIVE_GRID_CHILD1_REPLAY_H
struct ssx3_grid_particle_child;struct ssx3_grid_object;struct ssx3_replay_frame;struct ssx3_render_world;struct ssx3_native_game_process_context;
int ssx3_grid_child1_replay_write(const struct ssx3_grid_particle_child *,const struct ssx3_grid_object *,struct ssx3_replay_frame *);
int ssx3_grid_child1_replay_restore(struct ssx3_grid_particle_child **,struct ssx3_native_game_process_context *,struct ssx3_render_world *,struct ssx3_grid_object *,struct ssx3_replay_frame *);
#endif
