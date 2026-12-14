#ifndef SSX3_NATIVE_PARTICLE_UPDATE_H
#define SSX3_NATIVE_PARTICLE_UPDATE_H
#include <stdint.h>
struct ssx3_menu_particle_collection;
struct ssx3_particle_process_inputs;
struct ssx3_render_world;
/* 134B50 for the source actor path whose separate view owner is null.
 * The actual scene, process RNG, noise and world are caller-owned. A
 * non-null view and unadmitted negative noise index fail explicitly. */
int ssx3_menu_particles_update_actor(struct ssx3_menu_particle_collection *,
 struct ssx3_render_world *,struct ssx3_particle_process_inputs *);
/* Player 134B50 reads its real +250 velocity and +3D0 contact normal. */
int ssx3_player_particles_update(struct ssx3_menu_particle_collection *,
 struct ssx3_render_world *,struct ssx3_particle_process_inputs *);
#endif
