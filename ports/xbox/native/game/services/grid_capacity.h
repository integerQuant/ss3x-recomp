#ifndef SSX3_NATIVE_GRID_CAPACITY_H
#define SSX3_NATIVE_GRID_CAPACITY_H
#include <stddef.h>
#include <stdint.h>
/* 1A3F30 owns three pools. Section arenas borrow actual blocks until the
 * category retires; pool configuration comes from the live process owner. */
struct ssx3_grid_capacity_block {unsigned char *bytes;size_t size,used;struct ssx3_grid_capacity_block *next;};
struct ssx3_grid_capacity_pool {struct ssx3_grid_capacity_block *blocks,*free;size_t count,block_size,available;};
struct ssx3_grid_capacity_section {struct ssx3_grid_capacity_pool *pool;struct ssx3_grid_capacity_block *blocks,*current;};
struct ssx3_grid_capacity {unsigned opened;struct ssx3_grid_capacity_pool pools[3];struct ssx3_grid_capacity_section sections[255];};
int ssx3_grid_capacity_open(struct ssx3_grid_capacity *,const uint32_t counts[3],const uint32_t sizes[3]);
int ssx3_grid_capacity_open_section(struct ssx3_grid_capacity *,unsigned,const char *name);
void *ssx3_grid_capacity_allocate(struct ssx3_grid_capacity *,unsigned,size_t,unsigned alignment_shift);
int ssx3_grid_capacity_close_section(struct ssx3_grid_capacity *,unsigned);
int ssx3_grid_capacity_close(struct ssx3_grid_capacity *);
#endif
