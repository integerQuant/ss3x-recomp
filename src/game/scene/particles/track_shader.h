#ifndef SSX3_NATIVE_PARTICLE_TRACK_SHADER_H
#define SSX3_NATIVE_PARTICLE_TRACK_SHADER_H
#include "rendering/geometry/animated_points.h"
/* Immutable draw snapshot. The first stream positions the linear path; the
 * second controls the destination and its per-segment active multiplier. */
struct ssx3_vk_particle_track_uniforms {
 struct ssx3_vk_animated_point_uniforms effect;
 float linear_track[65][4];
 float destination_track[65][4];
};
#endif
