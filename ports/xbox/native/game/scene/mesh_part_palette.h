#ifndef SSX3_NATIVE_MESH_PART_PALETTE_H
#define SSX3_NATIVE_MESH_PART_PALETTE_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_renderer;
struct ssx3_mesh_part;
struct ssx3_mesh_part_palette { size_t count;float matrices[32][16]; };
/* A real command owns the exact matrices used by its admitted part. */
int ssx3_renderer_capture_part_palette(struct ssx3_renderer *,uint32_t,
 const struct ssx3_mesh_part *,struct ssx3_mesh_part_palette *);
#endif
