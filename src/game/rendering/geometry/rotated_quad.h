#ifndef SSX3_NATIVE_ROTATED_QUAD_H
#define SSX3_NATIVE_ROTATED_QUAD_H
#include "rendering/fonts/glyph_producer.h"
/* Inputs are native, admitted by their owner before production. */
struct ssx3_rotated_quad_input {
 const float *center,*extent,*uv0,*uv1,*color;
 float angle;
 int32_t count;
};
void ssx3_native_produce_rotated_quads(struct ssx3_renderer *,struct ssx3_command_banks *,
                                       const struct ssx3_rotated_quad_input *);
/* One unrotated quad, 1D1BD0; count and angle are unused. */
void ssx3_native_produce_quad(struct ssx3_renderer *,struct ssx3_command_banks *,
                              const struct ssx3_rotated_quad_input *);
#endif
