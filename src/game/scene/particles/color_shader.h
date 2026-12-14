#ifndef SSX3_NATIVE_PARTICLE_COLOR_SHADER_H
#define SSX3_NATIVE_PARTICLE_COLOR_SHADER_H
#include "rendering/geometry/animated_points.h"
/* Source 1CCB30 nonzero branch owns three 43-row native track arrays. */
struct ssx3_vk_particle_color_uniforms {
 struct ssx3_vk_animated_point_uniforms effect;
 float linear_track[43][4],destination_track[43][4],color_track[43][4];
};
#endif
