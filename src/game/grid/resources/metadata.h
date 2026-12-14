#ifndef SSX3_NATIVE_GRID_METADATA_H
#define SSX3_NATIVE_GRID_METADATA_H
#include <stddef.h>
#include <stdint.h>
#include "grid/objects/object.h"
struct ssx3_grid_world;
struct ssx3_grid_descriptor;
struct ssx3_grid_record12;
struct ssx3_world_section_maps;
struct ssx3_grid_metadata_selection {uint32_t lanes[6];};
struct ssx3_grid_metadata_node {
 struct ssx3_grid_material_state material;
 struct ssx3_grid_record12 *definition;
 /* Source bytes are owned evidence; consumers use typed fields/definition. */
 const unsigned char *source;
 uint32_t selector;
};
/* Native owner of the real 1A5D20 metadata body and its resolved references.
 * It remains alive while any published kind-3 object refers to a node. */
struct ssx3_grid_metadata {
 unsigned char *bytes;size_t size;
 struct ssx3_grid_metadata_node *nodes;size_t node_count;
 const unsigned char *table14,*table34;
 struct ssx3_grid_metadata_selection *table1c;
 const unsigned char **table3c,**table24,**table2c;
 size_t table14_count,table1c_count,table34_count;
 size_t table3c_count,table24_count,table2c_count;
 size_t object_count,path_count,object_index,node_index,path_index;
 size_t objects_offset,paths_offset;
 struct ssx3_grid_world *world;unsigned category,phase;
 int failure;unsigned reset_attempted;
 size_t script_references;
};
/* The actual decoded descriptor supplies the original XDB identity. ENODATA is the
 * original invalid-header/version decline; no metadata owner is published. */
int ssx3_grid_metadata_open(struct ssx3_grid_metadata *,struct ssx3_grid_world *,unsigned,const struct ssx3_grid_descriptor *,const void *,size_t);
/* reset_maps reflects the actual caller's metadata slot state >=2; maps must
 * be the real 1682E0 process owner when that branch is taken. */
int ssx3_grid_metadata_apply(struct ssx3_grid_metadata *,struct ssx3_world_section_maps *,int reset_maps);
/* 1A5FE0: the Source caller admits lane0..5 and a material transferred
 * from this active metadata body. Selection bounds are established at decode;
 * this reads ordinary native game integers, without byte/address resolution. */
uint32_t ssx3_grid_metadata_select(const struct ssx3_grid_metadata *,const struct ssx3_grid_object *,unsigned lane);
int ssx3_grid_metadata_script_retain(struct ssx3_grid_metadata *);
void ssx3_grid_metadata_script_release(struct ssx3_grid_metadata *);
int ssx3_grid_metadata_close(struct ssx3_grid_metadata *);
#endif
