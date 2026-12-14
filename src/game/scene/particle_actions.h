#ifndef SSX3_NATIVE_PARTICLE_ACTIONS_H
#define SSX3_NATIVE_PARTICLE_ACTIONS_H
#include "frontend/scenes/auxiliary.h"
#include <stdint.h>
struct ssx3_menu_actor;
struct ssx3_menu_particle_collection;
/* The 13F7C0 owner has 15 actual slots. Payload words are meaningful only
 * while the corresponding effect index is live. */
struct ssx3_menu_particle_action {
 int32_t effect_index,first,second;
};
struct ssx3_menu_particle_actions {
 struct ssx3_menu_auxiliary base;
 struct ssx3_menu_actor *actor;
 struct ssx3_menu_particle_collection *collection;
 uint8_t enabled,closing_index;
 int32_t state;
 struct ssx3_menu_particle_action slot[15];
};
int ssx3_menu_particle_actions_create(struct ssx3_menu_particle_actions **,
 struct ssx3_menu_actor *,struct ssx3_menu_particle_collection *);
#endif
