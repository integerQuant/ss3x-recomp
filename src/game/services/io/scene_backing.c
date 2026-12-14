#include "services/io/scene_backing.h"
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
struct ssx3_scene_backing { _Atomic size_t references; size_t size; unsigned char bytes[]; };
struct ssx3_scene_backing *ssx3_scene_backing_create(size_t size)
{
 if(size>SIZE_MAX-sizeof(struct ssx3_scene_backing))return NULL;
 struct ssx3_scene_backing *b=malloc(sizeof *b+size);
 if(!b)return NULL;
 atomic_init(&b->references,1);b->size=size;return b;
}
void *ssx3_scene_backing_data(struct ssx3_scene_backing *b){return b?b->bytes:NULL;}
size_t ssx3_scene_backing_size(const struct ssx3_scene_backing *b){return b?b->size:0;}
int ssx3_scene_backing_retain(struct ssx3_scene_backing *b)
{
 if(!b)return 0;
 size_t n=atomic_load_explicit(&b->references,memory_order_relaxed);
 do {if(!n||n==SIZE_MAX)return 0;}
 while(!atomic_compare_exchange_weak_explicit(&b->references,&n,n+1,
       memory_order_relaxed,memory_order_relaxed));
 return 1;
}
void ssx3_scene_backing_release(struct ssx3_scene_backing **slot)
{
 if(!slot||!*slot)return;
 struct ssx3_scene_backing *b=*slot;*slot=NULL;
 if(atomic_fetch_sub_explicit(&b->references,1,memory_order_acq_rel)==1)free(b);
}
