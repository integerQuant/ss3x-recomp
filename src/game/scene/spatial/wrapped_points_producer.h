#ifndef SSX3_NATIVE_WRAPPED_POINTS_PRODUCER_H
#define SSX3_NATIVE_WRAPPED_POINTS_PRODUCER_H
#include "rendering/fonts/glyph_producer.h"
/* Values belong to the caller's real effect. The source captures these by
 * value; the renderer's shared point-position stream remains separately owned. */
struct ssx3_wrapped_points_input {
 float offset[4], color[4];
 uint32_t point_count, first_word;
 float lower_bound_size[4], upper_bound[4], local_transform[16];
};
int ssx3_renderer_wrapped_points_pools_open(struct ssx3_renderer *);
void ssx3_renderer_wrapped_points_pools_close(struct ssx3_renderer *);
void ssx3_renderer_wrapped_points_pool_reset(struct ssx3_renderer *,unsigned);
void ssx3_native_produce_wrapped_points(struct ssx3_renderer *,struct ssx3_command_banks *,
 const struct ssx3_wrapped_points_input *);
#endif
