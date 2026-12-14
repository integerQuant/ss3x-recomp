#ifndef SSX3_NATIVE_INDEXED_GRID_PRODUCER_H
#define SSX3_NATIVE_INDEXED_GRID_PRODUCER_H
#include "rendering/fonts/glyph_producer.h"
/* Renderer owns this matrix/texture selection and the real state stack;
 * geometry owner holds range and its stream/index backing through execution. */
struct ssx3_native_indexed_grid_input {
 struct ssx3_renderer_grid_cache *cache;
 struct ssx3_renderer_grid_cache_entry *entry;
 const struct ssx3_native_grid_range *range;
 uint32_t grid_index,record_mode;
 uint8_t priority;
 int16_t texture_id;
 const float *transform;
};
int ssx3_renderer_grid_pools_open(struct ssx3_renderer *);
void ssx3_renderer_grid_pools_close(struct ssx3_renderer *);
void ssx3_renderer_grid_pool_reset(struct ssx3_renderer *,unsigned);
void ssx3_native_produce_indexed_grid(struct ssx3_renderer *,struct ssx3_command_banks *,
                                     const struct ssx3_native_indexed_grid_input *);
#endif
