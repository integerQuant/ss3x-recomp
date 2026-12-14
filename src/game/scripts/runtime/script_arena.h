#ifndef SSX3_NATIVE_SCRIPT_ARENA_H
#define SSX3_NATIVE_SCRIPT_ARENA_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_native_script_chunk;
/* F0EA0/F0ED0/F0F60: one actual owned arena, first-fit free spans and
 * allocation-owned native descriptors. No emulated address or per-read map. */
struct ssx3_native_script_arena {
 unsigned char *backing;
 struct ssx3_native_script_chunk *free_chunks,*active_chunks;
};
struct ssx3_native_script_lease { void *bytes; size_t bytes_available; struct ssx3_native_script_chunk *chunk; };
int ssx3_native_script_arena_open(struct ssx3_native_script_arena *,int *native_error);
int ssx3_native_script_arena_allocate(struct ssx3_native_script_arena *,uint32_t bytes,struct ssx3_native_script_lease *,int *native_error);
/* Reserve the source allocator's logical request while allocating separate,
 * naturally aligned native backing for an enlarged typed object. The lease
 * owns both; no source address or per-access translation is exposed. */
int ssx3_native_script_arena_allocate_native(struct ssx3_native_script_arena *,uint32_t source_bytes,size_t native_bytes,struct ssx3_native_script_lease *,int *native_error);
int ssx3_native_script_arena_release(struct ssx3_native_script_arena *,struct ssx3_native_script_lease *);
int ssx3_native_script_arena_close(struct ssx3_native_script_arena *);
#endif
