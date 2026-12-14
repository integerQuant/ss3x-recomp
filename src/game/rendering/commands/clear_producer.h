#ifndef SSX3_NATIVE_CLEAR_PRODUCER_H
#define SSX3_NATIVE_CLEAR_PRODUCER_H
#include "rendering/fonts/glyph_producer.h"
int ssx3_renderer_clear_pools_open(struct ssx3_renderer *);
void ssx3_renderer_clear_pools_close(struct ssx3_renderer *);
void ssx3_renderer_clear_pool_reset(struct ssx3_renderer *,unsigned);
int ssx3_renderer_clear_backing_available(struct ssx3_renderer *);
/* Source 1C0AA0. Color and pool ownership/range are admitted by the renderer;
 * returned record is a real bank-owned object, not an emulated address. */
struct ssx3_command_record *ssx3_native_produce_clear(struct ssx3_renderer *,
 struct ssx3_command_banks *,const float color[4]);
int ssx3_renderer_default_target_pools_open(struct ssx3_renderer *);
void ssx3_renderer_default_target_pools_close(struct ssx3_renderer *);
void ssx3_renderer_default_target_pool_reset(struct ssx3_renderer *,unsigned);
int ssx3_native_produce_default_target(struct ssx3_renderer *,struct ssx3_command_banks *);
int ssx3_native_produce_texture_target(struct ssx3_renderer *,struct ssx3_command_banks *,int32_t,int);
#endif
