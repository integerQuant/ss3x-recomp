#ifndef SSX3_NATIVE_MESH_STRIP_EFFECT_OWNER_H
#define SSX3_NATIVE_MESH_STRIP_EFFECT_OWNER_H
#include "native_mesh_strip_producer.h"
/* The actual effect owns the drawable and its separate CPU position array. */
struct ssx3_mesh_strip_effect_owner {
 struct ssx3_mesh_strip_drawable *drawable;
 float *positions;
};
int ssx3_mesh_strip_effect_release(struct ssx3_mesh_strip_effect_owner *);
#endif
