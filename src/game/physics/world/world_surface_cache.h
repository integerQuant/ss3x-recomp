#ifndef SSX3_NATIVE_WORLD_SURFACE_CACHE_H
#define SSX3_NATIVE_WORLD_SURFACE_CACHE_H
#include <stdint.h>
struct ssx3_renderer_grid_patch;
/* 1FC450 owns 40 mutable patch surfaces and its actual hash/LRU order.
 * Source serializes lookups with traversal and world teardown. */
struct ssx3_world_surface_cell {float plane[2][4],minimum[4],maximum[4];};
struct ssx3_world_surface_entry {
 uint32_t key;struct ssx3_world_surface_entry *next,*previous,*hash_next;
 float vertices[10][10][4];
 struct ssx3_world_surface_cell fine[9][9],coarse[3][3];
};
struct ssx3_world_surface_cache {
 struct ssx3_world_surface_entry *entries,*oldest;
 struct ssx3_world_surface_entry **hash;
};
int ssx3_world_surface_cache_open(struct ssx3_world_surface_cache *);
void ssx3_world_surface_cache_close(struct ssx3_world_surface_cache *);
/* 1FC500; returned storage is borrowed only until the next cache operation. */
int ssx3_world_surface_cache_get(struct ssx3_world_surface_cache *,const struct ssx3_renderer_grid_patch *,struct ssx3_world_surface_entry **);
void ssx3_world_surface_cell_bounds(struct ssx3_world_surface_cell *,const float[4],const float[4],const float[4],const float[4]);
void ssx3_world_surface_cell_plane(float[4],const float[4],const float[4],const float[4]);
#endif
