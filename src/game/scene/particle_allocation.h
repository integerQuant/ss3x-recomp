#ifndef SSX3_NATIVE_PARTICLE_ALLOCATION_H
#define SSX3_NATIVE_PARTICLE_ALLOCATION_H
#include <stdint.h>
struct ssx3_menu_particle_collection;
struct ssx3_render_state;
struct ssx3_game_random;
/* 135300: -1 in slot_out is the actual full collection; failure retains
 * any already published partial effect for the genuine collection cleanup. */
int ssx3_menu_particles_create_effect(struct ssx3_menu_particle_collection *,
 unsigned preset_index,int32_t attachment,const float matrix[16],
 const float initial_vector[4],const struct ssx3_render_state *,
 struct ssx3_game_random *,int32_t *slot_out);
#endif
