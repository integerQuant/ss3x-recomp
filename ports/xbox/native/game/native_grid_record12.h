#ifndef SSX3_NATIVE_GRID_RECORD12_H
#define SSX3_NATIVE_GRID_RECORD12_H
#include <stddef.h>
#include <stdint.h>
#include "native_grid_collision_actor.h"
struct ssx3_grid_collision_cache;
/* 1A7370's actual native outputs. Source callers receive the container,
 * whose storage remains owned by the kind-12 resource. */
struct ssx3_grid_collision_triangle {uint8_t vertex[3];};
struct ssx3_grid_collision_partition {float minimum[3],maximum[3];};
/* 1FB320 reads byte triangle indices, float4 vertices/planes and, for more
 * than ten triangles, one bounding box per consecutive ten triangles.
 * Decode these serialized arrays once at resource admission. Runtime mesh
 * consumers borrow native spans until their actual resource loan retires. */
struct ssx3_grid_collision_mesh {
 struct ssx3_grid_collision_triangle *triangles;
 float (*vertices)[4],(*planes)[4];
 struct ssx3_grid_collision_partition *partitions;
 size_t vertex_count,partition_count;
};
struct ssx3_grid_record12_entry {
 uint16_t count;const unsigned char *fields[4];
 struct ssx3_grid_collision_mesh mesh;
};
struct ssx3_grid_record12_output {
 uint16_t subtype;size_t count;
 union {struct ssx3_grid_record12_entry *entries;struct ssx3_grid_collision_actor *actors;const unsigned char *raw;} value;
};
struct ssx3_grid_record12 {
 unsigned char *bytes;size_t size,metadata_readers;uint16_t subtype,count;unsigned ready,published;
 const unsigned char *header_fields[3];
 struct ssx3_grid_record12_entry *entries;
 struct ssx3_grid_collision_actor *actors;size_t actor_count;
 struct ssx3_grid_collision_cache *cache;
 struct ssx3_grid_record12_output output;
};
/* Existing kind-12 subtype-1 consumers remain source-compatible. */
int ssx3_grid_record12_open(struct ssx3_grid_record12 *,const void *,size_t);
/* Subtype 3 uses the actual parent-owned cache and the real resource selector.
 * Native error is separate from the game resource's successful publication. */
int ssx3_grid_record12_open_with_context(struct ssx3_grid_record12 *,uint32_t,
 struct ssx3_grid_collision_cache *,const void *,size_t);
const struct ssx3_grid_record12_output *ssx3_grid_record12_output(const struct ssx3_grid_record12 *);
int ssx3_grid_record12_replay_export(const struct ssx3_grid_record12 *,uint32_t *,const void **,size_t *);
int ssx3_grid_record12_replay_import(struct ssx3_grid_record12 **,struct ssx3_grid_collision_cache *,uint32_t,const void *,size_t);
int ssx3_grid_record12_read_retain(struct ssx3_grid_record12 *);
void ssx3_grid_record12_read_release(struct ssx3_grid_record12 *);
int ssx3_grid_record12_close(struct ssx3_grid_record12 *);
#endif
