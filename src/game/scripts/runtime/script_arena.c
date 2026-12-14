#include "scripts/runtime/script_arena.h"
#include <errno.h>
#include <stdlib.h>
struct ssx3_native_script_chunk {
 unsigned char *start;
 uint32_t size;
 struct ssx3_native_script_chunk *next;
 void *native_backing;
};
int ssx3_native_script_arena_open(struct ssx3_native_script_arena *a,int *error)
{
 if(!a||!error||a->backing||a->free_chunks||a->active_chunks)return 0;
 *error=0;unsigned char *bytes=malloc(0x4000u);if(!bytes){*error=ENOMEM;return 0;}
 struct ssx3_native_script_chunk *first=malloc(sizeof *first);
 if(!first){free(bytes);*error=ENOMEM;return 0;}
 *first=(struct ssx3_native_script_chunk){bytes,0x3ff8u,NULL,NULL};
 a->backing=bytes;a->free_chunks=first;return 1;
}
int ssx3_native_script_arena_allocate(struct ssx3_native_script_arena *a,uint32_t bytes,struct ssx3_native_script_lease *lease,int *error)
{
 if(!a||!a->backing||!lease||lease->chunk||!error)return 0;*error=0;
 /* Original aligns in wrapping unsigned 32-bit arithmetic and splits only
  * when the remaining span exceeds the requested span plus 16 bytes. */
 uint32_t aligned=(bytes+3u)&~3u;
 struct ssx3_native_script_chunk **link=&a->free_chunks,*chunk;
 while((chunk=*link)&&chunk->size<aligned)link=&chunk->next;
 if(!chunk){*error=ENOMEM;return 0;}
 if((uint64_t)chunk->size>(uint64_t)aligned+16u){
  struct ssx3_native_script_chunk *remainder=malloc(sizeof *remainder);
  if(!remainder){*error=ENOMEM;return 0;}
  *remainder=(struct ssx3_native_script_chunk){chunk->start+8u+aligned,chunk->size-aligned-8u,chunk->next,NULL};
  chunk->size=aligned;*link=remainder;
 }else *link=chunk->next;
 chunk->next=a->active_chunks;a->active_chunks=chunk;
 lease->bytes=chunk->start+8u;lease->bytes_available=chunk->size;lease->chunk=chunk;return 1;
}
int ssx3_native_script_arena_allocate_native(struct ssx3_native_script_arena *a,uint32_t source_bytes,size_t native_bytes,struct ssx3_native_script_lease *lease,int *error)
{
 if(!native_bytes||!ssx3_native_script_arena_allocate(a,source_bytes,lease,error))return 0;
 void *actual=malloc(native_bytes);
 if(!actual){ssx3_native_script_arena_release(a,lease);*error=ENOMEM;return 0;}
 lease->chunk->native_backing=actual;lease->bytes=actual;lease->bytes_available=native_bytes;return 1;
}
int ssx3_native_script_arena_release(struct ssx3_native_script_arena *a,struct ssx3_native_script_lease *lease)
{
 if(!a||!lease||!lease->chunk)return 0;
 struct ssx3_native_script_chunk **active=&a->active_chunks;
 while(*active&&*active!=lease->chunk)active=&(*active)->next;
 if(!*active)return 0;
 struct ssx3_native_script_chunk *chunk=*active;*active=chunk->next;
 free(chunk->native_backing);chunk->native_backing=NULL;
 struct ssx3_native_script_chunk **link=&a->free_chunks,*previous=NULL;
 while(*link&&(*link)->start<chunk->start){previous=*link;link=&(*link)->next;}
 chunk->next=*link;*link=chunk;
 if(chunk->next&&chunk->start+8u+chunk->size==chunk->next->start){
  struct ssx3_native_script_chunk *next=chunk->next;chunk->size+=8u+next->size;chunk->next=next->next;free(next);
 }
 if(previous&&previous->start+8u+previous->size==chunk->start){
  previous->size+=8u+chunk->size;previous->next=chunk->next;free(chunk);
 }
 *lease=(struct ssx3_native_script_lease){0};return 1;
}
int ssx3_native_script_arena_close(struct ssx3_native_script_arena *a)
{
 if(!a||!a->backing||a->active_chunks)return 0;
 while(a->free_chunks){struct ssx3_native_script_chunk *next=a->free_chunks->next;free(a->free_chunks);a->free_chunks=next;}
 free(a->backing);a->backing=NULL;return 1;
}
