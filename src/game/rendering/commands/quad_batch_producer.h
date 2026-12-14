#ifndef SSX3_NATIVE_QUAD_BATCH_PRODUCER_H
#define SSX3_NATIVE_QUAD_BATCH_PRODUCER_H
#include "rendering/fonts/glyph_producer.h"
/* Pool ownership for the 1461F0 quad-batch command family. */
int ssx3_renderer_quad_batch_pools_open(struct ssx3_renderer *);
void ssx3_renderer_quad_batch_pools_close(struct ssx3_renderer *);
void ssx3_renderer_quad_batch_pool_reset(struct ssx3_renderer *,unsigned);
struct ssx3_native_sphere_particle {
 float position[3], parameters[3], scale;
};
struct ssx3_native_sphere_particle_group {
 int32_t count;
 const struct ssx3_native_sphere_particle *particles;
};
struct ssx3_native_sphere_group_ref { struct ssx3_native_sphere_particle_group *group; };
struct ssx3_native_sphere_group_collection {
 int32_t count;
 struct ssx3_native_sphere_group_ref *first;
};
struct ssx3_native_sphere_object {
 float lower[3],upper[3],translation[4];
 struct ssx3_native_sphere_group_collection *groups;
};
struct ssx3_native_sphere_effect { struct ssx3_render_state state; };
/* Owners admit the complete outer list, group pointers, live counts and
 * particle backing before entering the original effect operation. */
void ssx3_native_submit_sphere_effect(struct ssx3_renderer *,struct ssx3_command_banks *,
 struct ssx3_native_sphere_effect *,struct ssx3_native_sphere_object *const *,int32_t);
#endif
