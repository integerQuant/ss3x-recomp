#ifndef SSX3_NATIVE_GRID_CLASS15_VELOCITY_H
#define SSX3_NATIVE_GRID_CLASS15_VELOCITY_H
#include <stdint.h>
struct ssx3_grid_class15_actor;struct ssx3_player_ground_contact;
/* 1DD290 uses the actor root and unscaled authored part hierarchy. */
int ssx3_grid_class15_surface_velocity(const struct ssx3_grid_class15_actor *,struct ssx3_player_ground_contact *);
#endif
