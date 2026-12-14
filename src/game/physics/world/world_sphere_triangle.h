#ifndef SSX3_NATIVE_WORLD_SPHERE_TRIANGLE_H
#define SSX3_NATIVE_WORLD_SPHERE_TRIANGLE_H
#include "physics/contacts/collision.h"
/* 1F3140: returns the original hit; outputs change only on hit. */
int ssx3_world_sphere_triangle(const struct ssx3_player_collision_body *,const float[4],const float[4],const float[4],const float[4],float[4],float[4]);
int ssx3_world_sphere_triangle_contact(const struct ssx3_player_collision_body *,const float[4],const float[4],const float[4],const float[4],float[4],float[4],float *);
int ssx3_world_sphere_triangle_two_sided(const struct ssx3_player_collision_body *,const float[4],const float[4],const float[4],const float[4],const float[4],float[4],float[4],float *);
void ssx3_world_contact_normalize(const float[4],float[4],float *);
/* 1FAA10: actual point-in-triangle consumer. */
int ssx3_world_triangle_contains(const float[4],const float[4],const float[4],const float[4]);
#endif
