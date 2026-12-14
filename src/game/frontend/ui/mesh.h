#ifndef SSX3_NATIVE_UI_MESH_H
#define SSX3_NATIVE_UI_MESH_H
#include "frontend/ui/object.h"
#include "frontend/ui/geometry.h"
#include "rendering/commands/line_producer.h"
/* The decoded UI mesh owns its immutable source arrays and writable working
 * vertex/line buffers; admission establishes all index and array bounds. */
struct ssx3_ui_mesh {
 struct ssx3_ui_object object;
 float (*source_positions)[3];
 float (*scaled_positions)[3];
 float (*colors)[4];
 float (*uv)[2];
 uint8_t *triangle_indices;
 struct ssx3_native_line_vertex *lines;
 size_t vertex_count,triangle_count;
 unsigned triangles;
 int8_t guide_offset[4][2];
};
/* 1B0BB0 geometry part after 1AC040 has loaded the common object. The
 * animation/update owner must establish every subsequently read color before
 * drawing; the original color allocation is deliberately uninitialized. */
void ssx3_ui_mesh_construct(struct ssx3_ui_mesh *,const float initial_vector[3]);
int ssx3_ui_mesh_load(struct ssx3_ui_mesh *,const void *record,size_t bytes,const float initial_vector[3]);
void ssx3_ui_mesh_close(struct ssx3_ui_mesh *);
void ssx3_ui_mesh_bind_properties(struct ssx3_ui_mesh *);
int ssx3_ui_mesh_admit(const struct ssx3_ui_mesh *);
/* Admit a definition at its actual ownership transfer before callbacks. */
int ssx3_ui_mesh_animation_admit(const struct ssx3_ui_mesh *,
 const struct ssx3_ui_animation_definition *);
/* 1B0890: original source-space X/Y span, zero Z. No source backing
 * leaves the caller's output unchanged; ties and unordered values do not
 * replace the seeded extrema. */
/*1B0AF0: rebuild a four-vertex rectangle from its first source vertex,
 * then store the extent for every mesh, preserving source operation order. */
void ssx3_ui_mesh_set_extent(struct ssx3_ui_mesh *,const float value[3]);
void ssx3_ui_mesh_set_color(struct ssx3_ui_mesh *,const float color[4]);
void ssx3_ui_mesh_extent(const struct ssx3_ui_mesh *,float out[3]);
/* Original 1B05C0, called with the actual parent's X/Y translation. */
void ssx3_ui_mesh_draw(struct ssx3_ui_mesh *,struct ssx3_renderer *,
 struct ssx3_command_banks *,float parent_x,float parent_y);
#endif
