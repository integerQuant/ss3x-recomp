#ifndef SSX3_NATIVE_POINT_DRAW_H
#define SSX3_NATIVE_POINT_DRAW_H
#include "rendering/geometry/wrapped_points.h"
#include "rendering/geometry/animated_points.h"
#include <stdint.h>
struct ssx3_renderer;
struct ssx3_wrapped_points_command;
struct ssx3_animated_points_command;
struct ssx3_wrapped_point_operation {
 struct ssx3_vk_wrapped_uniforms uniforms;
 uint32_t first_word;
};
struct ssx3_animated_point_operation {
 struct ssx3_vk_animated_point_uniforms uniforms;
 uint32_t first_word;
};
int ssx3_wrapped_point_begin(struct ssx3_wrapped_point_operation *,const struct ssx3_wrapped_points_command *);
int ssx3_renderer_submit_wrapped_points(struct ssx3_renderer *,const struct ssx3_wrapped_point_operation *,const struct ssx3_wrapped_points_command *);
void ssx3_animated_point_begin(struct ssx3_animated_point_operation *,const struct ssx3_animated_points_command *);
int ssx3_renderer_submit_animated_points(struct ssx3_renderer *,struct ssx3_animated_point_operation *,const struct ssx3_animated_points_command *);
#endif
