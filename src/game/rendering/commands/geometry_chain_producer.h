#ifndef SSX3_NATIVE_GEOMETRY_CHAIN_PRODUCER_H
#define SSX3_NATIVE_GEOMETRY_CHAIN_PRODUCER_H
#include "rendering/fonts/glyph_producer.h"
/* Classification is decoded by the real resource owner before this call. */
enum ssx3_geometry_material_class { SSX3_GEOMETRY_MATERIAL_0, SSX3_GEOMETRY_MATERIAL_1,
 SSX3_GEOMETRY_MATERIAL_2, SSX3_GEOMETRY_MATERIAL_3 };
struct ssx3_native_geometry_chain_input {
 struct ssx3_renderer_grid_cache *cache;
 struct ssx3_renderer_grid_cache_entry *entry;
 const struct ssx3_native_grid_range *range;
 const int16_t *texture_ids;
 enum ssx3_geometry_material_class material;
 uint32_t priority_class,grid_index,record_mode;
 uint8_t priority,mode;
};
int ssx3_renderer_geometry_chain_pools_open(struct ssx3_renderer *);
void ssx3_renderer_geometry_chain_pools_close(struct ssx3_renderer *);
void ssx3_renderer_geometry_chain_pool_reset(struct ssx3_renderer *,unsigned);
void ssx3_native_produce_geometry_chain(struct ssx3_renderer *,struct ssx3_command_banks *,
                                       const struct ssx3_native_geometry_chain_input *);
#endif
