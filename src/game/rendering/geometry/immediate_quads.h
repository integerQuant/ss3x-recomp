#ifndef SSX3_NATIVE_IMMEDIATE_QUADS_H
#define SSX3_NATIVE_IMMEDIATE_QUADS_H
#include <stddef.h>
#include <stdint.h>
#include "rendering/geometry/stream_types.h"
struct ssx3_renderer;
struct ssx3_native_stream;
struct ssx3_native_texture;
struct ssx3_immediate_texture_change {
 struct ssx3_native_texture *texture;
 uint32_t first_vertex;
};
/* The producer owns both streams and texture references. The Source actor
 * admits their spans and keeps them live across this immediate operation. */
struct ssx3_immediate_quads {
 struct ssx3_renderer *renderer;
 struct ssx3_native_stream owned_color, owned_textured;
 struct ssx3_native_stream *color_stream, *textured_stream;
 uint32_t color_vertices, textured_vertices;
 struct ssx3_immediate_texture_change *texture_changes;
 struct ssx3_immediate_texture_change owned_changes[128];
 uint32_t texture_change_count;
 float final_rows[4][4];
};
/* The caller owns this initially zeroed object. Failed allocation retains
 * earlier actual allocations for close; actor/timer setup is separate. */
int ssx3_immediate_quads_open_backing(struct ssx3_immediate_quads *,struct ssx3_renderer *);
void ssx3_immediate_quads_close_backing(struct ssx3_immediate_quads *);
int ssx3_immediate_quads_add_textured(struct ssx3_immediate_quads *,
 float x0,float y0,float x1,float y1,float u0,float v0,float v1,float u1,
 const float color[4],struct ssx3_native_texture *texture);
int ssx3_immediate_quads_add_color(struct ssx3_immediate_quads *,
 float x0,float y0,float x1,float y1,const float color[4],float depth);
int ssx3_immediate_quads_add_color_points(struct ssx3_immediate_quads *,
 const float points[4][2],const float color[4],float depth);
int ssx3_immediate_quads_present(struct ssx3_immediate_quads *);
#endif
