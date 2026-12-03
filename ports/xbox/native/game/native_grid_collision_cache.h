#ifndef SSX3_NATIVE_GRID_COLLISION_CACHE_H
#define SSX3_NATIVE_GRID_COLLISION_CACHE_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_grid_collision_cache_slot {unsigned char *bytes;uint32_t key;};
/* Actual 1F9000 process owner: two round-robin banks. Source owns all access;
 * a returned buffer is borrowed only during one synchronous collision query. */
struct ssx3_grid_collision_cache {
 struct ssx3_grid_collision_cache_slot small[10],large[2];
 unsigned small_next,large_next,ready;size_t actor_owners,world_borrowers;
};
int ssx3_grid_collision_cache_open(struct ssx3_grid_collision_cache *);
int ssx3_grid_collision_cache_close(struct ssx3_grid_collision_cache *);
/* 1F9230: source's hint, bank choice, key match and eviction ordering. */
int ssx3_grid_collision_cache_resolve(struct ssx3_grid_collision_cache *,uint32_t,unsigned,unsigned *,
 const unsigned char *,size_t,size_t,const unsigned char **);
#endif
