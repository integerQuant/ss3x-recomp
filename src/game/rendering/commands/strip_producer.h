#ifndef SSX3_NATIVE_STRIP_PRODUCER_H
#define SSX3_NATIVE_STRIP_PRODUCER_H
#include "rendering/fonts/glyph_producer.h"
/* The caller owns the decoded input and establishes its readable range. */
struct ssx3_native_strip_vertex {
 float u,v;
 int32_t red,green,blue,alpha;
 float position[3];
};
int ssx3_renderer_strip_pools_open(struct ssx3_renderer *);
void ssx3_renderer_strip_pools_close(struct ssx3_renderer *);
void ssx3_renderer_strip_pool_reset(struct ssx3_renderer *,unsigned);
void ssx3_native_produce_strip(struct ssx3_renderer *,struct ssx3_command_banks *,
                               int32_t,const struct ssx3_native_strip_vertex *);
/* 1CFE30 grid backing is decoded and admitted by its owner. Each row has
 * enough columns for the source's selected and wrapped ranges. */
struct ssx3_native_strip_grid_vertex { uint8_t alpha,red,green,blue; float u,v,position[3]; };
struct ssx3_native_strip_grid {
 const struct ssx3_native_strip_grid_vertex *const *rows;
 int32_t row_count,start_column,end_column,column_count;
 float alpha_multiplier,alpha_step;
};
void ssx3_native_produce_strip_grid(struct ssx3_renderer *,struct ssx3_command_banks *,
                                    const struct ssx3_native_strip_grid *);
#endif
