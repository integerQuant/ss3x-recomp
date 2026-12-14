#ifndef SSX3_NATIVE_INDEXED_PRODUCER_H
#define SSX3_NATIVE_INDEXED_PRODUCER_H
#include "rendering/fonts/glyph_producer.h"
/* All slices and index bytes have validated owner, range and lifetime before
 * admission. They remain valid through the actual device use or owned copy. */
struct ssx3_native_indexed_strip_input {
 struct ssx3_buffer_slice streams[3];
 struct ssx3_native_buffer *index_owner;
 const uint16_t *indices;
 uint32_t index_count;
};
int ssx3_renderer_indexed_pools_open(struct ssx3_renderer *);
void ssx3_renderer_indexed_pools_close(struct ssx3_renderer *);
void ssx3_renderer_indexed_pool_reset(struct ssx3_renderer *,unsigned);
int ssx3_renderer_indexed_backing_available(struct ssx3_renderer *);
struct ssx3_indexed_strip_command *ssx3_renderer_reserve_indexed(struct ssx3_renderer *);
float ssx3_renderer_snapshot_parameter(struct ssx3_renderer *,unsigned);
/* Producer 1CF9C0: resource validation/ownership is an operation boundary;
 * no guest addresses or synthetic retains cross into this interface. */
void ssx3_native_produce_indexed_strip(struct ssx3_renderer *,struct ssx3_command_banks *,
                                     const struct ssx3_native_indexed_strip_input *);
#endif
