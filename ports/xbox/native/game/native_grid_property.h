#ifndef SSX3_NATIVE_GRID_PROPERTY_H
#define SSX3_NATIVE_GRID_PROPERTY_H
#include "native_scene_light_region.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_grid_world;
struct ssx3_world_audio_process;
struct ssx3_grid_object;
struct ssx3_grid_property_record;
struct ssx3_grid_property_shape {
 uint32_t kind,id;
 float center[3],extent[3],direction[3],radius,radial_falloff,angular_threshold,angular_falloff;
};
struct ssx3_grid_property_body {
 uint32_t *attributes;
 uint32_t attribute_count;
 int32_t shape_count;
 struct ssx3_grid_property_shape shapes[4];
};
struct ssx3_grid_property_entry {
 struct ssx3_scene_spatial_item spatial;
 struct ssx3_grid_property_record *record;
 struct ssx3_grid_object *object;
 struct ssx3_grid_property_body *body;
 struct ssx3_scene_spatial_box box;
 uint32_t key[2];
 unsigned registered,removal_started;
};
/* 11C850's two process-owned 0x120-byte caches; removal clears exact live
 * matching entries without resetting their native counts. */
struct ssx3_grid_property_caches {struct ssx3_grid_property_entry **entries[2];size_t count[2],capacity[2],records,audio_borrows;float position[2][4];};
struct ssx3_grid_property_record {
 struct ssx3_scene_spatial_lifetime lifetime;
 struct ssx3_grid_property_entry *entries;
 struct ssx3_grid_property_body *bodies;
 uint32_t *body_offsets;
 unsigned char *bytes;
 size_t size,count,body_count,inserted;
 struct ssx3_grid_property_caches *caches;
 struct ssx3_scene_spatial_owner *spatial;
 unsigned valid,ready,retiring;
};
int ssx3_grid_property_open(struct ssx3_grid_property_record **,struct ssx3_grid_world *,
 struct ssx3_grid_property_caches *,const void *,size_t);
int ssx3_grid_property_entry_retain(struct ssx3_grid_property_entry *);
void ssx3_grid_property_entry_release(struct ssx3_grid_property_entry *);
int ssx3_grid_property_close(struct ssx3_grid_property_record **);
/* 11C480 exposes the four original shape payload values, filling missing with 0. */
/* 11BD70: decoded source shape bounds before object translation. */
int ssx3_grid_property_shape_bounds(const void *,size_t,float[3],float[3]);
float ssx3_grid_property_falloff(float selector,float value);
int ssx3_grid_property_shape_values(const struct ssx3_grid_object *,uint32_t[4]);
int ssx3_grid_property_caches_close(struct ssx3_grid_property_caches *);
/* 11D6B0 / 11C8A0 submit actual shape effects to the existing audio owner. */
int ssx3_grid_property_query(struct ssx3_grid_property_caches *,unsigned,const struct ssx3_scene_spatial_owner *,
 const float[4],struct ssx3_world_audio_process *);
int ssx3_grid_property_cache_update(struct ssx3_grid_property_caches *,unsigned,const struct ssx3_scene_spatial_owner *,const float[4]);
int ssx3_grid_property_cache_collect(struct ssx3_grid_property_caches *,unsigned,const struct ssx3_scene_spatial_node *);
int ssx3_grid_property_cache_append(struct ssx3_grid_property_caches *,unsigned,struct ssx3_grid_property_entry *);
#endif
