#ifndef SSX3_NATIVE_MESH_DECODE_H
#define SSX3_NATIVE_MESH_DECODE_H
#include "native_mesh_shader.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_native_mesh;
struct ssx3_native_stream;
int ssx3_mesh_vertex_cache_open(struct ssx3_native_mesh *);
void ssx3_mesh_vertex_cache_close(struct ssx3_native_mesh *);
struct ssx3_mesh_part;
struct ssx3_mesh_geometry {
 const struct ssx3_vk_mesh_vertex *vertices;
 const uint16_t *indices;
 uint32_t count,first;
};
int ssx3_mesh_geometry_select(const struct ssx3_native_mesh *,size_t,const struct ssx3_mesh_part *,
 const struct ssx3_native_stream *,const struct ssx3_native_stream *,size_t,
 struct ssx3_vk_mesh_vertex **,size_t *,struct ssx3_mesh_geometry *);
/* The mesh asset owner admits the entire first stream and the selected morph
 * stream before calling. The output is independent native vertex storage.
 * morph_stride is 12 for a live morph stream and 0 for the source constant
 * vertex; in either case the admitted morph backing supplies three floats. */
int ssx3_native_mesh_decode_vertices(struct ssx3_vk_mesh_vertex *destination,
 size_t count,const unsigned char *first,size_t first_bytes,
 const unsigned char *morph,size_t morph_bytes,size_t morph_stride);
#endif
