#ifndef SSX3_NATIVE_PARTICLE_COLOR_DRAW_H
#define SSX3_NATIVE_PARTICLE_COLOR_DRAW_H
#include "native_particle_color_shader.h"
#include <stdint.h>
struct ssx3_renderer;
struct ssx3_animated_points_variant_command;
struct ssx3_particle_color_operation {
 struct ssx3_vk_particle_color_uniforms uniforms;
 uint32_t first_word,point_count;
};
int ssx3_particle_color_begin(struct ssx3_particle_color_operation *,const struct ssx3_animated_points_variant_command *);
void ssx3_particle_color_refresh(struct ssx3_particle_color_operation *,const struct ssx3_animated_points_variant_command *,float);
int ssx3_renderer_submit_particle_colors(struct ssx3_renderer *,const struct ssx3_particle_color_operation *);
#endif
