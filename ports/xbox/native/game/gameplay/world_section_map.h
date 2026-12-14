#ifndef SSX3_NATIVE_WORLD_SECTION_MAP_H
#define SSX3_NATIVE_WORLD_SECTION_MAP_H
#include <stddef.h>
#include <stdint.h>
/* 1696A0/169750: each real bucket owns two game values and its collision
 * chain. Type 4 is the only value whose destruction releases another map. */
struct ssx3_world_section_map;
struct ssx3_wscript_program;
struct ssx3_world_map_value {
 union {uint32_t bits;struct ssx3_world_section_map *map;const struct ssx3_wscript_program *program;} value;
 uint32_t auxiliary,type;
};
struct ssx3_world_map_bucket {
 struct ssx3_world_map_value key,value;
 uint32_t occupied;
 struct ssx3_world_map_bucket *next;
};
struct ssx3_world_section_map {
 struct ssx3_world_map_bucket *buckets;
 size_t references;
 struct ssx3_world_section_map *retire_next;
 uint32_t mask;
};
struct ssx3_world_section_map_owner {struct ssx3_world_section_map *map;};
/* 1682E0 initializes 50 actual process-owned section slots. */
struct ssx3_world_section_maps {struct ssx3_world_section_map_owner *slots[50];};
/* 169980/1696A0: actual caller chooses the bucket count (8 for a
 * WScript mission node, 64 for a world section). */
/* 1693D0 asymmetric Source value equality, including float/int coercion. */
int ssx3_world_map_value_equal(const struct ssx3_world_map_value *,const struct ssx3_world_map_value *);
/* 1699E0 value ownership and 169AC0 assignment; 169910 returns the
 * process-owned empty value when a numeric key has no live bucket. */
void ssx3_world_map_value_assign(struct ssx3_world_map_value *,const struct ssx3_world_map_value *);
int ssx3_world_section_map_assign(struct ssx3_world_section_map *,const struct ssx3_world_map_value *,const struct ssx3_world_map_value *);
struct ssx3_world_map_value *ssx3_world_section_map_lookup(struct ssx3_world_section_map *,const struct ssx3_world_map_value *,struct ssx3_world_map_value *empty);
struct ssx3_world_map_value *ssx3_world_section_map_lookup_integer(struct ssx3_world_section_map *,uint32_t,struct ssx3_world_map_value *empty);
int ssx3_world_section_map_open(struct ssx3_world_section_map **,unsigned buckets);
int ssx3_world_section_map_retain(struct ssx3_world_section_map *);
void ssx3_world_section_map_release(struct ssx3_world_section_map **);
/* 165540 destroys the previous section owner first, then constructs 64
 * buckets. On allocation failure that section remains empty. */
int ssx3_world_section_maps_reset(struct ssx3_world_section_maps *,unsigned section);
int ssx3_world_section_maps_remove(struct ssx3_world_section_maps *,unsigned);
void ssx3_world_section_maps_close(struct ssx3_world_section_maps *);
#endif
