#ifndef SSX3_NATIVE_LINE_PRODUCER_H
#define SSX3_NATIVE_LINE_PRODUCER_H
#include "rendering/fonts/glyph_producer.h"
/* Semantic native input, decoded by the owning caller from the original
 * 48-byte source records. Color channels retain source signed 32-bit math. */
struct ssx3_native_line_vertex { int32_t red,green,blue,alpha; float position[3]; };
int ssx3_renderer_line_pools_open(struct ssx3_renderer *);
void ssx3_renderer_line_pools_close(struct ssx3_renderer *);
void ssx3_renderer_line_pool_reset(struct ssx3_renderer *,unsigned);
/* Positive-count input and stream owners are validated at admission. The
 * source count is signed; zero/negative retain their original control flow. */
void ssx3_native_produce_line(struct ssx3_renderer *,struct ssx3_command_banks *,
                              int32_t count,const struct ssx3_native_line_vertex *);
#endif
