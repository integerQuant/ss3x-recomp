#ifndef SSX3_NATIVE_ANIMATED_POINTS_PRODUCER_H
#define SSX3_NATIVE_ANIMATED_POINTS_PRODUCER_H
#include "rendering/fonts/glyph_producer.h"
/* Values belong to the live effect owner. Track rows are the source effect's
 * four time-varying vectors, admitted at its actual load boundary. The input
 * and command pool are distinct, stable owners; the actor does not reenter
 * during the post-publication field copies. */
struct ssx3_animated_points_input {
 uint32_t count_word;
 int32_t frame_index;
 float phase_initial, phase_step;
 float size_input[5];
 float progress_rate, time_step;
 uint32_t first_word;
 float destination[4];
 float target[4][4], motion[4][4], color[4][4];
};
int ssx3_renderer_animated_points_pools_open(struct ssx3_renderer *);
void ssx3_renderer_animated_points_pools_close(struct ssx3_renderer *);
void ssx3_renderer_animated_points_pool_reset(struct ssx3_renderer *,unsigned);
void ssx3_native_produce_animated_points(struct ssx3_renderer *,struct ssx3_command_banks *,
 const struct ssx3_animated_points_input *);
#endif
