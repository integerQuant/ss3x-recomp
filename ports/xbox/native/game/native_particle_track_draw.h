#ifndef SSX3_NATIVE_PARTICLE_TRACK_DRAW_H
#define SSX3_NATIVE_PARTICLE_TRACK_DRAW_H
#include "native_particle_track_shader.h"
#include <stdint.h>
struct ssx3_renderer;
struct ssx3_animated_points_variant_command;
/* One synchronous 1CCB30 operation: immutable uploaded data and the exact
 * per-draw fields that the source later reuploads. */
struct ssx3_particle_track_operation {
 struct ssx3_vk_particle_track_uniforms uniforms;
 uint32_t first_word,point_count;
};
int ssx3_particle_track_begin(struct ssx3_particle_track_operation *,
 const struct ssx3_animated_points_variant_command *);
void ssx3_particle_track_refresh(struct ssx3_particle_track_operation *,
 const struct ssx3_animated_points_variant_command *,float alpha);
int ssx3_renderer_submit_particle_tracks(struct ssx3_renderer *,
 const struct ssx3_particle_track_operation *);
#endif
