#ifndef SSX3_NATIVE_BLIT_PRODUCER_H
#define SSX3_NATIVE_BLIT_PRODUCER_H
#include "rendering/fonts/glyph_producer.h"
struct ssx3_native_blit_source { uint32_t texture_index; };
int ssx3_renderer_blit_pools_open(struct ssx3_renderer *);
void ssx3_renderer_blit_pools_close(struct ssx3_renderer *);
void ssx3_renderer_blit_pool_reset(struct ssx3_renderer *,unsigned);
void ssx3_native_produce_blit(struct ssx3_renderer *,struct ssx3_command_banks *,
                              const struct ssx3_native_blit_source *);
#endif
