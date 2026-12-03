#ifndef SSX3_NATIVE_MESH_DECODE_H
#define SSX3_NATIVE_MESH_DECODE_H
#include "native_mesh_shader.h"
#include <stddef.h>
#include <stdint.h>
/* The mesh asset owner admits the entire first stream and the selected morph
 * stream before calling. The output is independent native vertex storage.
 * morph_stride is 12 for a live morph stream and 0 for the source constant
 * vertex; in either case the admitted morph backing supplies three floats. */
int ssx3_native_mesh_decode_vertices(struct ssx3_vk_mesh_vertex *destination,
 size_t count,const unsigned char *first,size_t first_bytes,
 const unsigned char *morph,size_t morph_bytes,size_t morph_stride);
#endif
