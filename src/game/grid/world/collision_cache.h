#ifndef SSX3_NATIVE_GRID_COLLISION_CACHE_H
#define SSX3_NATIVE_GRID_COLLISION_CACHE_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_grid_collision_cache_slot {unsigned char *bytes;uint32_t key;const unsigned char *source;size_t source_bytes,required;unsigned borrowers;};
/* Actual 1F9000 process owner: two round-robin banks. Source owns all access;
 * a returned buffer is borrowed only during one synchronous collision query. */
struct ssx3_grid_collision_cache {
 struct ssx3_grid_collision_cache_slot small[10],large[2];
 unsigned small_next,large_next,ready;size_t actor_owners,world_borrowers;
};
struct ssx3_grid_collision_cache_lease {struct ssx3_grid_collision_cache_slot *slot;};
int ssx3_grid_collision_cache_open(struct ssx3_grid_collision_cache *);
int ssx3_grid_collision_cache_close(struct ssx3_grid_collision_cache *);
/* 1F9230: source's hint, bank choice, key match and eviction ordering. */
int ssx3_grid_collision_cache_resolve(struct ssx3_grid_collision_cache *,uint32_t,unsigned,unsigned *,
 const unsigned char *,size_t,size_t,const unsigned char **);
int ssx3_grid_collision_cache_acquire(struct ssx3_grid_collision_cache *,uint32_t,unsigned,unsigned *,const unsigned char *,size_t,size_t,const unsigned char **,struct ssx3_grid_collision_cache_lease *);
void ssx3_grid_collision_cache_release(struct ssx3_grid_collision_cache_lease *);
void ssx3_grid_collision_cache_forget(struct ssx3_grid_collision_cache *,const unsigned char *);
#endif
